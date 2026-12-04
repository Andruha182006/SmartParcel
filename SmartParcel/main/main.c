#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/uart.h"
#include "esp_err.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "backend_client.h"
#include "config.h"
#include "power.h"
#include "sensors.h"
#include "storage.h"
#include "telemetry.h"

// app_main: setup + loop. Портування з Arduino SmartParcel.ino на ESP-IDF (pure C).

/* ------------------------------------------------------------------ */
// Глобальний стан
static system_health_t  g_health;
static device_info_t    g_info;
static telemetry_t      g_last;

static sensors_t        g_sensors;
static storage_t        g_storage;
static backend_client_t g_backend;

static bool g_recorded = false;

/* ------------------------------------------------------------------ */
// Рядкове читання команд з консолі
static char   s_serial_line[160];
static size_t s_serial_len = 0;

static void console_init(void)
{
    // UART0 — це консоль ESP-IDF. Ставимо драйвер, щоб читати команди з
    // Serial Monitor; stdout працює через той самий UART.
    esp_err_t err = uart_driver_install(UART_NUM_0, 1024, 0, 0, NULL, 0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        printf("[SYS] console UART driver: %s\n", esp_err_to_name(err));
    }
}

static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s)) {
        ++s;
    }
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        *--end = '\0';
    }
    return s;
}

// Читаємо один цілий рядок (без CR/LF) з UART0.
// Повертає false, якщо рядка ще нема.
static bool read_serial_line(char *out, size_t out_size)
{
    uint8_t c;
    while (uart_read_bytes(UART_NUM_0, &c, 1, 0) == 1) {
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            s_serial_line[s_serial_len] = '\0';
            snprintf(out, out_size, "%s", s_serial_line);
            s_serial_len = 0;
            return true;
        }
        if (s_serial_len < sizeof(s_serial_line) - 1) {
            s_serial_line[s_serial_len++] = (char)c;
        }
    }
    return false;
}

// Формат: PROVISION <tracker_id> <pin>, SETWIFI <ssid> <password>,
// STATUS, CLEAR, CLEARLOG
static void handle_serial_provisioning(void)
{
    char raw[160];
    if (!read_serial_line(raw, sizeof(raw))) {
        return;
    }

    char *line = trim(raw);
    if (line[0] == '\0') {
        return;
    }

    if (strncmp(line, "PROVISION ", 10) == 0) {
        char *rest = line + 10;
        char *sp = strchr(rest, ' ');
        if (sp) {
            *sp = '\0';
            char *tracker_id = trim(rest);
            char *pin = trim(sp + 1);

            if (strlen(tracker_id) >= 3 && strlen(pin) == 4) {
                const char *ssid = strlen(WIFI_SSID) > 0 ? WIFI_SSID : "";
                const char *pass = strlen(WIFI_PASS) > 0 ? WIFI_PASS : "";

                backend_save_config(&g_backend, ssid, pass, tracker_id, pin);
                printf("[PROV] Saved: tracker=%s pin=%s\n", tracker_id, pin);
                printf("[PROV] Restarting...\n");
                vTaskDelay(pdMS_TO_TICKS(1000));
                esp_restart();
            } else {
                printf("[PROV] Invalid format. Use: PROVISION <TRACKER_ID> <PIN>\n");
            }
        } else {
            printf("[PROV] Invalid format. Use: PROVISION <TRACKER_ID> <PIN>\n");
        }
    } else if (strncmp(line, "SETWIFI ", 8) == 0) {
        char *rest = line + 8;
        char *sp = strchr(rest, ' ');
        if (sp) {
            *sp = '\0';
            char *ssid = trim(rest);
            char *pass = trim(sp + 1);

            /* Store only if tracker_id is already configured. */
            if (strlen(backend_tracker_id(&g_backend)) > 0) {
                backend_save_wifi(&g_backend, ssid, pass);
                printf("[PROV] WiFi saved. Restarting...\n");
                vTaskDelay(pdMS_TO_TICKS(1000));
                esp_restart();
            } else {
                printf("[PROV] Set tracker first: PROVISION <ID> <PIN>\n");
            }
        }
    } else if (strcmp(line, "STATUS") == 0) {
        printf("[STATUS] provisioned=%d tracker=%s token=%s wifi=%s\n",
               backend_is_provisioned(&g_backend) ? 1 : 0,
               backend_tracker_id(&g_backend),
               backend_has_token(&g_backend) ? "yes" : "no",
               backend_wifi_connected() ? "connected" : "disconnected");
    } else if (strcmp(line, "CLEAR") == 0) {
        backend_clear_config(&g_backend);
        storage_clear(&g_storage);
        printf("[PROV] Config and SPIFFS log cleared. Restarting...\n");
        vTaskDelay(pdMS_TO_TICKS(1000));
        esp_restart();
    } else if (strcmp(line, "CLEARLOG") == 0) {
        storage_clear(&g_storage);
        printf("[PROV] SPIFFS log cleared.\n");
    }
}

