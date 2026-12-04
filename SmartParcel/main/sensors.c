#include "sensors.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bmp280.h"
#include "config.h"
#include "imu.h"
#include "nmea.h"

#define I2C_BMP_PORT I2C_NUM_0
#define I2C_MPU_PORT I2C_NUM_1
#define GPS_UART     UART_NUM_2

/* ------------------------------------------------------------------ */
/* Low level I2C helpers                                               */
/* ------------------------------------------------------------------ */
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
/* BMP280 driver                                                       */
/* ------------------------------------------------------------------ */
static bool bmp_init(sensors_t *s)
{
    static const uint8_t addrs[] = { 0x76, 0x77 };
    static const uint8_t ids[]   = { 0x58, 0x60, 0x56, 0x57 };

    for (size_t ai = 0; ai < sizeof(addrs); ++ai) {
        uint8_t addr = addrs[ai];
        uint8_t id = 0;

        if (!i2c_read_regs(I2C_BMP_PORT, addr, 0xD0, &id, 1)) { /* chip id */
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

        /* soft reset (0xE0 = 0xB6), потім чекаємо копію NVM */
        i2c_write_reg(I2C_BMP_PORT, addr, 0xE0, 0xB6);
        vTaskDelay(pdMS_TO_TICKS(10));

        /* 0x88: 26 байт калібрувальних коефіцієнтів */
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
            continue; /* клон, який не віддає калібровку */
        }

        bmp280_calib_t *c = &s->bmp_calib;
        bmp280_parse_calib(c, cal);

        if (c->dig_T1 == 0 || c->dig_P1 == 0) {
            continue;
        }

        /* 0xF5 config: t_standby 63 мс, фільтр x4 */
        if (!i2c_write_reg(I2C_BMP_PORT, addr, 0xF5, 0x28)) {
            continue;
        }
        /* 0xF4 ctrl_meas: oversampling T x2, P x16, режим normal */
        if (!i2c_write_reg(I2C_BMP_PORT, addr, 0xF4, 0x57)) {
            continue;
        }

        s->bmp_addr = addr;
        return true;
    }

    return false;
}

static bool bmp_read(sensors_t *s, double *temp_c, double *press_pa)
{
    /* 0xF7: 6 байт — press (20 біт) + temp (20 біт) */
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

    /* сама компенсація — у bmp280.c, щоб її можна було тестувати на ПК */
    return bmp280_compensate(&s->bmp_calib, adc_t, adc_p, temp_c, press_pa);
}

/* ------------------------------------------------------------------ */
/* MPU6050 driver                                                      */
/* ------------------------------------------------------------------ */
static bool mpu_write(sensors_t *s, uint8_t reg, uint8_t val)
{
    return i2c_write_reg(I2C_MPU_PORT, s->mpu_addr, reg, val);
}

static bool mpu_init(sensors_t *s)
{
    static const uint8_t addrs[] = { 0x68, 0x69 };

    for (size_t ai = 0; ai < sizeof(addrs); ++ai) {
        uint8_t addr = addrs[ai];

        /* WHO_AM_I суворо не перевіряємо: клони/MPU6500 віддають різні значення
         * (0x70/0x71/0x74/0x98), але регістри даних ті самі. Достатньо ACK. */
        if (!i2c_probe(I2C_MPU_PORT, addr)) {
            continue;
        }

        s->mpu_addr = addr;

        if (!mpu_write(s, 0x6B, 0x00)) { /* PWR_MGMT_1: будимо */
            continue;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
        mpu_write(s, 0x1C, 0x10); /* ACCEL_CONFIG: ±8 g */
        mpu_write(s, 0x1B, 0x08); /* GYRO_CONFIG: ±500 deg/s */
        mpu_write(s, 0x1A, 0x02); /* DLPF ~94 Hz */

        uint8_t who = 0;
        if (i2c_read_regs(I2C_MPU_PORT, addr, 0x75, &who, 1)) { /* WHO_AM_I */
            s->health->mpu_who_am_i = who;
        }
        return true;
    }

    return false;
}

/* 0x3B...0x40 = ACCEL_X/Y/ZOUT_H/L, big-endian */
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
        return false; /* зависший чіп/відірваний чіп */
    }

    *ax = imu_raw_to_ms2(raw[0]);
    *ay = imu_raw_to_ms2(raw[1]);
    *az = imu_raw_to_ms2(raw[2]);
    return true;
}

/* ------------------------------------------------------------------ */
/* GPS health                                                          */
/* ------------------------------------------------------------------ */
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
        /* UART живий (ok = true), але фіксу ще нема -> код 301 */
        module_health_set(&s->health->gps, true, ERR_GPS_NO_SIGNAL,
                          since < GPS_FIX_TIMEOUT_MS ? "Searching satellites"
                                                     : "No satellite fix (timeout)");
    } else {
        module_health_set(&s->health->gps, true, ERR_NONE, "Fix acquired");
    }
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */
void sensors_init(sensors_t *s, system_health_t *health)
{
    memset(s, 0, sizeof(*s));
    s->health = health;
    s->mpu_addr = 0x68;
    nmea_reset(&s->gps);

    /* шина 0 — BMP280, шина 1 — MPU6050, два незалежні контролери ESP32 */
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

    /* GPS UART. Більший RX-буфер: Wi-Fi/HTTP можуть на мить «заморозити» loop */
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
        uint32_t now = millis_now();
        for (int i = 0; i < n; ++i) {
            nmea_feed(&s->gps, (char)buf[i], now);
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
        if (imu_compute_g(ax, ay, az) > s->peak_g) {
            s->peak_g = imu_compute_g(ax, ay, az);
        }
    } else if (++s->poll_fails >= 5) {
        /* датчик зник — пауза на 1 с, щоб не вантажити I2C таймаутами */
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
        double temp = 0.0;
        double pres = 0.0;
        if (bmp_read(s, &temp, &pres) &&
            isfinite(temp) && isfinite(pres) &&
            pres > 30000.0 && pres < 110000.0) {
            t->temp_c = (float)temp;
            t->pressure_hpa = (float)(pres / 100.0);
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
            t->g_force = imu_compute_g(ax, ay, az);
            t->g_peak = (s->peak_g > t->g_force) ? s->peak_g : t->g_force;
            t->shock = imu_is_shock(t->g_peak, SHOCK_G_THRESHOLD);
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

    nmea_format_utc(&s->gps, t->utc, sizeof(t->utc));
}

void sensors_reset_peak(sensors_t *s)
{
    s->peak_g = 0.0f;
}