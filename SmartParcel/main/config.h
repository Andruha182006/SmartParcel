#ifndef SMARTPARCEL_CONFIG_H
#define SMARTPARCEL_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_timer.h"
#include "imu.h"

/* ------------------------------------------------------------------ */
/* Версія прошивки                                                      */
/* ------------------------------------------------------------------ */
#define FW_VERSION "1.0.0"

/* ------------------------------------------------------------------ */
/* Піни                                                                */
/* ------------------------------------------------------------------ */
#define PIN_I2C1_SDA 21   // BMP280  (I2C шина 0)
#define PIN_I2C1_SCL 22
#define PIN_I2C2_SDA 18   // MPU6050 (окремий I2C-контролер)
#define PIN_I2C2_SCL 19
#define PIN_GPS_RX   16   // сюди йде TX модуля GPS
#define PIN_GPS_TX   17   // сюди йде RX модуля GPS
#define PIN_WAKEUP   33   // кнопка/геркон, HIGH, зовнішній pull-down 10k

/* ------------------------------------------------------------------ */
/* Бекенд                                                              */
/* ------------------------------------------------------------------ */
// Якщо пристрій поза локальною мережею — працюємо через ngrok URL
#ifndef SERVER_URL
#define SERVER_URL "https://property-goofiness-premium.ngrok-free.dev"
#endif

#ifndef NTP_SERVER
#define NTP_SERVER "pool.ntp.org"
#endif

#define NVS_NS "spt"

/* ------------------------------------------------------------------ */
/* Шини / датчики                                                       */
/* ------------------------------------------------------------------ */
#define I2C_CLOCK_HZ 100000U
#define GPS_BAUD     9600U

// MPU6050: LSB/g і g винесені в imu.h (чиста математика, тестується на хості)
#define ACC_LSB_PER_G     IMU_LSB_PER_G
#define GRAVITY           IMU_GRAVITY
#define SHOCK_G_THRESHOLD 2.5f      // g, вище = «удар»
#define SHOCK_POLL_MS     10U       // опитування піку ~100 Гц
#define RAD_TO_DEG        (57.29577951308232f)

/* ------------------------------------------------------------------ */
/* Таймери                                                             */
/* ------------------------------------------------------------------ */
#define STARTUP_LISTEN_MS   2000U   // слухаємо GPS перед стартовим звітом
#define SERVER_WINDOW_MS    60000U  // вікно активності після пробудження
#define SEND_INTERVAL_MS    60000U  // інтервал відправки даних (1 хв)
#define SLEEP_INTERVAL_S    300U    // Deep Sleep по таймеру (5 хв)

// увімкнути deep sleep після sync_network().
// false за замовчуванням — пристрій працює в звичайному режимі.
#ifndef ENABLE_DEEP_SLEEP
#define ENABLE_DEEP_SLEEP 0
#endif

#define RETRY_INIT_MS       5000U   // повторна ініціалізація відсутнього датчика
#define GPS_UART_TIMEOUT_MS 3000U   // немає NMEA символів -> ERR_GPS_UART_OFFLINE
#define GPS_FIX_TIMEOUT_MS  30000U  // немає фіксу -> «timeout» у повідомленні
#define GPS_FIX_MAX_AGE_MS  3000U   // фікс «свіжий», якщо старший не за 3 с

/* ------------------------------------------------------------------ */
/* Wi-Fi дані (основні, з NVS пріоритетніші)                            */
/* ------------------------------------------------------------------ */
#ifndef WIFI_SSID
#define WIFI_SSID "TP-Link_0278"
#endif
#ifndef WIFI_PASS
#define WIFI_PASS "24495554"
#endif
#ifndef WIFI_SSID2
#define WIFI_SSID2 "Andrushka_29"
#endif
#ifndef WIFI_PASS2
#define WIFI_PASS2 "00001111"
#endif

#ifndef TRACKER_ID
#define TRACKER_ID "PARCEL-001"
#endif
#ifndef TRACKER_PIN
#define TRACKER_PIN "1234"
#endif

/* ------------------------------------------------------------------ */
/* Сховище                                                            */
/* ------------------------------------------------------------------ */
#define LOG_FILE "/telemetry.jsonl"
#define LOG_TMP  "/telemetry.tmp"

#define LOG_MAX_BYTES      (400UL * 1024UL)  // обмеження розміру логу
#define FS_MIN_FREE_BYTES  (32UL * 1024UL)   // мінімум вільного місця
#define FIFO_DROP_PERCENT  25                // % найстаріших даних відкидаємо

// мітка SPIFFS-розділу (див. partitions.csv)
#define STORAGE_PARTITION "storage"
#define STORAGE_BASE_PATH "/spiffs"

/* ------------------------------------------------------------------ */
/* Коди помилок                                                         */
/* ------------------------------------------------------------------ */
typedef enum {
    ERR_NONE              = 0,
    ERR_BMP_NOT_FOUND     = 101,
    ERR_BMP_READ_FAIL     = 102,
    ERR_MPU_NOT_FOUND     = 201,
    ERR_MPU_READ_FAIL     = 202,
    ERR_GPS_NO_SIGNAL     = 301,
    ERR_GPS_UART_OFFLINE  = 302,
    ERR_SPIFFS_MOUNT_FAIL = 401,
    ERR_SPIFFS_FULL       = 402
} error_code_t;

static inline const char *error_message(uint16_t code)
{
    switch (code) {
    case ERR_NONE:              return "Operational";
    case ERR_BMP_NOT_FOUND:     return "BMP280 not responding on I2C1 (GPIO 21/22)";
    case ERR_BMP_READ_FAIL:     return "BMP280 read failure (temperature/pressure)";
    case ERR_MPU_NOT_FOUND:     return "MPU6050 not responding on I2C2 (GPIO 18/19)";
    case ERR_MPU_READ_FAIL:     return "MPU6050 read failure (accelerometer)";
    case ERR_GPS_NO_SIGNAL:     return "Searching satellites";
    case ERR_GPS_UART_OFFLINE:  return "GPS UART offline: no NMEA chars on GPIO 16/17";
    case ERR_SPIFFS_MOUNT_FAIL: return "SPIFFS mount failed";
    case ERR_SPIFFS_FULL:       return "SPIFFS full: FIFO cleanup applied";
    default:                    return "Unknown error";
    }
}

/* ------------------------------------------------------------------ */
/* Мелкі хелпери                                                        */
/* ------------------------------------------------------------------ */
// Аналог Arduino millis(): мс з моменту старту, 32 біти
static inline uint32_t millis_now(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

#endif /* SMARTPARCEL_CONFIG_H */