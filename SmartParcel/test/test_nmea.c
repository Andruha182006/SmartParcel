/* Host-юніт-тести NMEA-парсера (main/nmea.c).
 * Збірка: див. test/run_tests.sh
 */
#include <stdio.h>
#include <string.h>

#include "unity.h"
#include "nmea.h"

static gps_parser_t g;

void setUp(void)
{
    nmea_reset(&g);
}

void tearDown(void) {}

/* ---- контрольна сума ---- */

void test_checksum_valid(void)
{
    TEST_ASSERT_TRUE(nmea_checksum_ok("$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.0,W*6B"));
}

void test_checksum_invalid_detected(void)
{
    TEST_ASSERT_FALSE(nmea_checksum_ok("$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.0,W*00"));
}

void test_checksum_missing_star(void)
{
    TEST_ASSERT_FALSE(nmea_checksum_ok("$GPRMC,123519,A,4807.038,N"));
}

void test_checksum_non_hex(void)
{
    TEST_ASSERT_FALSE(nmea_checksum_ok("$GPRMC*ZZ"));
}

/* ---- RMC ---- */

void test_rmc_valid_fix(void)
{
    char line[] = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.0,W*6B";
    TEST_ASSERT_TRUE(nmea_parse_line(&g, line, 1000));
    TEST_ASSERT_TRUE(g.loc_valid);
    TEST_ASSERT_EQUAL_UINT32(1000, g.last_fix_ms);
    /* 4807.038' = 48 + 7.038/60 ; 01131.000' = 11 + 31/60 */
    TEST_ASSERT_FLOAT_WITHIN(0.001, 48.1173, g.lat);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 11.5167, g.lon);
    TEST_ASSERT_FLOAT_WITHIN(0.01, 22.4 * 1.852, g.speed_kmph);
    TEST_ASSERT_TRUE(g.speed_valid);
}

void test_rmc_south_west_negative_coords(void)
{
    /* 49°07.038' S = -49.8253 ; 011°31.000' W = -24.0113 */
    const char *body = "GPRMC,123519,A,4807.038,S,01131.000,W,022.4,084.4,230394,003.0,W";
    char buf[96];
    uint8_t cs = 0;
    for (const char *p = body; *p; ++p) {
        cs ^= (uint8_t)*p;
    }
    snprintf(buf, sizeof(buf), "$%s*%02X", body, cs);
    TEST_ASSERT_TRUE(nmea_checksum_ok(buf));
    TEST_ASSERT_TRUE(nmea_parse_line(&g, buf, 1));
    TEST_ASSERT_FLOAT_WITHIN(0.001, -48.1173, g.lat);
    TEST_ASSERT_FLOAT_WITHIN(0.001, -11.5167, g.lon);
}

void test_rmc_status_v_no_fix(void)
{
    /* Status 'V' — фіксу нема; суму рахуємо програмно */
    const char *body = "GPRMC,123519,V,4807.038,N,01131.000,E,022.4,084.4,230394,003.0,W";
    char buf[96];
    uint8_t cs = 0;
    for (const char *p = body; *p; ++p) {
        cs ^= (uint8_t)*p;
    }
    snprintf(buf, sizeof(buf), "$%s*%02X", body, cs);
    TEST_ASSERT_TRUE(nmea_parse_line(&g, buf, 1));
    TEST_ASSERT_FALSE(g.loc_valid);
}

void test_rmc_bad_checksum_ignored(void)
{
    char line[] = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.0,W*00";
    TEST_ASSERT_FALSE(nmea_parse_line(&g, line, 1));
    TEST_ASSERT_FALSE(g.loc_valid);
}

void test_rmc_time_and_date_parsed(void)
{
    char line[] = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.0,W*6B";
    TEST_ASSERT_TRUE(nmea_parse_line(&g, line, 1));
    TEST_ASSERT_TRUE(g.time_valid);
    TEST_ASSERT_EQUAL_INT(12, g.hour);
    TEST_ASSERT_EQUAL_INT(35, g.minute);
    TEST_ASSERT_EQUAL_INT(19, g.second);
    TEST_ASSERT_TRUE(g.date_valid);
    TEST_ASSERT_EQUAL_INT(2094, g.year);
    TEST_ASSERT_EQUAL_INT(3, g.month);
    TEST_ASSERT_EQUAL_INT(23, g.day);
}

/* ---- GGA ---- */

void test_gga_quality_zero_means_no_fix(void)
{
    const char *body = "GPGGA,123519,4807.038,N,01131.000,E,0,08,0.9,545.4,M,46.9,M,,";
    char buf[96];
    uint8_t cs = 0;
    for (const char *p = body; *p; ++p) {
        cs ^= (uint8_t)*p;
    }
    snprintf(buf, sizeof(buf), "$%s*%02X", body, cs);
    TEST_ASSERT_TRUE(nmea_parse_line(&g, buf, 1));
    TEST_ASSERT_FALSE(g.loc_valid); /* quality 0 */
}

