#include "backend_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "esp_err.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "config.h"

// Wi-Fi + HTTPS-клієнт до бекенду. Портування з Arduino BackendClient.cpp.

#define TAG "NET"

#define WIFI_CONNECTED_BIT BIT0

static EventGroupHandle_t s_wifi_event_group = NULL;
static bool               s_wifi_initialized = false;
static bool               s_wifi_started = false;

// спільний буфер тіла HTTP (запити тільки по одному)
static char s_http_body[9216];

/* ------------------------------------------------------------------ */
// Мелкі хелпери
static void copy_str(char *dst, size_t dst_size, const char *src)
{
    if (!dst || dst_size == 0) {
        return;
    }
    snprintf(dst, dst_size, "%s", src ? src : "");
}

static void nvs_get_str_safe(nvs_handle_t handle, const char *key,
                             char *buf, size_t buf_size)
{
    size_t len = buf_size;
    if (nvs_get_str(handle, key, buf, &len) != ESP_OK) {
        buf[0] = '\0';
    }
}

/* ------------------------------------------------------------------ */
// NVS: конфіг пристрою (ssid/pass/tracker/pin/token)
static void load_from_nvs(backend_client_t *b)
{
    memset(b, 0, sizeof(*b));

    nvs_handle_t handle;
    if (nvs_open(NVS_NS, NVS_READONLY, &handle) == ESP_OK) {
        nvs_get_str_safe(handle, "ssid", b->ssid, sizeof(b->ssid));
        nvs_get_str_safe(handle, "pass", b->pass, sizeof(b->pass));
        nvs_get_str_safe(handle, "tracker_id", b->tracker_id, sizeof(b->tracker_id));
        nvs_get_str_safe(handle, "pin", b->pin, sizeof(b->pin));
        nvs_get_str_safe(handle, "device_token", b->device_token,
                         sizeof(b->device_token));
        nvs_close(handle);
    }

    if (b->ssid[0] == '\0' && strlen(WIFI_SSID) > 0) {
        copy_str(b->ssid, sizeof(b->ssid), WIFI_SSID);
        copy_str(b->pass, sizeof(b->pass), WIFI_PASS);
    }
    if (b->tracker_id[0] == '\0' && strlen(TRACKER_ID) > 0) {
        copy_str(b->tracker_id, sizeof(b->tracker_id), TRACKER_ID);
    }
    if (strlen(b->pin) != 4 && strlen(TRACKER_PIN) == 4) {
        copy_str(b->pin, sizeof(b->pin), TRACKER_PIN);
    }

    // provisioned = tracker_id + 4-значний PIN (токен отримуємо пізніше)
    b->provisioned = (strlen(b->tracker_id) > 0 && strlen(b->pin) == 4);
}

static void save_to_nvs(const char *key, const char *value)
{
    nvs_handle_t handle;
    if (nvs_open(NVS_NS, NVS_READWRITE, &handle) != ESP_OK) {
        return;
    }
    nvs_set_str(handle, key, value ? value : "");
    nvs_commit(handle);
    nvs_close(handle);
}

/* ------------------------------------------------------------------ */
// Гетери / сеттери конфігу
void backend_init(backend_client_t *b)
{
    load_from_nvs(b);
    printf("[%s] begin: provisioned=%d, tracker=%s\n",
           TAG, b->provisioned ? 1 : 0, b->tracker_id);
}

bool backend_is_provisioned(const backend_client_t *b)
{
    return b->provisioned;
}

bool backend_has_token(const backend_client_t *b)
{
    return strlen(b->device_token) > 0;
}

const char *backend_tracker_id(const backend_client_t *b)
{
    return b->tracker_id;
}

void backend_save_config(backend_client_t *b, const char *ssid, const char *pass,
                         const char *tracker_id, const char *pin)
{
    copy_str(b->ssid, sizeof(b->ssid), ssid);
    copy_str(b->pass, sizeof(b->pass), pass);
    copy_str(b->tracker_id, sizeof(b->tracker_id), tracker_id);
    copy_str(b->pin, sizeof(b->pin), pin);

    save_to_nvs("ssid", b->ssid);
    save_to_nvs("pass", b->pass);
    save_to_nvs("tracker_id", b->tracker_id);
    save_to_nvs("pin", b->pin);

    printf("[%s] Config saved: ssid=%s tracker=%s\n", TAG, b->ssid, b->tracker_id);
}

