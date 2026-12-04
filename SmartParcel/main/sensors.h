#ifndef SMARTPARCEL_SENSORS_H
#define SMARTPARCEL_SENSORS_H

#include <stdbool.h>
#include <stdint.h>

#include "bmp280.h"
#include "nmea.h"
#include "telemetry.h"

/* Sensors manager context */
typedef struct {
    system_health_t *health;

    bool    bmp_present;
    uint8_t bmp_addr;
    bmp280_calib_t bmp_calib;

    bool    mpu_present;
    uint8_t mpu_addr;

    gps_parser_t gps;

    uint32_t gps_start_ms;
    uint32_t last_retry_ms;
    uint32_t last_poll_ms;
    uint32_t poll_pause_until;
    uint8_t  poll_fails;
    float    peak_g;
} sensors_t;

/* Initialise I2C buses, sensors and GPS UART. */
void sensors_init(sensors_t *s, system_health_t *health);

/* Call often: feeds GPS and catches g-force peaks. */
void sensors_update(sensors_t *s);

/* Snapshot all sensors and update health. */
void sensors_sample(sensors_t *s, telemetry_t *t);

/* Reset g peak after a record has been stored. */
void sensors_reset_peak(sensors_t *s);

#endif /* SMARTPARCEL_SENSORS_H */