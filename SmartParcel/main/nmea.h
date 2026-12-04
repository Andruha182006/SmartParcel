#ifndef SMARTPARCEL_NMEA_H
#define SMARTPARCEL_NMEA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Мінімальний NMEA-парсер (заміна TinyGPS++ з Arduino-версії).
 * Підтримуються речення RMC (позиція/швидкість/дата/час) та GGA (фікс).
 * Чиста логіка: ні ESP-IDF, ні драйверів — тому тестується на хості. */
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

/* Скидає стан (залишаючи буфер). */
void nmea_reset(gps_parser_t *g);

/* Подає один символ із UART. Повертає true, якщо було опрацьовано речення. */
bool nmea_feed(gps_parser_t *g, char c, uint32_t now_ms);

/* Парсить цілий рядок "$....*CS". Повертає true, якщо речення розпізнано. */
bool nmea_parse_line(gps_parser_t *g, char *line, uint32_t now_ms);

/* Перевірка контрольної суми "$...*CS". */
bool nmea_checksum_ok(const char *line);

/* "YYYY-MM-DDTHH:MM:SSZ" або пустий рядок, якщо даних нема.
 * Кожне поле маскується по модулю, щоб буфер не переповнити. */
size_t nmea_format_utc(const gps_parser_t *g, char *out, size_t cap);

#endif /* SMARTPARCEL_NMEA_H */