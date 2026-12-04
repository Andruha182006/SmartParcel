#ifndef SMARTPARCEL_TELEMETRY_H
#define SMARTPARCEL_TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config.h"

/* ------------------------------------------------------------------ */
/* Здоров'я модулів                                                     */
/* ------------------------------------------------------------------ */
typedef struct {
    bool     ok;
    uint16_t code;
    char     msg[96];
} module_health_t;

typedef struct {
    module_health_t bmp;
    module_health_t mpu;
    module_health_t gps;
    module_health_t spiffs;

    bool     gps_fix;
    uint32_t gps_chars;    // скільки символів NMEA обробили
    uint8_t  mpu_who_am_i; // діагностика: значення регістра WHO_AM_I
} system_health_t;

void        module_health_set(module_health_t *m, bool ok, uint16_t code, const char *msg);
void        module_health_set_code(module_health_t *m, bool ok, uint16_t code);
void        system_health_init(system_health_t *h);

// OK / WARNING / ERROR
const char *system_health_overall_status(const system_health_t *h);

/* ------------------------------------------------------------------ */
/* Інформація про пристрій                                              */
/* ------------------------------------------------------------------ */
typedef struct {
    uint32_t boot_count;
    char     wakeup_reason[20];
} device_info_t;

/* ------------------------------------------------------------------ */
/* Запис телеметрії                                                     */
/* ------------------------------------------------------------------ */
typedef struct {
    uint32_t seq;
    uint32_t boot;
    char     wakeup[20];

    bool  bmp_valid;
    float temp_c;
    float pressure_hpa;

    bool  mpu_valid;
    float roll;
    float pitch;
    float g_force;
    float g_peak;
    bool  shock;

    bool   gps_fix;
    double lat;
    double lon;
    float  speed_kmh;
    char   utc[24]; // "2026-11-11T22:10:34Z" або пусто
} telemetry_t;

const char *jbool(bool b);

// Серіалізація одного запису в JSON-рядок.
// Повертає скільки байт записалося б (snprintf semantics).
size_t telemetry_to_json(const telemetry_t *t, char *out, size_t cap);

#endif /* SMARTPARCEL_TELEMETRY_H */