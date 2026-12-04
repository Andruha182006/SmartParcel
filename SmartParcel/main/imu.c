#include "imu.h"

#include <math.h>

float imu_raw_to_ms2(int16_t raw)
{
    return (float)raw / IMU_LSB_PER_G * IMU_GRAVITY;
}

float imu_compute_g(float ax_ms2, float ay_ms2, float az_ms2)
{
    /* |a| / g — повний вектор прискорення разом із гравітацією. */
    return sqrtf(ax_ms2 * ax_ms2 + ay_ms2 * ay_ms2 + az_ms2 * az_ms2) / IMU_GRAVITY;
}

bool imu_is_shock(float g_peak, float threshold_g)
{
    return g_peak >= threshold_g;
}