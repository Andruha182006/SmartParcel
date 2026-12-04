/* Заглушка esp_timer.h для host-тестів.
 * config.h використовує esp_timer_get_time() лише для millis_now(),
 * а чисті модулі (nmea/bmp280/imu/telemetry) від годинника не залежать. */
#ifndef ESP_TIMER_HOST_STUB_H
#define ESP_TIMER_HOST_STUB_H

#include <stdint.h>

static inline int64_t esp_timer_get_time(void)
{
    return 0;
}

#endif /* ESP_TIMER_HOST_STUB_H */