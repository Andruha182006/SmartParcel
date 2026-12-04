/* Host-юніт-тести MPU6050-математики (main/imu.c). */
#include "unity.h"
#include "imu.h"

void setUp(void) {}
void tearDown(void) {}

void test_raw_to_ms2(void)
{
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 0.0f, imu_raw_to_ms2(0));
    TEST_ASSERT_FLOAT_WITHIN(0.0001, IMU_GRAVITY, imu_raw_to_ms2(4096));
    TEST_ASSERT_FLOAT_WITHIN(0.0001, -IMU_GRAVITY, imu_raw_to_ms2(-4096));
    TEST_ASSERT_FLOAT_WITHIN(0.0001, IMU_GRAVITY / 2.0f, imu_raw_to_ms2(2048));
}

void test_compute_g_at_rest(void)
{
    /* датчик лежить пласко: (0,0,1g) -> 1.0 g */
    float g = imu_compute_g(0.0f, 0.0f, IMU_GRAVITY);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 1.0f, g);
}

void test_compute_g_arbitrary(void)
{
    /* (1g, 0, 0) -> 1.0 g */
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 1.0f, imu_compute_g(IMU_GRAVITY, 0.0f, 0.0f));
    /* (3,4,0)*g -> 5 g */
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 5.0f, imu_compute_g(3 * IMU_GRAVITY, 4 * IMU_GRAVITY, 0.0f));
}

void test_shock_threshold(void)
{
    TEST_ASSERT_FALSE(imu_is_shock(2.4f, 2.5f));
    TEST_ASSERT_TRUE(imu_is_shock(2.5f, 2.5f));   /* поріг включно */
    TEST_ASSERT_TRUE(imu_is_shock(3.1f, 2.5f));
    TEST_ASSERT_FALSE(imu_is_shock(0.0f, 2.5f));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_raw_to_ms2, 0);
    RUN_TEST(test_compute_g_at_rest, 1);
    RUN_TEST(test_compute_g_arbitrary, 2);
    RUN_TEST(test_shock_threshold, 3);
    return UNITY_END();
}