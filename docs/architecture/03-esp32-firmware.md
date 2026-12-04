# 03 — Архітектура прошивки ESP32

> ESP-IDF 6.1.1, pure C (Arduino core не використовується).
> Містить layered-архітектуру, UML state machine та module (class) diagram.

---

## 1. Layered Architecture

```mermaid
flowchart TB
    subgraph app["Application / Business Logic — main/*.c"]
        main["main.c<br/>app_main(): setup + loop,<br/>record_now, sync_network"]
        cfg["config.h<br/>pins, timers, endpoints, thresholds"]
        health["telemetry.c<br/>system_health, JSON encode"]
        powr["power.c<br/>boot count, EXT0/deep sleep"]
    end

    subgraph svc["Domain Services"]
        sensors["sensors.c<br/>BMP280 / MPU6050 / GPS NMEA"]
        store["storage.c<br/>SPIFFS JSONL FIFO"]
        net["backend_client.c<br/>Wi-Fi, SNTP, HTTPS, claim"]
    end

    subgraph mw["OS / Middleware"]
        freertos["FreeRTOS task<br/>main event loop"]
        wifi["esp_wifi + esp_event<br/>event group"]
        tls["esp_http_client<br/>TLS 1.2 (skip-verify v1)"]
        sntp["esp_netif_sntp"]
    end

    subgraph hal["Hardware Abstraction Layer — Drivers"]
        gpio["driver_gpio / esp_driver_gpio"]
        i2c["I2C master (legacy driver/i2c.h)"]
        uart["UART (esp_driver_uart)"]
        fs["SPIFFS VFS"]
        nvs["NVS Flash"]
    end

    subgraph hw["Silicon / Peripherals"]
        e32["ESP32<br/>Xtensa LX6"]
        bmp["BMP280"]
        mpu["MPU6050"]
        gps["NEO-6M"]
        btn["Button GPIO33"]
    end

    main --> sensors
    main --> store
    main --> net
    main --> powr
    main --> cfg
    main --> health

    sensors --> i2c
    sensors --> uart
    net --> wifi
    net --> tls
    net --> sntp
    net --> nvs
    store --> fs
    powr --> gpio
    net --> freertos
    sensors --> freertos

    i2c --> bmp
    i2c --> mpu
    uart --> gps
    gpio --> btn
    fs --> e32
    nvs --> e32
    gpio --> e32
    wifi --> e32
    tls --> e32
```

### Відповідальність шарів

| Шар | Модуль | Відповідальність | Обмеження |
|---|---|---|---|
| App | `main.c` | Оркестрація, консольні команди, умовний deep-sleep | Не працює з регістрами напряму |
| App | `config.h` | Єдина точка конфігурації | — |
| Domain | `sensors.c` | I2C probe, калібровка BMP, NMEA-парсер, g-peaks | Не знає про мережу |
| Domain | `storage.c` | JSONL буфер, FIFO, count/size | Файли API, не raw flash |
| Domain | `backend_client.c` | Wi-Fi, NTP, claim, HTTPS POST | 1 запит за раз (shared buffer) |
| Middleware | FreeRTOS / esp-idf | Планування, події Wi-Fi, TLS | не змінюється |
| HAL | drivers | I2C/UART/GPIO/SPIFFS/NVS | Інкапсуляція железа |

---

## 2. UML State Machine (життєвий цикл)

```mermaid
stateDiagram-v2
    [*] --> Boot

    Boot : Deep Sleep / Power On / Reset
    Boot : esp_sleep_get_wakeup_cause()

    Boot --> Init : nvs_flash_init()
    Init --> NotProvisioned : missing tracker_id or pin
    Init --> StartupListen : provisioned

    NotProvisioned : print NOT PROVISIONED
    NotProvisioned : serial: PROVISION / SETWIFI
    NotProvisioned --> StartupListen : esp_restart()

    StartupListen : GPS feed STARTUP_LISTEN_MS
    StartupListen --> sensors_sample()
    StartupListen --> Operational

    state "Operational (loop)" as Operational {
        [*] --> Idle

        Idle --> ReadingSensors : handle_serial + sensors_update
        ReadingSensors --> Idle : peak_g updated

        Idle --> PreparingRecord : SEND_INTERVAL_MS elapsed or first_cycle
        PreparingRecord : record_now() + storage_append()

        PreparingRecord --> Syncing : sync_network()
        Syncing : Wi-Fi connect + claim + NTP
        Syncing --> Syncing : retry / save to SPIFFS
        Syncing --> Idle : disconnected, batch accepted
        Syncing --> Idle : disconnected, data kept

        Idle --> DeepSleep : ENABLE_DEEP_SLEEP == true
        DeepSleep --> Operational : timer / EXT0 wakeup
    }

    Operational --> ErrorHandling : sensor absent / I2C fail
    ErrorHandling --> Operational : retry_missing()

    Operational --> [*] : fatal / nvs error
```

Пояснення переходів:

| Перехід | Умова / тригер | Дія |
|---|---|---|
| `Boot → Init` | Power-on / reset | Ініціалізація NVS (або erase при помилці) |
| `Init → NotProvisioned` | Нема `tracker_id` або `pin` | Показуємо підказку в консолі |
| `→ Operational` | `SEND_INTERVAL_MS` або `first_cycle` | `sensors_sample()` → `record_now()` |
| `Operational → DeepSleep` | `ENABLE_DEEP_SLEEP && record sent` | Чекаємо розмикання GPIO33 → `esp_deep_sleep_start()` |
| `DeepSleep → Operational` | `SLEEP_INTERVAL_S` або EXT0 | Повернення в `Boot` |

