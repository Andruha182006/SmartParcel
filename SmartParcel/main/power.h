#ifndef SMARTPARCEL_POWER_H
#define SMARTPARCEL_POWER_H

#include <stdint.h>

#include "telemetry.h"

// Читає причину пробудження і інкрементує лічильник загрузок (в RTC-пам'яті)
void power_begin(device_info_t *info);

// Монотонний номер запису (виживає deep sleep)
uint32_t power_next_seq(void);

// Вхід у deep sleep. Не повертається.
void power_sleep(void) __attribute__((noreturn));

#endif /* SMARTPARCEL_POWER_H */