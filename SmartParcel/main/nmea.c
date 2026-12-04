#include "nmea.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void nmea_reset(gps_parser_t *g)
{
    memset(g, 0, sizeof(*g));
}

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

/* NMEA координата: dddmm.mmmm + півсфера. */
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

static void parse_rmc(gps_parser_t *g, char **f, int n, uint32_t now_ms)
{
    if (n < 10) {
        return;
    }

    parse_time_field(g, f[1]);
    parse_date_field(g, f[9]);

    if (f[2][0] != 'A') {
        return; /* статус V: валідного фіксу в цьому реченні нема */
    }

    double lat, lon;
    if (parse_coord(f[3], f[4], &lat) && parse_coord(f[5], f[6], &lon)) {
        g->lat = lat;
        g->lon = lon;
        g->loc_valid = true;
        g->last_fix_ms = now_ms;
    }

    if (f[7][0]) {
        g->speed_kmph = (float)(strtod(f[7], NULL) * 1.852); /* вузли -> км/год */
        g->speed_valid = true;
    } else {
        g->speed_valid = false;
    }
}

static void parse_gga(gps_parser_t *g, char **f, int n, uint32_t now_ms)
{
    if (n < 10) {
        return;
    }

    if (atoi(f[6]) <= 0) {
        return; /* якість фіксу 0 */
    }

    double lat, lon;
    if (parse_coord(f[2], f[3], &lat) && parse_coord(f[4], f[5], &lon)) {
        g->lat = lat;
        g->lon = lon;
        g->loc_valid = true;
        g->last_fix_ms = now_ms;
    }
}

bool nmea_checksum_ok(const char *line)
{
    if (!line || line[0] != '$') {
        return false;
    }

    const char *star = strchr(line, '*');
    if (!star || !star[1] || !star[2]) {
        return false;
    }

    uint8_t checksum = 0;
    for (const char *p = line + 1; p < star; ++p) {
        checksum ^= (uint8_t)*p;
    }

    int hi = hex_value(star[1]);
    int lo = hex_value(star[2]);
    if (hi < 0 || lo < 0) {
        return false;
    }
    return ((hi << 4) | lo) == checksum;
}

bool nmea_parse_line(gps_parser_t *g, char *line, uint32_t now_ms)
{
    if (!nmea_checksum_ok(line)) {
        return false;
    }

    char *star = strchr(line, '*');
    if (star) {
        *star = '\0';
    }

    char *fields[24];
    int n = split_fields(line + 1, fields, (int)(sizeof(fields) / sizeof(fields[0])));
    if (n == 0) {
        return false;
    }

    /* Talker ID може бути GP, GN, GL, GA, BD, ... — тип речення останні 3 символи. */
    size_t type_len = strlen(fields[0]);
    if (type_len < 3) {
        return false;
    }
    const char *type = fields[0] + type_len - 3;

    if (strcmp(type, "RMC") == 0) {
        parse_rmc(g, fields, n, now_ms);
        return true;
    }
    if (strcmp(type, "GGA") == 0) {
        parse_gga(g, fields, n, now_ms);
        return true;
    }
    return false;
}

bool nmea_feed(gps_parser_t *g, char c, uint32_t now_ms)
{
    g->chars_processed++;

    if (c == '$') {
        g->line_len = 0;
        g->line[g->line_len++] = c;
        return false;
    }

    if (g->line_len == 0) {
        return false; /* чекаємо на початок речення */
    }

    if (c == '\n') {
        g->line[g->line_len] = '\0';
        bool parsed = nmea_parse_line(g, g->line, now_ms);
        g->line_len = 0;
        return parsed;
    }

    if (c == '\r') {
        return false;
    }

    if (g->line_len < sizeof(g->line) - 1) {
        g->line[g->line_len++] = c;
    } else {
        g->line_len = 0; /* переповнення: перезапуск на наступному '$' */
    }
    return false;
}

size_t nmea_format_utc(const gps_parser_t *g, char *out, size_t cap)
{
    if (!g->date_valid || !g->time_valid || g->year <= 2000) {
        if (cap > 0) {
            out[0] = '\0';
        }
        return 0;
    }

    /* Маскуємо всі поля по модулю: компілятор здатен довести, що рядок
     * always fits into telemetry_t.utc[24] (максимум 20 символів).
     * Це закриває -Werror=format-truncation у прошивці. */
    unsigned year   = (unsigned)g->year   % 10000u;
    unsigned month  = (unsigned)g->month  % 100u;
    unsigned day    = (unsigned)g->day    % 100u;
    unsigned hour   = (unsigned)g->hour   % 100u;
    unsigned minute = (unsigned)g->minute % 100u;
    unsigned second = (unsigned)g->second % 100u;

    return (size_t)snprintf(out, cap, "%04u-%02u-%02uT%02u:%02u:%02uZ",
                            year, month, day, hour, minute, second);
}