#include "sensors.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "config.h"

// BMP і MPU висять на двох різних I2C-контролерах, GPS читаємо через UART
#define I2C_BMP_PORT I2C_NUM_0
#define I2C_MPU_PORT I2C_NUM_1
#define GPS_UART     UART_NUM_2

/* ------------------------------------------------------------------ */
// Базові I2C операції. Адреса 7-бітна, останній байт читаємо з NACK
static void i2c_bus_init(i2c_port_t port, int sda, int scl)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_CLOCK_HZ,
    };
    i2c_param_config(port, &conf);
    i2c_driver_install(port, I2C_MODE_MASTER, 0, 0, 0);
}

static bool i2c_write_reg(i2c_port_t port, uint8_t addr, uint8_t reg, uint8_t val)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (uint8_t)((addr << 1) | I2C_MASTER_WRITE), true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, val, true);
    i2c_master_stop(cmd);
    esp_err_t err = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return err == ESP_OK;
}

static bool i2c_read_regs(i2c_port_t port, uint8_t addr, uint8_t reg,
                          uint8_t *buf, size_t len)
{
    if (!buf || len == 0) {
        return false;
    }

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (uint8_t)((addr << 1) | I2C_MASTER_WRITE), true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (uint8_t)((addr << 1) | I2C_MASTER_READ), true);
    if (len > 1) {
        i2c_master_read(cmd, buf, len - 1, I2C_MASTER_ACK);
    }
    i2c_master_read_byte(cmd, &buf[len - 1], I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t err = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return err == ESP_OK;
}

static bool i2c_probe(i2c_port_t port, uint8_t addr)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (uint8_t)((addr << 1) | I2C_MASTER_WRITE), true);
    i2c_master_stop(cmd);
    esp_err_t err = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(50));
    i2c_cmd_link_delete(cmd);
    return err == ESP_OK;
}

/* ------------------------------------------------------------------ */
// BMP280. Пробуємо 0x76/0x77 і кілька chip ID — клони іноді інші.
static bool bmp_init(sensors_t *s)
{
    static const uint8_t addrs[] = { 0x76, 0x77 };
    static const uint8_t ids[]   = { 0x58, 0x60, 0x56, 0x57 };

    for (size_t ai = 0; ai < sizeof(addrs); ++ai) {
        uint8_t addr = addrs[ai];
        uint8_t id = 0;

        if (!i2c_read_regs(I2C_BMP_PORT, addr, 0xD0, &id, 1)) {
            continue;
        }

        bool id_ok = false;
        for (size_t ii = 0; ii < sizeof(ids); ++ii) {
            if (id == ids[ii]) {
                id_ok = true;
                break;
            }
        }
        if (!id_ok) {
            continue;
        }

        // м'який ресет (0xE0 = 0xB6), потім чекаємо копію NVM
        i2c_write_reg(I2C_BMP_PORT, addr, 0xE0, 0xB6);
        vTaskDelay(pdMS_TO_TICKS(10));

        // 0x88: 26 байт калібрувальних коефіцієнтів
        uint8_t cal[26];
        if (!i2c_read_regs(I2C_BMP_PORT, addr, 0x88, cal, sizeof(cal))) {
            continue;
        }

        bool all_zero = true;
        bool all_ff = true;
        for (size_t i = 0; i < sizeof(cal); ++i) {
            if (cal[i] != 0x00) all_zero = false;
            if (cal[i] != 0xFF) all_ff = false;
        }
        if (all_zero || all_ff) {
            continue;
        }

        bmp280_calib_t *c = &s->bmp_calib;
        c->dig_T1 = (uint16_t)(cal[0]  | (cal[1]  << 8));
        c->dig_T2 = (int16_t) (cal[2]  | (cal[3]  << 8));
        c->dig_T3 = (int16_t) (cal[4]  | (cal[5]  << 8));
        c->dig_P1 = (uint16_t)(cal[6]  | (cal[7]  << 8));
        c->dig_P2 = (int16_t) (cal[8]  | (cal[9]  << 8));
        c->dig_P3 = (int16_t) (cal[10] | (cal[11] << 8));
        c->dig_P4 = (int16_t) (cal[12] | (cal[13] << 8));
        c->dig_P5 = (int16_t) (cal[14] | (cal[15] << 8));
        c->dig_P6 = (int16_t) (cal[16] | (cal[17] << 8));
        c->dig_P7 = (int16_t) (cal[18] | (cal[19] << 8));
        c->dig_P8 = (int16_t) (cal[20] | (cal[21] << 8));
        c->dig_P9 = (int16_t) (cal[22] | (cal[23] << 8));
        c->t_fine = 0;

        if (c->dig_T1 == 0 || c->dig_P1 == 0) {
            continue;
        }

        // 0xF5 config: t_standby 63 мс, фільтр x4
        if (!i2c_write_reg(I2C_BMP_PORT, addr, 0xF5, 0x28)) {
            continue;
        }
        // 0xF4 ctrl_meas: oversampling T x2, P x16, режим normal
        if (!i2c_write_reg(I2C_BMP_PORT, addr, 0xF4, 0x57)) {
            continue;
        }

        s->bmp_addr = addr;
        return true;
    }

    return false;
}

