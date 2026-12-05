# SmartParcel — ESP-IDF (Pure C) Firmware

Parcel tracker firmware for ESP32 written in **pure C** using **ESP-IDF** (tested on v6.1.1, Espressif IDE).sibling system components: `../backend`, `../frontend`, `../docs`.

## Structure

```text
SmartParcel/
├── CMakeLists.txt
├── partitions.csv          # NVS + factory 2 MB + SPIFFS "storage" 1 MB
├── sdkconfig.defaults
└── main/
    ├── CMakeLists.txt
    ├── config.h            # pins, timers, error codes, Wi-Fi/tracker defaults
    ├── telemetry.h/.c      # health/telemetry + JSON serialization
    ├── sensors.h/.c        # BMP280, MPU6050, GPS/NMEA
    ├── storage.h/.c        # SPIFFS JSONL log + FIFO
    ├── power.h/.c          # boot count, seq, deep sleep
    ├── backend_client.h/.c # NVS, Wi-Fi, NTP, HTTP, claim/batch
    └── main.c              # app_main: setup + loop
```

## Requirements

- ESP-IDF **5.x or 6.0/6.1** (build verified on **6.1.1**). In 6.x, the legacy I2C driver `driver/i2c.h` is still available with an EOL warning; it will be removed in 7.x.
- In 6.x, `driver/gpio.h` and `driver/uart.h` headers are separated into `esp_driver_gpio` / `esp_driver_uart` components — these are already included in `main/CMakeLists.txt`.
- Espressif IDE or `idf.py`.
- ESP32 board with 4 MB flash (adjust `partitions.csv` if needed).

## Building & Flashing

```bash
cd SmartParcel
idf.py set-target esp32
idf.py build
idf.py -p COMx flash monitor
```

In Espressif IDE: **File → Import → Existing IDF Project** and select `SmartParcel` (the firmware root folder, not `main`).

> Important: `sdkconfig.defaults` is only applied during a clean build. If an `sdkconfig` file already exists, delete it (or configure the options manually) and rebuild the project.

## Configuration

Pins, timers, Wi-Fi, and tracker defaults are defined in `main/config.h` (equivalent to the legacy `Config.h`). NVS takes priority: if `tracker_id`/`pin`/Wi-Fi credentials are already saved there, they will be used instead.

### Serial Commands (115200 8N1)

```text
PROVISION <TRACKER_ID> <PIN>   # save tracker_id and PIN, then reboot
SETWIFI <SSID> <PASSWORD>      # save Wi-Fi credentials, then reboot
STATUS                         # show provisioning / token / Wi-Fi status
CLEAR                          # wipe NVS + log file, then reboot
CLEARLOG                       # clear SPIFFS log file
```

## Flash Partitions

`partitions.csv` (4 MB):

| Name | Type | SubType | Offset | Size |
|---|---|---|---|---|
| nvs | data | nvs | 0x9000 | 0x6000 |
| phy_init | data | phy | 0xf000 | 0x1000 |
| factory | app | factory | 0x10000 | 0x200000 |
| storage | data | spiffs | 0x210000 | 0x100000 |

The `telemetry.jsonl` log is stored in the `storage` partition (`/spiffs/telemetry.jsonl`).

## TLS / HTTPS

The original code called `client.setInsecure()`. The same behavior is enabled via flags in `sdkconfig.defaults`:

```ini
CONFIG_ESP_TLS_INSECURE=y
CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY=y
```

For proper certificate verification in production, remove these flags and attach `esp_crt_bundle_attach` inside `http_post()` (`backend_client.c`).

## Behavior

Retains the original firmware logic:

- startup module health report;
- periodic telemetry recording every `SEND_INTERVAL_MS` (60 s);
- offline mode: records are buffered in SPIFFS and synced when network connectivity is available;
- token claiming via `/device/claim` and batch uploading to `/device/records`;
- diagnostics payload `{"bmp":..,"mpu":..,"gps":..,"spiffs":..}`;
- deep sleep disabled by default (`ENABLE_DEEP_SLEEP 0`), matching the original prototype;
- JSON payload format remains unchanged (fully compatible with the backend).

## Notes

- Uses the legacy ESP-IDF I2C driver (`driver/i2c.h`). It still compiles on 6.1.1 (with an EOL warning) but will be removed in ESP-IDF 7.x, so migrating to `driver/i2c_master.h` is recommended for future updates.
- During `sync_network()`, the main loop blocks (Wi-Fi/HTTP), so GPS may drop incoming NMEA sentences — matching the original behavior; UART RX buffer size has been increased to 1024 bytes.
- Inherited behavior from the prototype: after a successful batch upload (up to 20 records), the entire log file is cleared. For guaranteed data retention during prolonged offline periods, consider updating this logic to remove only acknowledged lines.