void backend_save_wifi(backend_client_t *b, const char *ssid, const char *pass)
{
    copy_str(b->ssid, sizeof(b->ssid), ssid);
    copy_str(b->pass, sizeof(b->pass), pass);

    save_to_nvs("ssid", b->ssid);
    save_to_nvs("pass", b->pass);

    printf("[%s] WiFi saved: ssid=%s\n", TAG, b->ssid);
}

void backend_clear_config(backend_client_t *b)
{
    nvs_handle_t handle;
    if (nvs_open(NVS_NS, NVS_READWRITE, &handle) == ESP_OK) {
        nvs_erase_all(handle);
        nvs_commit(handle);
        nvs_close(handle);
    }

    memset(b->ssid, 0, sizeof(b->ssid));
    memset(b->pass, 0, sizeof(b->pass));
    memset(b->tracker_id, 0, sizeof(b->tracker_id));
    memset(b->pin, 0, sizeof(b->pin));
    memset(b->device_token, 0, sizeof(b->device_token));
    b->provisioned = false;

    printf("[%s] Config cleared\n", TAG);
}

/* ------------------------------------------------------------------ */
// Wi-Fi
static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    (void)arg;
    (void)event_data;

    if (base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static void wifi_init_once(void)
{
    if (s_wifi_initialized) {
        return;
    }

    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());

    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(err);
    }

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                        &wifi_event_handler, NULL, NULL);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                        &wifi_event_handler, NULL, NULL);

    s_wifi_initialized = true;
}

static void wifi_ensure_started(void)
{
    if (!s_wifi_started) {
        esp_err_t err = esp_wifi_start();
        if (err == ESP_OK || err == ESP_ERR_WIFI_STATE) {
            s_wifi_started = true;
        }
    }
}

static bool wifi_connect_ssid(const char *ssid, const char *pass,
                              uint32_t timeout_ms)
{
    wifi_init_once();

    xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);

    if (s_wifi_started) {
        esp_wifi_disconnect();
    }
    esp_wifi_set_mode(WIFI_MODE_STA);

    wifi_config_t wc;
    memset(&wc, 0, sizeof(wc));
    copy_str((char *)wc.sta.ssid, sizeof(wc.sta.ssid), ssid);
    copy_str((char *)wc.sta.password, sizeof(wc.sta.password), pass);
    wc.sta.threshold.authmode = WIFI_AUTH_OPEN;

    // esp_wifi_set_config() хоче, щоб STA-інтерфейс уже був піднятий
    wifi_ensure_started();
    esp_wifi_set_config(WIFI_IF_STA, &wc);
    esp_wifi_connect();

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT,
                                           pdTRUE, pdFALSE,
                                           pdMS_TO_TICKS(timeout_ms));
    if (bits & WIFI_CONNECTED_BIT) {
        return true;
    }

    esp_wifi_disconnect();
    return false;
}

static bool scan_and_retry(backend_client_t *b,
                           const char *const *ssids,
                           const char *const *passes,
                           int count)
{
    // Даємо попередньому disconnect'у добити перед сканом
    if (s_wifi_started) {
        esp_wifi_disconnect();
    }
    vTaskDelay(pdMS_TO_TICKS(100));

    // скан усіх каналів, блокуючий режим
    wifi_scan_config_t scan_cfg = { 0 };
    if (esp_wifi_scan_start(&scan_cfg, true) != ESP_OK) {
        return false;
    }

    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    if (ap_count == 0) {
        return false;
    }
    if (ap_count > 20) {
        ap_count = 20;
    }

    wifi_ap_record_t *records = calloc(ap_count, sizeof(*records));
    if (!records) {
        return false;
    }

    uint16_t got = ap_count;
    esp_wifi_scan_get_ap_records(&got, records);

    bool connected = false;
    for (uint16_t i = 0; i < got && !connected; ++i) {
        printf("[%s] Found: %s (RSSI: %d)\n", TAG,
               (const char *)records[i].ssid, records[i].rssi);
        for (int j = 0; j < count; ++j) {
            if (strcmp((const char *)records[i].ssid, ssids[j]) == 0) {
                printf("[%s] Retrying %s...\n", TAG, ssids[j]);
                if (wifi_connect_ssid(ssids[j], passes[j], 10000)) {
                    copy_str(b->ssid, sizeof(b->ssid), ssids[j]);
                    copy_str(b->pass, sizeof(b->pass), passes[j]);
                    connected = true;
                    break;
                }
            }
        }
    }

    free(records);
    return connected;
}