/* ------------------------------------------------------------------ */
// Діагностика / звіт
static void build_diagnostics_json(char *out, size_t cap)
{
    snprintf(out, cap, "{\"bmp\":%u,\"mpu\":%u,\"gps\":%u,\"spiffs\":%u}",
             (unsigned)g_health.bmp.code, (unsigned)g_health.mpu.code,
             (unsigned)g_health.gps.code, (unsigned)g_health.spiffs.code);
}

static void print_row(const char *name, const module_health_t *m)
{
    if (m->ok && m->code == ERR_NONE) {
        printf("  [OK]            %-8s %s\n", name, m->msg);
    } else if (m->ok) {
        printf("  [!] WARNING     %-8s CODE %u: %s\n", name, (unsigned)m->code, m->msg);
    } else {
        printf("  [X] ERROR       %-8s CODE %u: %s\n", name, (unsigned)m->code, m->msg);
    }
}

static void print_startup_report(void)
{
    printf("\n");
    printf("==============================================================\n");
    printf("   SMART PARCEL TRACKER  v%s\n", FW_VERSION);
    printf("   Boot #%lu | Wakeup: %s | Status: %s\n",
           (unsigned long)g_info.boot_count, g_info.wakeup_reason,
           system_health_overall_status(&g_health));
    printf("   Provisioned: %s | Tracker: %s\n",
           backend_is_provisioned(&g_backend) ? "yes" : "no",
           backend_tracker_id(&g_backend));
    printf("==============================================================\n");

    print_row("BMP280", &g_health.bmp);
    print_row("MPU6050", &g_health.mpu);
    print_row("GPS", &g_health.gps);
    print_row("SPIFFS", &g_health.spiffs);

    printf("--------------------------------------------------------------\n");
    printf("  MPU WHO_AM_I = 0x%02X | GPS NMEA chars = %lu | SPIFFS free = %lu B | Records = %lu\n",
           (unsigned)g_health.mpu_who_am_i,
           (unsigned long)g_health.gps_chars,
           (unsigned long)storage_free_bytes(&g_storage),
           (unsigned long)storage_count_records(&g_storage));

    if (g_last.bmp_valid) {
        printf("  BMP280: %.2f C, %.2f hPa\n", g_last.temp_c, g_last.pressure_hpa);
    }
    if (g_last.mpu_valid) {
        printf("  MPU   : roll %.1f, pitch %.1f, g %.2f\n",
               g_last.roll, g_last.pitch, g_last.g_force);
    }
    printf("==============================================================\n");
}

/* ------------------------------------------------------------------ */
// Запис + синхронізація
static void record_now(void)
{
    g_last.boot = g_info.boot_count;
    g_last.seq = power_next_seq();
    snprintf(g_last.wakeup, sizeof(g_last.wakeup), "%s", g_info.wakeup_reason);

    char line[640];
    telemetry_to_json(&g_last, line, sizeof(line));

    bool ok = storage_append(&g_storage, line);
    printf("[LOG] %s #%lu: %s\n", ok ? "saved" : "FAILED",
           (unsigned long)g_last.seq, line);

    sensors_reset_peak(&g_sensors);
    g_recorded = true;
}

