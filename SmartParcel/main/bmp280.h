#ifndef SMARTPARCEL_BMP280_H
#define SMARTPARCEL_BMP280_H

#include <stdbool.h>
#include <stdint.h>

/* Калібрувальні коефіцієнти BMP280 з NVM датчика (0x88..0xA1). */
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

/* Розпаковка 26 байт калібрувальних даних у структуру (little-endian). */
void bmp280_parse_calib(bmp280_calib_t *c, const uint8_t cal[26]);

/* Компенсація сирих ADC-значень -> температура (°C) і тиск (Па).
 * Повертає false, якщо дані явно некоректні (відсутній семпл / ділення на 0). */
bool bmp280_compensate(const bmp280_calib_t *c,
                       int32_t adc_t, int32_t adc_p,
                       double *temp_c, double *press_pa);

#endif /* SMARTPARCEL_BMP280_H */