bool backend_connect_wifi(backend_client_t *b, uint32_t timeout_ms)
{
    // спочатку збережений ssid, потім другий з config.h як fallback
    const char *ssids[2] = { b->ssid, WIFI_SSID2 };
    const char *passes[2] = { b->pass, WIFI_PASS2 };

    for (int i = 0; i < 2; ++i) {
        if (ssids[i][0] == '\0') {
            continue;
        }

        printf("[%s] Connecting to %s...\n", TAG, ssids[i]);
        if (wifi_connect_ssid(ssids[i], passes[i], timeout_ms)) {
            printf("[%s] Connected to %s\n", TAG, ssids[i]);
            copy_str(b->ssid, sizeof(b->ssid), ssids[i]);
            copy_str(b->pass, sizeof(b->pass), passes[i]);
            return true;
        }
        printf("[%s] Failed to connect to %s\n", TAG, ssids[i]);
    }

    printf("[%s] Scanning available networks...\n", TAG);
    if (scan_and_retry(b, ssids, passes, 2)) {
        printf("[%s] Connected to %s\n", TAG, b->ssid);
        return true;
    }

    printf("[%s] WiFi connection failed (no known network found)\n", TAG);
    return false;
}

void backend_disconnect_wifi(backend_client_t *b)
{
    (void)b;

    if (!s_wifi_initialized) {
        return;
    }

    esp_wifi_disconnect();
    if (s_wifi_started) {
        esp_wifi_stop();
        s_wifi_started = false;
    }
    printf("[%s] WiFi disconnected\n", TAG);
}

bool backend_wifi_connected(void)
{
    wifi_ap_record_t ap;
    return esp_wifi_sta_get_ap_info(&ap) == ESP_OK;
}

/* ------------------------------------------------------------------ */
// NTP: syncing часу з пулу
bool backend_sync_ntp(uint32_t timeout_ms)
{
    setenv("TZ", "UTC0", 1);
    tzset();

    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(NTP_SERVER);
    esp_err_t err = esp_netif_sntp_init(&config);
    if (err != ESP_OK) {
        printf("[%s] NTP init failed: %s\n", TAG, esp_err_to_name(err));
        return false;
    }

    // 1700000000 ≈ 2023-11-14. Якщо менше — час ще не виставився
    uint32_t t0 = millis_now();
    time_t now = 0;
    while (now < 1700000000 && (millis_now() - t0) < timeout_ms) {
        vTaskDelay(pdMS_TO_TICKS(500));
        now = time(NULL);
    }

    bool ok = (now >= 1700000000);
    if (ok) {
        struct tm tm_utc;
        gmtime_r(&now, &tm_utc);
        printf("[%s] NTP sync OK: %04d-%02d-%02d %02d:%02d:%02d UTC\n", TAG,
               tm_utc.tm_year + 1900, tm_utc.tm_mon + 1, tm_utc.tm_mday,
               tm_utc.tm_hour, tm_utc.tm_min, tm_utc.tm_sec);
    } else {
        printf("[%s] NTP sync failed\n", TAG);
    }

    esp_netif_sntp_deinit();
    return ok;
}

/* ------------------------------------------------------------------ */
// HTTP
static bool http_post(backend_client_t *b, const char *path, const char *body,
                      char *response, size_t response_size)
{
    if (response && response_size > 0) {
        response[0] = '\0';
    }

    char url[512];
    snprintf(url, sizeof(url), "%s%s", SERVER_URL, path);

    esp_http_client_config_t cfg = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 15000,
        .skip_cert_common_name_check = true,
    };

    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        printf("[%s] HTTP init failed: %s\n", TAG, url);
        return false;
    }

    esp_http_client_set_header(client, "Content-Type", "application/json");
    if (strlen(b->tracker_id) > 0) {
        esp_http_client_set_header(client, "X-Tracker-Id", b->tracker_id);
    }
    if (strlen(b->device_token) > 0) {
        esp_http_client_set_header(client, "X-Device-Token", b->device_token);
    }

    int body_len = (int)strlen(body);
    esp_err_t err = esp_http_client_open(client, body_len);
    if (err != ESP_OK) {
        printf("[%s] HTTP open failed: %s\n", TAG, esp_err_to_name(err));
        esp_http_client_cleanup(client);
        return false;
    }

    int written = 0;
    while (written < body_len) {
        int w = esp_http_client_write(client, body + written, body_len - written);
        if (w <= 0) {
            printf("[%s] HTTP write failed (%d/%d)\n", TAG, written, body_len);
            esp_http_client_close(client);
            esp_http_client_cleanup(client);
            return false;
        }
        written += w;
    }

    int64_t content_len = esp_http_client_fetch_headers(client);
    int status = esp_http_client_get_status_code(client);
    printf("[%s] POST %s -> %d\n", TAG, path, status);

    if (content_len < 0) {
        printf("[%s] HTTP headers failed: %s\n", TAG, esp_err_to_name((esp_err_t)content_len));
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return false;
    }

    if (response && response_size > 0) {
        int n = esp_http_client_read_response(client, response,
                                               (int)response_size - 1);
        if (n < 0) {
            n = 0;
        }
        response[n] = '\0';
    } else {
        char drain[64];
        while (esp_http_client_read(client, drain, sizeof(drain)) > 0) {
            /* discard */
        }
    }

    esp_http_client_close(client);
    esp_http_client_cleanup(client);

    return status >= 200 && status < 300;
}