static void sync_network(void)
{
    if (!backend_is_provisioned(&g_backend)) {
        printf("[NET] Not provisioned, skipping sync\n");
        return;
    }

    /* 1. Connect to Wi-Fi (network first, then claim). */
    if (!backend_connect_wifi(&g_backend, 15000)) {
        printf("[NET] WiFi failed, data stays in SPIFFS\n");
        return;
    }

    /* 2. Claim token if not stored yet (Wi-Fi is up now). */
    if (!backend_has_token(&g_backend)) {
        printf("[NET] No token, attempting claim...\n");
        if (!backend_claim_token(&g_backend)) {
            printf("[NET] Claim failed, will retry next wake\n");
            backend_disconnect_wifi(&g_backend);
            return;
        }
    }

    /* 3. Sync time. */
    backend_sync_ntp(10000);

    /* 4. Send buffered records. */
    uint32_t count = storage_count_records(&g_storage);
    if (count > 0) {
        printf("[NET] Sending %lu records...\n", (unsigned long)count);

        static char json_buf[8192];
        uint32_t n = storage_read_all_as_json_array(&g_storage, json_buf,
                                                    sizeof(json_buf), 20);

        if (n > 0) {
            char diag_json[128];
            build_diagnostics_json(diag_json, sizeof(diag_json));

            int processed = backend_send_batch(&g_backend, json_buf, diag_json);
            printf("[NET] Processed: %d / %lu\n", processed, (unsigned long)n);

            if (processed >= (int)n && n > 0) {
                storage_clear(&g_storage);
                printf("[NET] SPIFFS log cleared\n");
            } else if (processed > 0) {
                printf("[NET] Partial send, will retry remaining records next wake\n");
            }
        }
    } else if (g_recorded) {
        /* No buffered records: send the current one. */
        char line[640];
        telemetry_to_json(&g_last, line, sizeof(line));

        char diag_json[128];
        build_diagnostics_json(diag_json, sizeof(diag_json));

        if (backend_send_record(&g_backend, line, diag_json)) {
            printf("[NET] Current record sent\n");
        } else {
            printf("[NET] Send failed, saved to SPIFFS\n");
            storage_append(&g_storage, line);
        }
    }

    /* 5. Disconnect Wi-Fi. */
    backend_disconnect_wifi(&g_backend);
}

/* ------------------------------------------------------------------ */
/* app_main (setup + loop)                                             */
/* ------------------------------------------------------------------ */
void app_main(void)
{
    // NVS потрібен для Wi-Fi
    esp_err_t nvs_err = nvs_flash_init();
    if (nvs_err == ESP_ERR_NVS_NO_FREE_PAGES ||
        nvs_err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        nvs_err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(nvs_err);

    console_init();
    vTaskDelay(pdMS_TO_TICKS(500));

    backend_init(&g_backend);
    power_begin(&g_info);

    system_health_init(&g_health);
    sensors_init(&g_sensors, &g_health);
    storage_init(&g_storage, &g_health);

    /* ---- Provisioning: if not configured through Config.h ---- */
    if (!backend_is_provisioned(&g_backend)) {
        printf("\n");
        printf("==============================================================\n");
        printf("   NOT PROVISIONED\n");
        printf("   Set TRACKER_ID and TRACKER_PIN in config.h\n");
        printf("   or type in the Serial Monitor:\n");
        printf("   PROVISION <TRACKER_ID> <PIN>\n");
        printf("   e.g.: PROVISION PARCEL-001 1234\n");
        printf("   or: STATUS / CLEAR\n");
        printf("==============================================================\n");
        /* Do not block: the device works offline (SPIFFS only). */
    }

    /* Give the GPS a couple of seconds before the startup report. */
    uint32_t t0 = millis_now();
    while ((millis_now() - t0) < STARTUP_LISTEN_MS) {
        sensors_update(&g_sensors);
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    sensors_sample(&g_sensors, &g_last);

    print_startup_report();

    printf("[SYS] Activity window %lu s before Deep Sleep\n",
           (unsigned long)(SERVER_WINDOW_MS / 1000));

    uint32_t last_send_time = 0;
    bool     first_cycle = true;

    for (;;) {
        /* Handle serial commands (also after provisioning). */
        handle_serial_provisioning();

        sensors_update(&g_sensors);

        uint32_t now = millis_now();

        /* Periodic record + upload (every SEND_INTERVAL_MS). */
        if (first_cycle || (now - last_send_time >= SEND_INTERVAL_MS)) {
            first_cycle = false;
            last_send_time = now;

            /* Refresh sensor snapshot before recording. */
            sensors_sample(&g_sensors, &g_last);

            g_recorded = false;
            record_now();

            sync_network();

            /* Deep sleep after sync. Disabled by default. */
            if (ENABLE_DEEP_SLEEP) {
                backend_disconnect_wifi(&g_backend);
                power_sleep(); /* does not return */
            }
        }

        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
