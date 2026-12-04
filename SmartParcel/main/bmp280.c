#include "bmp280.h"

/* Магічні значення ADC, які датчик віддає, коли вимірювання ще не готове. */
#define BMP280_ADC_TEMP_INVALID 0x80000

void bmp280_parse_calib(bmp280_calib_t *c, const uint8_t cal[26])
{
    c->dig_T1 = (uint16_t)(cal[0] | (cal[1] << 8));
    c->dig_T2 = (int16_t)(cal[2] | (cal[3] << 8));
    c->dig_T3 = (int16_t)(cal[4] | (cal[5] << 8));
    c->dig_P1 = (uint16_t)(cal[6] | (cal[7] << 8));
    c->dig_P2 = (int16_t)(cal[8] | (cal[9] << 8));
    c->dig_P3 = (int16_t)(cal[10] | (cal[11] << 8));
    c->dig_P4 = (int16_t)(cal[12] | (cal[13] << 8));
    c->dig_P5 = (int16_t)(cal[14] | (cal[15] << 8));
    c->dig_P6 = (int16_t)(cal[16] | (cal[17] << 8));
    c->dig_P7 = (int16_t)(cal[18] | (cal[19] << 8));
    c->dig_P8 = (int16_t)(cal[20] | (cal[21] << 8));
    c->dig_P9 = (int16_t)(cal[22] | (cal[23] << 8));
    c->t_fine = 0;
}

bool bmp280_compensate(const bmp280_calib_t *c,
                       int32_t adc_t, int32_t adc_p,
                       double *temp_c, double *press_pa)
{
    if (!c || adc_t == BMP280_ADC_TEMP_INVALID) {
        return false;
    }

    /* --- температура (integer-подібна математика Bosch, у double) --- */
    double var1 = ((double)adc_t / 16384.0 - (double)c->dig_T1 / 1024.0) *
                  (double)c->dig_T2;
    double var2 = ((double)adc_t / 131072.0 - (double)c->dig_T1 / 8192.0);
    var2 = var2 * var2 * (double)c->dig_T3;

    int32_t t_fine = (int32_t)(var1 + var2);
    double temperature = (var1 + var2) / 5120.0;

    /* --- тиск --- */
    var1 = ((double)t_fine / 2.0) - 64000.0;
    var2 = var1 * var1 * (double)c->dig_P6 / 32768.0;
    var2 = var2 + var1 * (double)c->dig_P5 * 2.0;
    var2 = (var2 / 4.0) + ((double)c->dig_P4 * 65536.0);
    var1 = ((double)c->dig_P3 * var1 * var1 / 524288.0 +
            (double)c->dig_P2 * var1) / 524288.0;
    var1 = (1.0 + var1 / 32768.0) * (double)c->dig_P1;
    if (var1 == 0.0) {
        return false; /* dig_P1 == 0: калібровка бита */
    }

    double pressure = 1048576.0 - (double)adc_p;
    pressure = (pressure - (var2 / 4096.0)) * 6250.0 / var1;
    var1 = (double)c->dig_P9 * pressure * pressure / 2147483648.0;
    var2 = pressure * (double)c->dig_P8 / 32768.0;
    pressure = pressure + (var1 + var2 + (double)c->dig_P7) / 16.0;

    *temp_c = temperature;
    *press_pa = pressure;
    return true;
}