/* ------------------------------------------------------------------ */
// Claim токена і відправка телеметрії
bool backend_claim_token(backend_client_t *b)
{
    if (strlen(b->tracker_id) == 0 || strlen(b->pin) != 4) {
        printf("[%s] Cannot claim: missing tracker_id or pin\n", TAG);
        return false;
    }

    char body[128];
    snprintf(body, sizeof(body), "{\"pin\":\"%s\"}", b->pin);

    char response[512];
    if (!http_post(b, "/device/claim", body, response, sizeof(response))) {
        printf("[%s] Claim failed: %s\n", TAG, response);
        return false;
    }

    /* Parse {"device_token": "..."} (manual parsing, no JSON library). */
    const char *key = strstr(response, "\"device_token\"");
    if (!key) {
        printf("[%s] Claim response missing device_token\n", TAG);
        return false;
    }

    const char *colon = strchr(key, ':');
    if (!colon) {
        return false;
    }
    const char *q1 = strchr(colon, '"');
    if (!q1) {
        return false;
    }
    ++q1;
    const char *q2 = strchr(q1, '"');
    if (!q2) {
        return false;
    }

    size_t token_len = (size_t)(q2 - q1);
    if (token_len == 0 || token_len >= sizeof(b->device_token)) {
        return false;
    }

    memcpy(b->device_token, q1, token_len);
    b->device_token[token_len] = '\0';

    save_to_nvs("device_token", b->device_token);
    b->provisioned = true;

    printf("[%s] Claim successful, token saved\n", TAG);
    return true;
}

bool backend_send_record(backend_client_t *b, const char *json_line,
                         const char *diagnostics_json)
{
    if (!b->provisioned) {
        printf("[%s] Not provisioned, skipping send\n", TAG);
        return false;
    }

    if (diagnostics_json && diagnostics_json[0]) {
        snprintf(s_http_body, sizeof(s_http_body),
                 "{\"records\":[%s],\"diagnostics\":%s}",
                 json_line, diagnostics_json);
    } else {
        snprintf(s_http_body, sizeof(s_http_body),
                 "{\"records\":[%s]}", json_line);
    }

    char response[256];
    return http_post(b, "/device/records", s_http_body, response, sizeof(response));
}

int backend_send_batch(backend_client_t *b, const char *json_array,
                       const char *diagnostics_json)
{
    if (!b->provisioned) {
        return 0;
    }

    if (diagnostics_json && diagnostics_json[0]) {
        snprintf(s_http_body, sizeof(s_http_body),
                 "{\"records\":%s,\"diagnostics\":%s}",
                 json_array, diagnostics_json);
    } else {
        snprintf(s_http_body, sizeof(s_http_body),
                 "{\"records\":%s}", json_array);
    }

    char response[256];
    if (!http_post(b, "/device/records", s_http_body, response, sizeof(response))) {
        return 0;
    }

    int accepted = 0;
    int duplicates = 0;

    const char *key = strstr(response, "\"accepted\"");
    if (key) {
        const char *colon = strchr(key, ':');
        if (colon) {
            accepted = atoi(colon + 1);
        }
    }

    key = strstr(response, "\"duplicates\"");
    if (key) {
        const char *colon = strchr(key, ':');
        if (colon) {
            duplicates = atoi(colon + 1);
        }
    }

    return accepted + duplicates;
}
