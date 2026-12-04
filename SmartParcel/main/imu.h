#ifndef SMARTPARCEL_IMU_H
#define SMARTPARCEL_IMU_H

#include <stdbool.h>
#include <stdint.h>

/* Константи MPU6050 для діапазону ±8 g (див. ACCEL_CONFIG 0x10). */
#define IMU_LSB_PER_G 4096.0f
#define IMU_GRAVITY   9.80665f

/* Сире значення акселерометра -> м/с². */
float imu_raw_to_ms2(int16_t raw);

/* |a| у g (повний вектор прискорення, включаючи гравітацію). */
float imu_compute_g(float ax_ms2, float ay_ms2, float az_ms2);

/* Удар, якщо пік g >= порогу. */
bool imu_is_shock(float g_peak, float threshold_g);

#endif /* SMARTPARCEL_IMU_H */