// 0xF7 читаємо 6 байт: press (20 біт) + temp (20 біт)
static bool bmp_read(sensors_t *s, float *temp_c, float *press_pa)
{
    uint8_t d[6];
    if (!i2c_read_regs(I2C_BMP_PORT, s->bmp_addr, 0xF7, d, sizeof(d))) {
        return false;
    }

    int32_t adc_p = (int32_t)(((uint32_t)d[0] << 12) |
                              ((uint32_t)d[1] << 4) |
                              ((uint32_t)d[2] >> 4));
    int32_t adc_t = (int32_t)(((uint32_t)d[3] << 12) |
                              ((uint32_t)d[4] << 4) |
                              ((uint32_t)d[5] >> 4));

    if (adc_t == 0x80000) { // невалідний семпл температури
        return false;
    }

    bmp280_calib_t *c = &s->bmp_calib;

    double var1 = ((double)adc_t / 16384.0 - (double)c->dig_T1 / 1024.0) *
                  (double)c->dig_T2;
    double var2 = ((double)adc_t / 131072.0 - (double)c->dig_T1 / 8192.0);
    var2 = var2 * var2 * (double)c->dig_T3;
    c->t_fine = (int32_t)(var1 + var2);
    double temperature = (var1 + var2) / 5120.0;

    var1 = ((double)c->t_fine / 2.0) - 64000.0;
    var2 = var1 * var1 * (double)c->dig_P6 / 32768.0;
    var2 = var2 + var1 * (double)c->dig_P5 * 2.0;
    var2 = (var2 / 4.0) + ((double)c->dig_P4 * 65536.0);
    var1 = ((double)c->dig_P3 * var1 * var1 / 524288.0 +
            (double)c->dig_P2 * var1) / 524288.0;
    var1 = (1.0 + var1 / 32768.0) * (double)c->dig_P1;
    if (var1 == 0.0) {
        return false;
    }

    double pressure = 1048576.0 - (double)adc_p;
    pressure = (pressure - (var2 / 4096.0)) * 6250.0 / var1;
    var1 = (double)c->dig_P9 * pressure * pressure / 2147483648.0;
    var2 = pressure * (double)c->dig_P8 / 32768.0;
    pressure = pressure + (var1 + var2 + (double)c->dig_P7) / 16.0;

    *temp_c = (float)temperature;
    *press_pa = (float)pressure; // в Па, в hPa ділимо на 100 трохи далі
    return true;
}

