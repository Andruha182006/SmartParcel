/* Host-юніт-тести серіалізації телеметрії (main/telemetry.c).
 * Компілюється зі заглушкою esp_timer.h (test/stubs) — telemetry.c сам по собі
 * від железа не залежить.
 */
#include <string.h>

#include "unity.h"
#include "telemetry.h"

static telemetry_t t;
static char out[640];

void setUp(void)
{
    memset(&t, 0, sizeof(t));
    memset(out, 0, sizeof(out));
}

void tearDown(void) {}

static void fill_valid(void)
{
    t.boot = 1;
    t.seq = 1;
    t.bmp_valid = true;
    t.temp_c = 25.0f;
    t.pressure_hpa = 1006.53f;
    t.mpu_valid = true;
    t.roll = 4.5f;
    t.pitch = -0.0f;
    t.g_force = 1.0f;
    t.g_peak = 1.0f;
    t.shock = false;
    t.gps_fix = true;
    t.lat = 49.8;
    t.lon = 24.0;
    t.speed_kmh = 10.0f;
    strcpy(t.utc, "2026-01-01T00:00:00Z");
}

void test_full_valid_record(void)
{
    fill_valid();
    telemetry_to_json(&t, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING(
        "{\"boot_count\":1,\"time\":\"2026-01-01T00:00:00Z\",\"temp\":25.00,"
        "\"pressure\":1006.53,\"shock\":false,\"accel\":9.81,\"pitch\":-0.0,"
        "\"roll\":4.5,\"lat\":49.800000,\"lng\":24.000000,\"speed\":10.0}",
        out);
}

void test_bmp_invalid_sends_null(void)
{
    fill_valid();
    t.bmp_valid = false;
    telemetry_to_json(&t, out, sizeof(out));
    TEST_ASSERT_TRUE(strstr(out, "\"temp\":null,\"pressure\":null") != NULL);
    TEST_ASSERT_FALSE(strstr(out, "\"temp\":25.00") != NULL);
}

void test_mpu_invalid_zeroes_motion(void)
{
    fill_valid();
    t.mpu_valid = false;
    telemetry_to_json(&t, out, sizeof(out));
    TEST_ASSERT_TRUE(strstr(out, "\"shock\":false,\"accel\":0.00,\"pitch\":0.0,\"roll\":0.0") != NULL);
}

void test_gps_invalid_sends_null_coords(void)
{
    fill_valid();
    t.gps_fix = false;
    telemetry_to_json(&t, out, sizeof(out));
    TEST_ASSERT_TRUE(strstr(out, "\"lat\":null,\"lng\":null,\"speed\":0") != NULL);
}

void test_no_utc_omits_time(void)
{
    fill_valid();
    t.utc[0] = '\0';
    telemetry_to_json(&t, out, sizeof(out));
    TEST_ASSERT_FALSE(strstr(out, "\"time\"") != NULL);
}

void test_shock_true_serialised(void)
{
    fill_valid();
    t.shock = true;
    t.g_peak = 3.2f;
    telemetry_to_json(&t, out, sizeof(out));
    TEST_ASSERT_TRUE(strstr(out, "\"shock\":true") != NULL);
    TEST_ASSERT_TRUE(strstr(out, "\"accel\":31.38") != NULL); /* 3.2 g -> м/с² */
}

void test_always_valid_json_shape(void)
{
    fill_valid();
    telemetry_to_json(&t, out, sizeof(out));
    TEST_ASSERT_EQUAL_INT('{', out[0]);
    TEST_ASSERT_EQUAL_INT('}', out[strlen(out) - 1]);
    TEST_ASSERT_TRUE(strstr(out, "\"boot_count\":") != NULL);
    /* рівно 10 полів у запису */
    int commas = 0;
    for (const char *p = out; *p; ++p) {
        if (*p == ',') {
            ++commas;
        }
    }
    TEST_ASSERT_EQUAL_INT(10, commas);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_full_valid_record, 0);
    RUN_TEST(test_bmp_invalid_sends_null, 1);
    RUN_TEST(test_mpu_invalid_zeroes_motion, 2);
    RUN_TEST(test_gps_invalid_sends_null_coords, 3);
    RUN_TEST(test_no_utc_omits_time, 4);
    RUN_TEST(test_shock_true_serialised, 5);
    RUN_TEST(test_always_valid_json_shape, 6);
    return UNITY_END();
}