#include "power.h"

#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "config.h"

// RTC-пам'ять переживає deep sleep, але обнуляється при зникненні живлення
RTC_DATA_ATTR static uint32_t s_boot_count = 0;
RTC_DATA_ATTR static uint32_t s_seq = 0;

// Дивимось, чим саме нас розбудили, і рахуємо загрузки
void power_begin(device_info_t *info)
{
    ++s_boot_count;
    info->boot_count = s_boot_count;

    const char *reason = "other";
    switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_EXT0:
        reason = "manual_button";
        break;
    case ESP_SLEEP_WAKEUP_TIMER:
        reason = "timer";
        break;
    case ESP_SLEEP_WAKEUP_UNDEFINED:
        reason = "power_on";
        break;
    default:
        break;
    }

    snprintf(info->wakeup_reason, sizeof(info->wakeup_reason), "%s", reason);
}

// Номер запису (теж зберігається між снами)
uint32_t power_next_seq(void)
{
    return ++s_seq;
}

// Вхід у deep sleep. Сюди поверту немає.
void power_sleep(void)
{
    // EXT0 спрацьовує на HIGH. Якщо кнопка/геркон досі замкнутий —
    // плата прокинеться миттєво, тому чекаємо відпускання (до 3 с).
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << PIN_WAKEUP),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io);

    uint32_t t0 = millis_now();
    while (gpio_get_level(PIN_WAKEUP) == 1 && (millis_now() - t0) < 3000) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_INTERVAL_S * 1000000ULL);

    if (gpio_get_level(PIN_WAKEUP) == 0) {
        esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_WAKEUP, 1);
        printf("[POWER] Deep Sleep: timer %lus + EXT0 GPIO%d\n",
               (unsigned long)SLEEP_INTERVAL_S, PIN_WAKEUP);
    } else {
        // контакт ще не розімкнувся — лишаємо тільки таймер, інакше знову високий
        printf("[POWER] GPIO%d is HIGH -> EXT0 disabled, timer only\n", PIN_WAKEUP);
    }

    fflush(stdout);
    esp_deep_sleep_start();
    __builtin_unreachable();
}