/* ------------------------------------------------------------------ */
// MPU6050
static bool mpu_write(sensors_t *s, uint8_t reg, uint8_t val)
{
    return i2c_write_reg(I2C_MPU_PORT, s->mpu_addr, reg, val);
}

static bool mpu_init(sensors_t *s)
{
    static const uint8_t addrs[] = { 0x68, 0x69 };

    for (size_t ai = 0; ai < sizeof(addrs); ++ai) {
        uint8_t addr = addrs[ai];

        // WHO_AM_I суворо не перевіряємо: клони/MPU6500 віддають різні значення
        // (0x70/0x71/0x74/0x98), але регістри даних ті самі. Достатньо ACK.
        if (!i2c_probe(I2C_MPU_PORT, addr)) {
            continue;
        }

        s->mpu_addr = addr;

        if (!mpu_write(s, 0x6B, 0x00)) { // PWR_MGMT_1: будимо
            continue;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
        mpu_write(s, 0x1C, 0x10); // ACCEL_CONFIG: ±8 g
        mpu_write(s, 0x1B, 0x08); // GYRO_CONFIG: ±500 deg/s
        mpu_write(s, 0x1A, 0x02); // DLPF ~94 Hz

        uint8_t who = 0;
        if (i2c_read_regs(I2C_MPU_PORT, addr, 0x75, &who, 1)) { // 0x75 = WHO_AM_I
            s->health->mpu_who_am_i = who;
        }
        return true;
    }

    return false;
}

// 0x3B...0x40 = ACCEL_X/Y/ZOUT_H/L, big-endian
static bool mpu_read_motion(sensors_t *s, float *ax, float *ay, float *az)
{
    uint8_t d[6];
    if (!i2c_read_regs(I2C_MPU_PORT, s->mpu_addr, 0x3B, d, sizeof(d))) {
        return false;
    }

    int16_t raw[3];
    raw[0] = (int16_t)((d[0] << 8) | d[1]);
    raw[1] = (int16_t)((d[2] << 8) | d[3]);
    raw[2] = (int16_t)((d[4] << 8) | d[5]);

    if (raw[0] == 0 && raw[1] == 0 && raw[2] == 0) {
        return false;
    }

    *ax = (float)raw[0] / ACC_LSB_PER_G * GRAVITY;
    *ay = (float)raw[1] / ACC_LSB_PER_G * GRAVITY;
    *az = (float)raw[2] / ACC_LSB_PER_G * GRAVITY;
    return true;
}

/* ------------------------------------------------------------------ */
// NMEA-парсер під RMC і GGA — більше нічого не треба
static int hex_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static int split_fields(char *s, char **out, int max_fields)
{
    if (!s || max_fields <= 0) {
        return 0;
    }
    int n = 0;
    out[n++] = s;
    for (; *s; ++s) {
        if (*s == ',') {
            *s = '\0';
            if (n < max_fields) {
                out[n++] = s + 1;
            }
        }
    }
    return n;
}

static bool parse_two_digits(const char *s, int *v)
{
    if (!s || !isdigit((unsigned char)s[0]) || !isdigit((unsigned char)s[1])) {
        return false;
    }
    *v = (s[0] - '0') * 10 + (s[1] - '0');
    return true;
}

static bool parse_coord(const char *val, const char *hemi, double *out)
{
    if (!val || !val[0]) {
        return false;
    }

    char *end = NULL;
    double raw = strtod(val, &end);
    if (end == val || !isfinite(raw) || raw < 0.0) {
        return false;
    }

    double deg = floor(raw / 100.0);
    double min = raw - deg * 100.0;
    if (min < 0.0 || min >= 60.0) {
        return false;
    }

    double res = deg + min / 60.0;
    if (hemi && (*hemi == 'S' || *hemi == 'W')) {
        res = -res;
    }

    double limit = 180.0;
    if (hemi && (*hemi == 'N' || *hemi == 'S')) {
        limit = 90.0;
    }
    if (res < -limit || res > limit) {
        return false;
    }

    *out = res;
    return true;
}

static void parse_time_field(gps_parser_t *g, const char *s)
{
    int h, m, sec;
    if (!s || strlen(s) < 6 ||
        !parse_two_digits(s, &h) ||
        !parse_two_digits(s + 2, &m) ||
        !parse_two_digits(s + 4, &sec) ||
        h > 23 || m > 59 || sec > 59) {
        g->time_valid = false;
        return;
    }
    g->hour = h;
    g->minute = m;
    g->second = sec;
    g->time_valid = true;
}

static void parse_date_field(gps_parser_t *g, const char *s)
{
    int d, m, y;
    if (!s || strlen(s) < 6 ||
        !parse_two_digits(s, &d) ||
        !parse_two_digits(s + 2, &m) ||
        !parse_two_digits(s + 4, &y) ||
        d < 1 || d > 31 || m < 1 || m > 12) {
        g->date_valid = false;
        return;
    }
    g->day = d;
    g->month = m;
    g->year = 2000 + y;
    g->date_valid = true;
}

static void parse_rmc(gps_parser_t *g, char **f, int n)
{
    if (n < 10) {
        return;
    }

    parse_time_field(g, f[1]);
    parse_date_field(g, f[9]);

    if (f[2][0] != 'A') {
        return; // статус V = фіксу в цьому реченні немає
    }

    double lat, lon;
    if (parse_coord(f[3], f[4], &lat) && parse_coord(f[5], f[6], &lon)) {
        g->lat = lat;
        g->lon = lon;
        g->loc_valid = true;
        g->last_fix_ms = millis_now();
    }

    if (f[7][0]) {
        g->speed_kmph = (float)(strtod(f[7], NULL) * 1.852); // вузли -> км/год
        g->speed_valid = true;
    } else {
        g->speed_valid = false;
    }
}

static void parse_gga(gps_parser_t *g, char **f, int n)
{
    if (n < 10) {
        return;
    }

    if (atoi(f[6]) <= 0) {
        return; // якість фіксу 0
    }

    double lat, lon;
    if (parse_coord(f[2], f[3], &lat) && parse_coord(f[4], f[5], &lon)) {
        g->lat = lat;
        g->lon = lon;
        g->loc_valid = true;
        g->last_fix_ms = millis_now();
    }
}

static void gps_process_line(gps_parser_t *g, char *line)
{
    if (line[0] != '$') {
        return;
    }

    char *star = strchr(line, '*');
    if (!star) {
        return;
    }

    uint8_t checksum = 0;
    for (char *p = line + 1; p < star; ++p) {
        checksum ^= (uint8_t)*p;
    }

    if (!star[1] || !star[2]) {
        return;
    }

    int hi = hex_value(star[1]);
    int lo = hex_value(star[2]);
    if (hi < 0 || lo < 0 || ((hi << 4) | lo) != checksum) {
        return;
    }

    *star = '\0';

    char *fields[24];
    int n = split_fields(line + 1, fields, (int)(sizeof(fields) / sizeof(fields[0])));
    if (n == 0) {
        return;
    }

    // Talker ID може бути GP, GN, GL, GA, BD...; тип речення — останні 3 символи
    size_t type_len = strlen(fields[0]);
    if (type_len < 3) {
        return;
    }
    const char *type = fields[0] + type_len - 3;

    if (strcmp(type, "RMC") == 0) {
        parse_rmc(g, fields, n);
    } else if (strcmp(type, "GGA") == 0) {
        parse_gga(g, fields, n);
    }
}

static void gps_encode(gps_parser_t *g, char c)
{
    g->chars_processed++;

    if (c == '$') {
        g->line_len = 0;
        g->line[g->line_len++] = c;
        return;
    }

    if (g->line_len == 0) {
        return; // чекаємо на початок речення
    }

    if (c == '\n') {
        g->line[g->line_len] = '\0';
        gps_process_line(g, g->line);
        g->line_len = 0;
        return;
    }

    if (c == '\r') {
        return;
    }

    if (g->line_len < sizeof(g->line) - 1) {
        g->line[g->line_len++] = c;
    } else {
        g->line_len = 0; // переповнення: перезапуск на наступному '$'
    }
}

/* ------------------------------------------------------------------ */
// Стан GPS для діагностики та фіксу
static void update_gps_health(sensors_t *s)
{
    uint32_t now = millis_now();
    uint32_t chars = s->gps.chars_processed;
    uint32_t since = now - s->gps_start_ms;
    uint32_t age = now - s->gps.last_fix_ms;

    bool fix = s->gps.loc_valid && (age < GPS_FIX_MAX_AGE_MS);

    s->health->gps_chars = chars;
    s->health->gps_fix = fix;

    if (chars == 0) {
        if (since >= GPS_UART_TIMEOUT_MS) {
            module_health_set_code(&s->health->gps, false, ERR_GPS_UART_OFFLINE);
        } else {
            module_health_set(&s->health->gps, true, ERR_NONE, "Waiting for NMEA data");
        }
    } else if (!fix) {
        // UART живий (ok = true), але фіксу ще нема -> код 301
        module_health_set(&s->health->gps, true, ERR_GPS_NO_SIGNAL,
                          since < GPS_FIX_TIMEOUT_MS ? "Searching satellites"
                                                     : "No satellite fix (timeout)");
    } else {
        module_health_set(&s->health->gps, true, ERR_NONE, "Fix acquired");
    }
}

/* ------------------------------------------------------------------ */
// Публічне API
void sensors_init(sensors_t *s, system_health_t *health)
{
    memset(s, 0, sizeof(*s));
    s->health = health;
    s->mpu_addr = 0x68;

    // шина 0 — BMP280, шина 1 — MPU6050, два незалежні контролери ESP32
    i2c_bus_init(I2C_BMP_PORT, PIN_I2C1_SDA, PIN_I2C1_SCL);
    i2c_bus_init(I2C_MPU_PORT, PIN_I2C2_SDA, PIN_I2C2_SCL);

    s->bmp_present = bmp_init(s);
    s->mpu_present = mpu_init(s);

    if (s->bmp_present) {
        module_health_set_code(&health->bmp, true, ERR_NONE);
    } else {
        module_health_set_code(&health->bmp, false, ERR_BMP_NOT_FOUND);
    }

    if (s->mpu_present) {
        module_health_set_code(&health->mpu, true, ERR_NONE);
    } else {
        module_health_set_code(&health->mpu, false, ERR_MPU_NOT_FOUND);
    }

    // GPS UART. Більший RX-буфер: Wi-Fi/HTTP можуть на мить «заморозити» loop
    uart_config_t uart_cfg = {
        .baud_rate = GPS_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    uart_param_config(GPS_UART, &uart_cfg);
    uart_set_pin(GPS_UART, PIN_GPS_TX, PIN_GPS_RX,
                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_driver_install(GPS_UART, 1024, 0, 0, NULL, 0);

    s->gps_start_ms = millis_now();
    s->last_retry_ms = millis_now();
    module_health_set(&health->gps, true, ERR_NONE, "Waiting for NMEA data");
}

void sensors_update(sensors_t *s)
{
    uint8_t buf[64];
    int n;

    while ((n = uart_read_bytes(GPS_UART, buf, sizeof(buf), 0)) > 0) {
        for (int i = 0; i < n; ++i) {
            gps_encode(&s->gps, (char)buf[i]);
        }
    }

    uint32_t now = millis_now();
    if (!s->mpu_present || now < s->poll_pause_until ||
        now - s->last_poll_ms < SHOCK_POLL_MS) {
        return;
    }
    s->last_poll_ms = now;

    float ax, ay, az;
    if (mpu_read_motion(s, &ax, &ay, &az)) {
        s->poll_fails = 0;
        float g = sqrtf(ax * ax + ay * ay + az * az) / GRAVITY;
        if (g > s->peak_g) {
            s->peak_g = g;
        }
    } else if (++s->poll_fails >= 5) {
        // датчик зник — пауза на 1 с, щоб не вантажити I2C таймаутами
        s->poll_fails = 0;
        s->poll_pause_until = now + 1000;
    }
}

static void retry_missing(sensors_t *s)
{
    uint32_t now = millis_now();
    if ((s->bmp_present && s->mpu_present) ||
        (now - s->last_retry_ms < RETRY_INIT_MS)) {
        return;
    }
    s->last_retry_ms = now;

    if (!s->bmp_present) {
        s->bmp_present = bmp_init(s);
    }
    if (!s->mpu_present) {
        s->mpu_present = mpu_init(s);
    }
}

void sensors_sample(sensors_t *s, telemetry_t *t)
{
    retry_missing(s);

    /* BMP280 */
    t->bmp_valid = false;
    if (s->bmp_present) {
        float temp = 0.0f;
        float pres = 0.0f;
        if (bmp_read(s, &temp, &pres) &&
            isfinite(temp) && isfinite(pres) &&
            pres > 30000.0f && pres < 110000.0f) {
            t->temp_c = temp;
            t->pressure_hpa = pres / 100.0f;
            t->bmp_valid = true;
            module_health_set_code(&s->health->bmp, true, ERR_NONE);
        } else {
            module_health_set_code(&s->health->bmp, false, ERR_BMP_READ_FAIL);
        }
    } else {
        module_health_set_code(&s->health->bmp, false, ERR_BMP_NOT_FOUND);
    }

    /* MPU6050 */
    t->mpu_valid = false;
    if (s->mpu_present) {
        float ax, ay, az;
        if (mpu_read_motion(s, &ax, &ay, &az)) {
            t->roll = atan2f(ay, az) * RAD_TO_DEG;
            t->pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;
            t->g_force = sqrtf(ax * ax + ay * ay + az * az) / GRAVITY;
            t->g_peak = (s->peak_g > t->g_force) ? s->peak_g : t->g_force;
            t->shock = (t->g_peak >= SHOCK_G_THRESHOLD);
            t->mpu_valid = true;
            module_health_set_code(&s->health->mpu, true, ERR_NONE);
        } else {
            module_health_set_code(&s->health->mpu, false, ERR_MPU_READ_FAIL);
        }
    } else {
        module_health_set_code(&s->health->mpu, false, ERR_MPU_NOT_FOUND);
    }

    /* GPS */
    update_gps_health(s);
    t->gps_fix = s->health->gps_fix;
    if (t->gps_fix) {
        t->lat = s->gps.lat;
        t->lon = s->gps.lon;
        t->speed_kmh = s->gps.speed_valid ? s->gps.speed_kmph : 0.0f;
    }

    // час з GPS. Валідний GPS-час після ~2030 не буває, тому ділимо по модулю
    if (s->gps.date_valid && s->gps.time_valid && s->gps.year > 2000) {
        unsigned year   = (unsigned)s->gps.year   % 10000u;
        unsigned month  = (unsigned)s->gps.month  % 100u;
        unsigned day    = (unsigned)s->gps.day    % 100u;
        unsigned hour   = (unsigned)s->gps.hour   % 100u;
        unsigned minute = (unsigned)s->gps.minute % 100u;
        unsigned second = (unsigned)s->gps.second % 100u;

        snprintf(t->utc, sizeof(t->utc), "%04u-%02u-%02uT%02u:%02u:%02uZ",
                 year, month, day, hour, minute, second);
    } else {
        t->utc[0] = '\0';
    }
}

void sensors_reset_peak(sensors_t *s)
{
    s->peak_g = 0.0f;
}
