#ifndef SMARTPARCEL_STORAGE_H
#define SMARTPARCEL_STORAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "telemetry.h"

typedef struct {
    system_health_t *health;
    bool             mounted;
} storage_t;

// Монтує SPIFFS (форматує, якщо перший/битий маунт) і оновлює здоров'я
void storage_init(storage_t *s, system_health_t *health);

// Дописує один JSON-рядок; при заповненні робить FIFO-cleanup
bool storage_append(storage_t *s, const char *json_line);

// Видаляє весь лог
bool storage_clear(storage_t *s);

// Читає записи як JSON-масив у буфер.
// Повертає кількість скопійованих записів.
uint32_t storage_read_all_as_json_array(storage_t *s, char *buf, size_t buf_size,
                                        uint32_t max_records);

uint32_t storage_count_records(storage_t *s);
size_t   storage_log_size(storage_t *s);
size_t   storage_free_bytes(storage_t *s);

#endif /* SMARTPARCEL_STORAGE_H */