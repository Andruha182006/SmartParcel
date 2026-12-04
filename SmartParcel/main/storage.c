#include "storage.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "esp_spiffs.h"
#include "esp_err.h"

#include "config.h"

#define LOG_PATH (STORAGE_BASE_PATH LOG_FILE)
#define TMP_PATH (STORAGE_BASE_PATH LOG_TMP)

// всі операції з одного таска — тримаємо буфери поза стеком
static char s_line[768];

/* ------------------------------------------------------------------ */
// Коли розділ забитий — відкидаємо найстаріші записи та перепаковуємо
static bool storage_trim_oldest(storage_t *s)
{
    size_t size = storage_log_size(s);
    if (size == 0) {
        return true;
    }

    size_t to_drop = size * FIFO_DROP_PERCENT / 100;
    if (to_drop < 1) {
        to_drop = 1;
    }

    // якщо навіть після чистки не вистачає місця — просто видаляємо лог
    if (storage_free_bytes(s) < (size - to_drop) + 4096) {
        remove(LOG_PATH);
        return true;
    }

    FILE *in = fopen(LOG_PATH, "r");
    if (!in) {
        return false;
    }
    FILE *out = fopen(TMP_PATH, "w");
    if (!out) {
        fclose(in);
        return false;
    }

    // пропускаємо перші to_drop байт (цілі рядки разом з '\n')
    size_t skipped = 0;
    while (skipped < to_drop && fgets(s_line, sizeof(s_line), in)) {
        skipped += strlen(s_line);
    }

    // решту копіюємо блоками
    uint8_t buf[256];
    size_t r;
    while ((r = fread(buf, 1, sizeof(buf), in)) > 0) {
        fwrite(buf, 1, r, out);
    }

    fclose(in);
    fclose(out);

    remove(LOG_PATH);
    return rename(TMP_PATH, LOG_PATH) == 0;
}

/* ------------------------------------------------------------------ */
// Монтуємо SPIFFS. Якщо розділ битий — форматуємо автоматично.
void storage_init(storage_t *s, system_health_t *health)
{
    s->health = health;
    s->mounted = false;

    esp_vfs_spiffs_conf_t conf = {
        .base_path = STORAGE_BASE_PATH,
        .partition_label = STORAGE_PARTITION,
        .max_files = 5,
        .format_if_mount_failed = true, // форматуємо тільки якщо маунт не вдався
    };

    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK) {
        printf("[SPIFFS] mount failed: %s\n", esp_err_to_name(ret));
        module_health_set_code(&s->health->spiffs, false, ERR_SPIFFS_MOUNT_FAIL);
        return;
    }

    s->mounted = true;
    module_health_set(&s->health->spiffs, true, ERR_NONE, "Mounted");

    // якщо на старті вже мало місця — чистимо відразу
    if (storage_free_bytes(s) < FS_MIN_FREE_BYTES) {
        storage_trim_oldest(s);
        module_health_set_code(&s->health->spiffs, true, ERR_SPIFFS_FULL);
    }
}

size_t storage_log_size(storage_t *s)
{
    if (!s->mounted) {
        return 0;
    }
    struct stat st;
    if (stat(LOG_PATH, &st) != 0) {
        return 0;
    }
    return (size_t)st.st_size;
}

// рахуємо записи по '\n' — один запис = один рядок JSON
uint32_t storage_count_records(storage_t *s)
{
    if (!s->mounted) {
        return 0;
    }

    FILE *f = fopen(LOG_PATH, "r");
    if (!f) {
        return 0;
    }

    uint32_t n = 0;
    uint8_t buf[256];
    size_t r;
    while ((r = fread(buf, 1, sizeof(buf), f)) > 0) {
        for (size_t i = 0; i < r; ++i) {
            if (buf[i] == '\n') {
                ++n;
            }
        }
    }
    fclose(f);
    return n;
}

// дописуємо запис у кінець, інакше робимо FIFO-cleanup
bool storage_append(storage_t *s, const char *json_line)
{
    if (!s->mounted) {
        return false;
    }

    size_t len = strlen(json_line) + 1; // +1 для '\n'

    // переповнення або мало вільного місця -> чистимо найстарше
    if (storage_log_size(s) + len > LOG_MAX_BYTES ||
        storage_free_bytes(s) < FS_MIN_FREE_BYTES + len) {
        printf("[SPIFFS] log full -> FIFO cleanup\n");
        storage_trim_oldest(s);
        module_health_set_code(&s->health->spiffs, true, ERR_SPIFFS_FULL);
    }

    FILE *f = fopen(LOG_PATH, "a");
    if (!f) {
        return false;
    }

    size_t w = fwrite(json_line, 1, strlen(json_line), f);
    w += fwrite("\n", 1, 1, f);
    fclose(f);

    return w == len;
}

// збираємо записи з файлу в один JSON-масив для batch-відправки
uint32_t storage_read_all_as_json_array(storage_t *s, char *buf, size_t buf_size,
                                         uint32_t max_records)
{
    if (!s->mounted || buf_size < 4) {
        if (buf_size > 0) {
            buf[0] = '\0';
        }
        return 0;
    }

    FILE *f = fopen(LOG_PATH, "r");
    if (!f) {
        buf[0] = '\0';
        return 0;
    }

    size_t pos = 0;
    buf[pos++] = '[';
    uint32_t count = 0;
    bool first = true;

    while (fgets(s_line, sizeof(s_line), f)) {
        if (max_records > 0 && count >= max_records) {
            break;
        }

        // обрізаємо пробіли на початку/в кінці
        char *p = s_line;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            ++p;
        }
        size_t l = strlen(p);
        while (l > 0) {
            char c = p[l - 1];
            if (c != '\n' && c != '\r' && c != ' ' && c != '\t') {
                break;
            }
            p[--l] = '\0';
        }
        if (l == 0) {
            continue;
        }

        // місце для: коми (якщо не перша) + рядок + ']' + '\0'
        size_t needed = l + (first ? 0 : 1) + 2;
        if (pos + needed > buf_size) {
            break;
        }

        if (!first) {
            buf[pos++] = ',';
        }
        first = false;
        memcpy(buf + pos, p, l);
        pos += l;
        ++count;
    }
    fclose(f);

    if (pos + 1 >= buf_size) {
        buf[buf_size - 1] = '\0';
        return count;
    }

    buf[pos++] = ']';
    buf[pos] = '\0';
    return count;
}

bool storage_clear(storage_t *s)
{
    if (!s->mounted) {
        return false;
    }

    // ENOENT = файлу й не було, це теж нормально
    int rc = remove(LOG_PATH);
    bool ok = (rc == 0) || (errno == ENOENT);
    if (ok) {
        module_health_set(&s->health->spiffs, true, ERR_NONE, "Mounted");
    }
    return ok;
}

size_t storage_free_bytes(storage_t *s)
{
    if (!s->mounted) {
        return 0;
    }

    size_t total = 0;
    size_t used = 0;
    if (esp_spiffs_info(STORAGE_PARTITION, &total, &used) != ESP_OK) {
        return 0;
    }
    return (total > used) ? (total - used) : 0;
}