---

## 3. UML Module / Class Diagram

> Прошивка написана на C (не C++), тому «класи» нижче — це **модулі/зони відповідальності**
> окремих translation units з їх публічними структурами. UML-подання
> використовується для логічної моделі, не для буквальної C++-ієрархії.

```mermaid
classDiagram
    class DeviceConfig {
        <<static config>>
        +SERVER_URL
        +NTP_SERVER
        +WIFI_SSID / WIFI_PASS
        +TRACKER_ID / TRACKER_PIN
        +PIN_* / I2C_CLOCK_HZ / GPS_BAUD
        +SEND_INTERVAL_MS / SLEEP_INTERVAL_S / ENABLE_DEEP_SLEEP
    }

    class module_health_t {
        +bool ok
        +uint16 code
        +char msg[96]
    }

    class system_health_t {
        +module_health_t bmp
        +module_health_t mpu
        +module_health_t gps
        +module_health_t spiffs
        +bool gps_fix
        +uint32 gps_chars
        +uint8 mpu_who_am_i
    }

    class telemetry_t {
        +uint32 seq
        +uint32 boot
        +char wakeup[20]
        +bool bmp_valid
        +float temp_c
        +float pressure_hpa
        +bool mpu_valid
        +float roll
        +float pitch
        +float g_force
        +float g_peak
        +bool shock
        +bool gps_fix
        +double lat
        +double lon
        +float speed_kmh
        +char utc[24]
    }

    class device_info_t {
        +uint32 boot_count
        +char wakeup_reason[20]
    }

    class bmp280_calib_t {
        +uint16 dig_T1
        +int16 dig_T2
        +int16 dig_T3
        +uint16 dig_P1..P9
        +int32 t_fine
    }

    class gps_parser_t {
        +uint32 chars_processed
        +bool loc_valid
        +double lat
        +double lon
        +float speed_kmph
        +int year/month/day/hour/minute/second
        +char line[128]
    }

    class SensorController {
        -sensors_t ctx
        -bmp280_calib_t calib
        -gps_parser_t gps
        +init(health)
        +update(health)
        +sample(telemetry_t)
        +resetPeak()
        -i2c_bus_init(port, sda, scl)
        -i2c_read_regs(port, addr, reg, buf, len)
        -i2c_write_reg(port, addr, reg, val)
        -i2c_probe(port, addr)
        -bmp_init() / bmp_read()
        -mpu_init() / mpu_read_motion()
        -gps_process_line() / gps_encode()
    }

    class StorageManager {
        -storage_t ctx
        -char s_line[768]
        +init(health)
        +append(json_line)
        +readAllAsJsonArray(buf, max)
        +countRecords()
        +clear()
        +logSize()
        +freeBytes()
        -trimOldest()
    }

    class BackendClient {
        -backend_client_t ctx
        -static http_body[9216]
        +init()
        +isProvisioned()
        +hasToken()
        +connectWifi(timeout)
        +disconnectWifi()
        +syncNtp(timeout)
        +claimToken()
        +sendRecord(json, diag)
        +sendBatch(array, diag)
        -wifi_connect_ssid(ssid, pass, timeout)
        -scan_and_retry(...)
        -http_post(path, body, response)
        -load_from_nvs() / save_to_nvs()
    }

    class PowerManager {
        -RTC_DATA_ATTR boot_count
        -RTC_DATA_ATTR seq
        +begin(device_info)
        +nextSeq()
        +sleep() noreturn
    }

    class TelemetryEncoder {
        +toJson(telemetry_t, out, cap)
        +jbool(bool)
        +overallStatus(health)
    }

    DeviceConfig <.. SensorController
    DeviceConfig <.. BackendClient
    DeviceConfig <.. PowerManager

    SensorController *-- bmp280_calib_t
    SensorController *-- gps_parser_t
    SensorController --> system_health_t
    SensorController ..> telemetry_t
    StorageManager --> system_health_t
    BackendClient --> system_health_t
    PowerManager ..> device_info_t
    TelemetryEncoder ..> telemetry_t
    TelemetryEncoder ..> system_health_t
```

---

## 4. Ключові firmware-рішення

| ID | Рішення | Причина |
|---|---|---|
| FW-01 | Два I2C-контролери (BMP на bus0, MPU на bus1) | Уникаємо конфлікту адрес/швидкості |
| FW-02 | WHO_AM_I MPU6050 — діагностика, не hard-fail | Клони поводять себе інакше |
| FW-03 | Ручний NMEA-парсер (RMC/GGA + checksum) | Більше не потрібен TinyGPS++ |
| FW-04 | Shared `s_http_body[9216]` — 1 HTTP запит за раз | Пам'ять ESP32, single-thread виклики |
| FW-05 | `wifi.sta.threshold.authmode = OPEN` | Підключаємось і до відкритих, і до закритих точок |
| FW-06 | SPIFFS JSONL + batch до 20 | Гарний offline-буфер, простий формат |
| FW-07 | `RTC_DATA_ATTR` для boot_count/seq | Виживає deep-sleep, обнуляється при power-loss |
| FW-08 | ESP-IDF 6.x з legacy `driver/i2c.h` | Не потребує міграції, компілюється без помилок |