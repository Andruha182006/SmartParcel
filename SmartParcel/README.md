# SmartParcel — ESP-IDF (pure C) firmware

Прошивка трекера посилок для ESP32 на **чистому C** під **ESP-IDF**
(Перевірено на 6.1.1, Espressif IDE). Це порт прототипу, який спочатку був
написаний на Arduino/C++; сусідні компоненти системи: `../backend`,
`../frontend`, `../docs`.

## Що замінено

| Було (Arduino / C++) | Стало (ESP-IDF / C) |
|---|---|
| `Arduino.h`, `Serial`, `delay`, `millis` | `printf`, `vTaskDelay`, `esp_timer` |
| класи `SensorsManager`, `StorageManager`, `PowerManager`, `BackendClient` | C-структури + функції у `sensors.c`, `storage.c`, `power.c`, `backend_client.c` |
| `Adafruit_BMP280` | власний мінімальний драйвер BMP280 (`driver/i2c`) |
| `TinyGPS++` | власний NMEA-парсер (RMC/GGA) (`driver/uart`) |
| `Wire` / `TwoWire` | `driver/i2c` (дві незалежні шини) |
| `SPIFFS.h`, `File`, `String` | `esp_spiffs.h` + POSIX `fopen/fread/fwrite/rename/remove` |
| `WiFi.h` | `esp_wifi` + `esp_event` + `esp_netif` |
| `HTTPClient` + `WiFiClientSecure` | `esp_http_client` (TLS без перевірки сертифіката) |
| `Preferences` | `nvs_flash` / `nvs` |
| `configTime` | `esp_netif_sntp` |
| `esp_deep_sleep_start` | без змін (`esp_sleep`) |
| `struct` з методами | `typedef struct` + окремі функції |

## Структура

```
SmartParcel/
├── CMakeLists.txt
├── partitions.csv          # NVS + factory 2 MB + SPIFFS "storage" 1 MB
├── sdkconfig.defaults
└── main/
    ├── CMakeLists.txt
    ├── config.h            # піни, таймери, помилки, Wi-Fi/трекер
    ├── telemetry.h/.c      # health/telemetry + JSON-серіалізація
    ├── sensors.h/.c        # BMP280, MPU6050, GPS/NMEA
    ├── storage.h/.c        # SPIFFS JSONL-журнал + FIFO
    ├── power.h/.c          # boot count, seq, deep sleep
    ├── backend_client.h/.c # NVS, Wi-Fi, NTP, HTTP, claim/batch
    └── main.c              # app_main: setup + loop
```

## Вимоги

- ESP-IDF **5.x або 6.0/6.1** (збірка перевірена на **6.1.1**). У 6.x
  legacy-драйвер I2C `driver/i2c.h` ще присутній, але позначений EOL; у 7.x
  його приберуть.
- У 6.x заголовки `driver/gpio.h` і `driver/uart.h` винесені в окремі
  компоненти `esp_driver_gpio` / `esp_driver_uart` — вони вже додані в
  `main/CMakeLists.txt`.
- Espressif IDE або `idf.py`.
- Плата ESP32 з 4 MB flash (за потреби змініть `partitions.csv`).

## Збірка

```bash
cd SmartParcel
idf.py set-target esp32
idf.py build
idf.py -p COMx flash monitor
```

В Espressif IDE: **File → Import → Existing IDF Project** і виберіть
`SmartParcel` (корені прошивки, не `main`).

> Важливо: `sdkconfig.defaults` застосовується лише до чистого білда.
> Якщо вже є `sdkconfig`, видаліть його (або виставте параметри вручну) і
> перезберіть проєкт.

## Налаштування

Піни, таймери, Wi-Fi та трекер задаються у `main/config.h` (аналог старого
`Config.h`). Пріоритет має NVS: якщо там уже є `tracker_id`/`pin`/Wi-Fi,
використовуються вони.

### Серійні команди (115200 8N1)

```
PROVISION <TRACKER_ID> <PIN>   # зберегти tracker_id і PIN, перезавантажити
SETWIFI <SSID> <PASSWORD>      # зберегти Wi-Fi, перезавантажити
STATUS                         # стан provisioning / токена / Wi-Fi
CLEAR                          # очистити NVS + журнал, перезавантажити
CLEARLOG                       # очистити журнал SPIFFS
```

## Розділи flash

`partitions.csv` (4 MB):

| Name | Type | SubType | Offset | Size |
|---|---|---|---|---|
| nvs | data | nvs | 0x9000 | 0x6000 |
| phy_init | data | phy | 0xf000 | 0x1000 |
| factory | app | factory | 0x10000 | 0x200000 |
| storage | data | spiffs | 0x210000 | 0x100000 |

Журнал `telemetry.jsonl` лежить у розділі `storage`
(`/spiffs/telemetry.jsonl`).

## TLS / HTTPS

Оригінальний код викликав `client.setInsecure()`. Тут те саме вмикається
прапорцями в `sdkconfig.defaults`:

```
CONFIG_ESP_TLS_INSECURE=y
CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY=y
```

Якщо потрібна нормальна перевірка сертифіката — приберіть ці прапорці та
додайте `esp_crt_bundle_attach` у `http_post()` (`backend_client.c`).

## Поведінка

Збережено логіку оригіналу:

- стартовий звіт про здоров'я модулів;
- періодичний запис телеметрії кожні `SEND_INTERVAL_MS` (60 с);
- офлайн-режим: дані пишуться в SPIFFS, синхронізація — коли є мережа;
- claim токена через `/device/claim`, відправка на `/device/records`;
- діагностика `{"bmp":..,"mpu":..,"gps":..,"spiffs":..}`;
- deep sleep вимкнено (`ENABLE_DEEP_SLEEP 0`), як і було;
- формат JSON-записів не змінився (сумісний з бекендом).

## Примітки

- Використовується legacy-драйвер I2C ESP-IDF (`driver/i2c.h`). У 6.1.1
  він ще працює (з попередженням EOL), але в ESP-IDF 7.x його приберуть,
  тому на майбутнє варто перейти на `driver/i2c_master.h`.
- Під час `sync_network()` головний цикл блокується (Wi-Fi/HTTP), тому GPS
  може втратити частину NMEA-даних — так само, як в оригіналі; RX-буфер UART
  збільшено до 1024 байт.
- Успадкована від оригіналу особливість: після успішної відправки пачки
  (до 20 записів) журнал очищується повністю. Якщо потрібна гарантія
  збереження при довгому офлайні, це місце варто доопрацювати (видаляти
  лише відправлені рядки).
