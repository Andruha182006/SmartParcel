/* Host-юніт-тести драйвера BMP280 (main/bmp280.c): калібровка + компенсація.
 * Еталонні значення згенеровані з реальної калібровки типового модуля.
 */
#include <string.h>

#include "unity.h"
#include "bmp280.h"

/* Типова калібровка BMP280 (little-endian, як віддає датчик з 0x88). */
static const uint8_t cal_bytes[26] = {
    0x70, 0x6B, 0x43, 0x67, 0x18, 0xFC, 0x7D, 0x8E, 0x43, 0xD6, 0xD0, 0x0B, 0x27,
    0x0B, 0x8C, 0x00, 0xF9, 0xFF, 0x8C, 0x3C, 0xF8, 0xC6, 0x70, 0x17, 0x00, 0x00,
};

static bmp280_calib_t calib;

void setUp(void)
{
    memset(&calib, 0, sizeof(calib));
    bmp280_parse_calib(&calib, cal_bytes);
}

void tearDown(void) {}

void test_parse_calib_fields(void)
{
    TEST_ASSERT_EQUAL_UINT16(27504, calib.dig_T1);
    TEST_ASSERT_EQUAL_INT16(26435, calib.dig_T2);
    TEST_ASSERT_EQUAL_INT16(-1000, calib.dig_T3);
    TEST_ASSERT_EQUAL_UINT16(36477, calib.dig_P1);
    TEST_ASSERT_EQUAL_INT16(-10685, calib.dig_P2);
    TEST_ASSERT_EQUAL_INT16(3024, calib.dig_P3);
    TEST_ASSERT_EQUAL_INT16(2855, calib.dig_P4);
    TEST_ASSERT_EQUAL_INT16(140, calib.dig_P5);
    TEST_ASSERT_EQUAL_INT16(-7, calib.dig_P6);
    TEST_ASSERT_EQUAL_INT16(15500, calib.dig_P7);
    TEST_ASSERT_EQUAL_INT16(-14600, calib.dig_P8);
    TEST_ASSERT_EQUAL_INT16(6000, calib.dig_P9);
    TEST_ASSERT_EQUAL_INT32(0, calib.t_fine);
}

void test_compensate_reference_values(void)
{
    double t = 0, p = 0;
    TEST_ASSERT_TRUE(bmp280_compensate(&calib, 519888, 415148, &t, &p));
    TEST_ASSERT_FLOAT_WITHIN(0.01, 25.08, t);
    TEST_ASSERT_FLOAT_WITHIN(1.0, 100653.26, p);
}

void test_temperature_monotonic(void)
{
    double t1 = 0, t2 = 0, p = 0;
    TEST_ASSERT_TRUE(bmp280_compensate(&calib, 500000, 415148, &t1, &p));
    TEST_ASSERT_TRUE(bmp280_compensate(&calib, 530000, 415148, &t2, &p));
    TEST_ASSERT_TRUE(t2 > t1);
    TEST_ASSERT_FLOAT_WITHIN(0.01, 18.85, t1);
    TEST_ASSERT_FLOAT_WITHIN(0.01, 28.25, t2);
}

void test_pressure_monotonic_inverse(void)
{
    double t = 0, p_low = 0, p_high = 0;
    /* менший adc_P -> більший тиск */
    TEST_ASSERT_TRUE(bmp280_compensate(&calib, 519888, 400000, &t, &p_low));
    TEST_ASSERT_TRUE(bmp280_compensate(&calib, 519888, 415148, &t, &p_high));
    TEST_ASSERT_TRUE(p_low > p_high);
    TEST_ASSERT_FLOAT_WITHIN(1.0, 103269.27, p_low);
    TEST_ASSERT_FLOAT_WITHIN(1.0, 100653.26, p_high);
}

void test_invalid_adc_t_rejected(void)
{
    double t = 0, p = 0;
    TEST_ASSERT_FALSE(bmp280_compensate(&calib, 0x80000, 415148, &t, &p));
}

void test_zero_pressure_calib_rejected(void)
{
    bmp280_calib_t bad = calib;
    bad.dig_P1 = 0;
    double t = 0, p = 0;
    TEST_ASSERT_FALSE(bmp280_compensate(&bad, 519888, 415148, &t, &p));
}

void test_null_pointer_safe(void)
{
    double t = 0, p = 0;
    TEST_ASSERT_FALSE(bmp280_compensate(NULL, 519888, 415148, &t, &p));
}

void test_outputs_written_on_success(void)
{
    double t = -99, p = -99;
    TEST_ASSERT_TRUE(bmp280_compensate(&calib, 519888, 415148, &t, &p));
    TEST_ASSERT_TRUE(t > -80.0 && t < 150.0);   /* реалістичний діапазон */
    TEST_ASSERT_TRUE(p > 30000.0 && p < 110000.0);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_calib_fields, 0);
    RUN_TEST(test_compensate_reference_values, 1);
    RUN_TEST(test_temperature_monotonic, 2);
    RUN_TEST(test_pressure_monotonic_inverse, 3);
    RUN_TEST(test_invalid_adc_t_rejected, 4);
    RUN_TEST(test_zero_pressure_calib_rejected, 5);
    RUN_TEST(test_null_pointer_safe, 6);
    RUN_TEST(test_outputs_written_on_success, 7);
    return UNITY_END();
}