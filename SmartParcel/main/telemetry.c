#include "telemetry.h"

#include <stdio.h>
#include <string.h>

// Записує повідомлення модулю здоров'я
void module_health_set(module_health_t *m, bool ok, uint16_t code, const char *msg)
{
    if (!m) {
        return;
    }
    m->ok = ok;
    m->code = code;
    snprintf(m->msg, sizeof(m->msg), "%s", msg ? msg : "");
}

// Те саме, але повідомлення беремо з таблиці кодів
void module_health_set_code(module_health_t *m, bool ok, uint16_t code)
{
    module_health_set(m, ok, code, error_message(code));
}

// Все завантажується як "поки не ініціалізовано"
void system_health_init(system_health_t *h)
{
    if (!h) {
        return;
    }
    memset(h, 0, sizeof(*h));
    module_health_set(&h->bmp, false, ERR_NONE, "Not initialised");
    module_health_set(&h->mpu, false, ERR_NONE, "Not initialised");
    module_health_set(&h->gps, false, ERR_NONE, "Not initialised");
    module_health_set(&h->spiffs, false, ERR_NONE, "Not initialised");
}

// Загальний статус для стартового звіту
const char *system_health_overall_status(const system_health_t *h)
{
    if (h->spiffs.code == ERR_SPIFFS_MOUNT_FAIL) {
        return "ERROR";
    }
    if (h->bmp.code || h->mpu.code || h->gps.code || h->spiffs.code) {
        return "WARNING";
    }
    return "OK";
}

const char *jbool(bool b)
{
    return b ? "true" : "false";
}

// Один запис телеметрії = один JSON-рядок.
// Робимо вручну, без JSON-бібліотеки — щоб не тягнути зайве в прошивку.
size_t telemetry_to_json(const telemetry_t *t, char *out, size_t cap)
{
    // UTC час з GPS; якщо ще нема фіксу — поле відсутнє
    char time_field[48];
    if (t->utc[0]) {
        snprintf(time_field, sizeof(time_field), ",\"time\":\"%s\"", t->utc);
    } else {
        time_field[0] = '\0';
    }

    // BMP280: без валідного виміру шлемо null
    char bmp_field[96];
    if (t->bmp_valid) {
        snprintf(bmp_field, sizeof(bmp_field),
                 ",\"temp\":%.2f,\"pressure\":%.2f", t->temp_c, t->pressure_hpa);
    } else {
        snprintf(bmp_field, sizeof(bmp_field),
                 ",\"temp\":null,\"pressure\":null");
    }

    // Accel переводимо в м/с², бо бекенд і фронт рахують саме в них
    float  accel_ms2 = t->mpu_valid ? (t->g_peak * GRAVITY) : 0.0f;
    char   mpu_field[128];
    if (t->mpu_valid) {
        snprintf(mpu_field, sizeof(mpu_field),
                 ",\"shock\":%s,\"accel\":%.2f,\"pitch\":%.1f,\"roll\":%.1f",
                 jbool(t->shock), accel_ms2, t->pitch, t->roll);
    } else {
        snprintf(mpu_field, sizeof(mpu_field),
                 ",\"shock\":false,\"accel\":0.00,\"pitch\":0.0,\"roll\":0.0");
    }

    // GPS: без фіксу координати null
    char gps_field[128];
    if (t->gps_fix) {
        snprintf(gps_field, sizeof(gps_field),
                 ",\"lat\":%.6f,\"lng\":%.6f,\"speed\":%.1f",
                 t->lat, t->lon, t->speed_kmh);
    } else {
        snprintf(gps_field, sizeof(gps_field),
                 ",\"lat\":null,\"lng\":null,\"speed\":0");
    }

    return (size_t)snprintf(out, cap,
                            "{\"boot_count\":%lu%s%s%s%s}",
                            (unsigned long)t->boot, time_field, bmp_field,
                            mpu_field, gps_field);
}