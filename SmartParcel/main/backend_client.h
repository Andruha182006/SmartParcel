#ifndef SMARTPARCEL_BACKEND_CLIENT_H
#define SMARTPARCEL_BACKEND_CLIENT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool provisioned;

    char ssid[64];
    char pass[64];
    char tracker_id[24];
    char pin[8];
    char device_token[128];
} backend_client_t;

void backend_init(backend_client_t *b);

bool        backend_is_provisioned(const backend_client_t *b);
bool        backend_has_token(const backend_client_t *b);
const char *backend_tracker_id(const backend_client_t *b);
bool        backend_wifi_connected(void);

// Збереження конфігурації в NVS
void backend_save_config(backend_client_t *b, const char *ssid, const char *pass,
                         const char *tracker_id, const char *pin);
void backend_save_wifi(backend_client_t *b, const char *ssid, const char *pass);
void backend_clear_config(backend_client_t *b);

// Wi-Fi
bool backend_connect_wifi(backend_client_t *b, uint32_t timeout_ms);
void backend_disconnect_wifi(backend_client_t *b);

// NTP
bool backend_sync_ntp(uint32_t timeout_ms);

// Provisioning: беремо токен за tracker_id + PIN і зберігаємо в NVS
bool backend_claim_token(backend_client_t *b);

// Телеметрія
bool backend_send_record(backend_client_t *b, const char *json_line,
                         const char *diagnostics_json);
int  backend_send_batch(backend_client_t *b, const char *json_array,
                        const char *diagnostics_json);

#endif /* SMARTPARCEL_BACKEND_CLIENT_H */