void test_gga_valid_fix(void)
{
    const char *body = "GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,";
    char buf[96];
    uint8_t cs = 0;
    for (const char *p = body; *p; ++p) {
        cs ^= (uint8_t)*p;
    }
    snprintf(buf, sizeof(buf), "$%s*%02X", body, cs);
    TEST_ASSERT_TRUE(nmea_parse_line(&g, buf, 1));
    TEST_ASSERT_TRUE(g.loc_valid);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 48.1173, g.lat);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 11.5167, g.lon);
}

/* ---- потокове подавання символів ---- */

void test_feed_char_by_char(void)
{
    const char *line = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.0,W*6B\r\n";
    bool parsed = false;
    for (const char *p = line; *p; ++p) {
        if (nmea_feed(&g, *p, 500)) {
            parsed = true;
        }
    }
    TEST_ASSERT_TRUE(parsed);
    TEST_ASSERT_TRUE(g.loc_valid);
    TEST_ASSERT_EQUAL_UINT32(500, g.last_fix_ms);
    TEST_ASSERT_TRUE(g.chars_processed > 60);
}

void test_garbage_between_dollar_is_ignored(void)
{
    for (const char *p = "!!!!!!!!"; *p; ++p) {
        nmea_feed(&g, *p, 0);
    }
    TEST_ASSERT_FALSE(g.loc_valid);
    TEST_ASSERT_FALSE(nmea_parse_line(&g, (char *)"junk", 0));
}

void test_line_overflow_is_handled(void)
{
    /* 200 символів підряд > sizeof(g.line)-1: має відбутись перезапуск,
     * а не запис за межі масиву (перевіряємо, що парсер живий). */
    for (int i = 0; i < 200; ++i) {
        nmea_feed(&g, (char)('A' + (i % 26)), 0);
    }
   TEST_ASSERT_EQUAL_UINT(0, g.line_len);
    TEST_ASSERT_EQUAL_UINT32(200, g.chars_processed);
}

/* ---- UTC ---- */

void test_utc_format(void)
{
    char line[] = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.0,W*6B";
    TEST_ASSERT_TRUE(nmea_parse_line(&g, line, 1));
    char utc[24];
    size_t n = nmea_format_utc(&g, utc, sizeof(utc));
    TEST_ASSERT_EQUAL_STRING("2094-03-23T12:35:19Z", utc);
    TEST_ASSERT_EQUAL_UINT(20, n);
}

void test_utc_empty_without_fix(void)
{
    char utc[24] = "dirty";
    nmea_reset(&g);
    TEST_ASSERT_FALSE(g.date_valid);
    TEST_ASSERT_EQUAL_UINT(0, nmea_format_utc(&g, utc, sizeof(utc)));
    TEST_ASSERT_EQUAL_STRING("", utc);
}

void test_utc_huge_year_is_masked(void)
{
    /* Регресія: значення, що не вміщаються у 4 цифри, маскуються,
     * щоб snprintf ніколи не обрізав рядок (-Werror=format-truncation). */
    g.year = 123456;
    g.month = 15;
    g.day = 40;
    g.hour = 99;
    g.minute = 88;
    g.second = 77;
    g.date_valid = true;
    g.time_valid = true;
    char utc[24];
    nmea_format_utc(&g, utc, sizeof(utc));
    TEST_ASSERT_EQUAL_STRING("3456-15-40T99:88:77Z", utc);
    TEST_ASSERT_TRUE(strlen(utc) < sizeof(utc));
}

/* ---- coordinate conversion ---- */

void test_coord_out_of_range_rejected(void)
{
    /* 91° і 181° — поза межами (lat ±90, lon ±180) */
    const char *body = "GPRMC,123519,A,9100.0000,N,18100.0000,E,0,0,010203,,,A";
    char buf[96];
    uint8_t cs = 0;
    for (const char *p = body; *p; ++p) {
        cs ^= (uint8_t)*p;
    }
    snprintf(buf, sizeof(buf), "$%s*%02X", body, cs);
    TEST_ASSERT_TRUE(nmea_checksum_ok(buf));
    TEST_ASSERT_TRUE(nmea_parse_line(&g, buf, 1));
    TEST_ASSERT_FALSE(g.loc_valid);
}

/* ---- main (окремий бінарник на файл) ---- */

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_checksum_valid, 0);
    RUN_TEST(test_checksum_invalid_detected, 1);
    RUN_TEST(test_checksum_missing_star, 2);
    RUN_TEST(test_checksum_non_hex, 3);
    RUN_TEST(test_rmc_valid_fix, 4);
    RUN_TEST(test_rmc_south_west_negative_coords, 5);
    RUN_TEST(test_rmc_status_v_no_fix, 6);
    RUN_TEST(test_rmc_bad_checksum_ignored, 7);
    RUN_TEST(test_rmc_time_and_date_parsed, 8);
    RUN_TEST(test_gga_quality_zero_means_no_fix, 9);
    RUN_TEST(test_gga_valid_fix, 10);
    RUN_TEST(test_feed_char_by_char, 11);
    RUN_TEST(test_garbage_between_dollar_is_ignored, 12);
    RUN_TEST(test_line_overflow_is_handled, 13);
    RUN_TEST(test_utc_format, 14);
    RUN_TEST(test_utc_empty_without_fix, 15);
    RUN_TEST(test_utc_huge_year_is_masked, 16);
    RUN_TEST(test_coord_out_of_range_rejected, 17);
    return UNITY_END();
}