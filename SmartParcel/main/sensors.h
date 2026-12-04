#ifndef SMARTPARCEL_SENSORS_H
#define SMARTPARCEL_SENSORS_H

#include <stdbool.h>
#include <stdint.h>

#include "telemetry.h"

// Калібрувальні коефіцієнти BMP280 з NVM датчика
typedef struct {
    uint16_t dig_T1;
    int16_t  dig_T2;
    int16_t  dig_T3;
    uint16_t dig_P1;
    int16_t  dig_P2;
    int16_t  dig_P3;
    int16_t  dig_P4;
    int16_t  dig_P5;
    int16_t  dig_P6;
    int16_t  dig_P7;
    int16_t  dig_P8;
    int16_t  dig_P9;
    int32_t  t_fine;
} bmp280_calib_t;

// Мінімальний NMEA-парсер (замість TinyGPS++ з Arduino)
typedef struct {
    uint32_t chars_processed;

    bool     loc_valid;
    double   lat;
    double   lon;
    uint32_t last_fix_ms;

    bool  speed_valid;
    float speed_kmph;

    bool date_valid;
    int  year;
    int  month;
    int  day;

    bool time_valid;
    int  hour;
    int  minute;
    int  second;

    char   line[128];
    size_t line_len;
} gps_parser_t;

// Контекст менеджера датчиків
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

// Ініціалізація I2C-шин, датчиків і UART GPS
void sensors_init(sensors_t *s, system_health_t *health);

// Викликати часто: годуємо GPS і ловимо піки g
void sensors_update(sensors_t *s);

// Знімок усіх датчиків + оновлення здоров'я
void sensors_sample(sensors_t *s, telemetry_t *t);

// Скидаємо пік g після збереження запису
void sensors_reset_peak(sensors_t *s);

#endif /* SMARTPARCEL_SENSORS_H */