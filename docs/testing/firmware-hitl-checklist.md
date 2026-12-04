# Firmware HITL — чек-лист ручних тестів на платі

Тести, які не потребують авто‑тестів на ПК: вимикаємо Wi-Fi, відриваємо датчики,
дивимося Serial Monitor. Кожен пункт: **очікуваний результат** + **критерій провалу**.

Підключення:

```powershell
idf.py -p COM15 flash monitor
```

---

## 1. Офлайн-буфер SPIFFS

**Мета:** перевірити offline-first модель і накопичення-відправку.

| Крок | Дія | Очікуваний результат |
|---|---|---|
| 1.1 | Вимкнути роутер (або забрати Wi-Fi у пристрою назву мережі) | `[NET] WiFi connection failed (no known network found)` |
| 1.2 | Дати попрацювати 3–5 циклів (по 60 с) | `[LOG] saved #N: {...}` кожен цикл; `[NET] WiFi connection failed` |
| 1.3 | Порахувати записи | `STARTUP` report: `SPIFFS free = ...`, `Records = N` — лічильник зростає |
| 1.4 | Увімкнути роутер, дочекатись циклу | `[NET] Connecting to TP-Link_...` → `IP_EVENT_STA_GOT_IP` |
| 1.5 | Перевірити відправку | `[NET] Sending N records...` → `[NET] Processed: N / N` |
| 1.6 | Перевірити очищення | `[NET] SPIFFS log cleared`; наступний старт: `Records = 0` |

**Провал, якщо:** лічильник не зростає; `storage_append` повертає false; після відправки
`Records` не обнуляється; `Processed < N` без повідомлення про partial.

### 1.7 Переповнення SPIFFS (FIFO)

| Крок | Дія | Очікуваний результат |
|---|---|---|
| — | Тримати Wi-Fi вимкненим довше, ніж вміщає 400 КБ | У лозі `[SPIFFS] log full -> FIFO cleanup`; старі записи відкидаються, нові пишуться; `free = ...` ≈ 350 КБ |

---

## 2. Відмова датчиків

**Мета:** пристрій не зависає (немає watchdog-reset) і коректно рапортує діагностику.

| Крок | Дія | Очікуваний результат |
|---|---|---|
| 2.1 | Витягнути SDA/SCL у **BMP280** | `print_startup_report`: `[X] ERROR BMP280 CODE 101`; телеметрія `bmp_valid:false` → `"temp":null,"pressure":null` |
| 2.2 | Витягнути SDA/SCL у **MPU6050** | `[X] ERROR MPU6050 CODE 201`; `"shock":false,"accel":0.00,"pitch":0.0,"roll":0.0` |
| 2.3 | Поки датчик від keyed: дати 5+ хвилин | `retry_missing()` кожні `RETRY_INIT_MS=5000` не блокує loop; watchdog не спрацьовує |
| 2.4 | Від'єднати GPS (витягнути TX) | `[!] WARNING GPS CODE 302 GPS UART offline: no NMEA chars` через 3 с |
| 2.5 | GPS підключений, але без антени/в приміщенні | `[!] WARNING GPS CODE 301 Searching satellites/No satellite fix (timeout)` |
| 2.6 | Дивитись телеметрію | відсутні сенсори → `"lat":null,"lng":null,"speed":0`, `boot_count` зростає |

**Провал, якщо:** boot-loop (`rst:0x...`), watchdog reset, або звіт показує `[OK]`
для від'єднаного датчика.

---

## 3. Deep Sleep та пробудження

**Мета:** розібратися з `ENABLE_DEEP_SLEEP` (за разом 0).

| Крок | Дія | Очікуваний результат |
|---|---|---|
| 3.1 | `config.h`: `ENABLE_DEEP_SLEEP 1` → прошити | У лозі `[POWER] Deep Sleep: timer 300s + EXT0 GPIO33` |
| 3.2 | Після `sync_network()` — дочекатись засинання | UART замовкає; струм < 10 мА (або ~10 мкА за datasheet) |
| 3.3 | Через 5 хвилин | Пристрій прокинеться: `Boot #2`, `Wakeup: timer` |
| 3.4 | Замкнути GPIO33 на GND коротко | Пробудження від `manual_button` |
| 3.5 | Тримати GPIO33 замкненим при sleep | `[POWER] GPIO33 is HIGH -> EXT0 disabled, timer only` — без негайного циклічного пробудження |

**Провал, якщо:** immediate wake-loop (`Boot #N` кожні кілька секунд), або
`Wakeup: other` при спрацюванні таймера.

---

## 4. Wi-Fi: fallback і скан

| Крок | Дія | Очікуваний результат |
|---|---|---|
| 4.1 | Забрати основну Wi-Fi мережу (вимкнути роутер) | `[NET] Scanning available networks...` → `[NET] Found: <SSID2>` → підключення до другої мережі з `config.h` |
| 4.2 | Задати NVS через `SETWIFI` | `[PROV] WiFi saved. Restarting...` → підключення до нової мережі |
| 4.3 | `CLEAR` | Конфіг і лог очищені, `provisioned=0` на старті |

---

## 5. Серверний контракт (без ngrok)

**Мета:** тестувати мережу локально, без публічного тунелю.

| Крок | Дія | Очікуваний результат |
|---|---|---|
| 5.1 | На ПК підняти `backend` (docker compose) | API на `http://<IP-ПК>:8000` |
| 5.2 | `config.h`: `SERVER_URL "http://<IP-ПК>:8000"` (без TLS) | Прошивка використовує HTTP замість HTTPS |
| 5.3 | Перешити, дати цикл | `POST /device/records -> 201` → `Processed: 1 / 1` → `SPIFFS log cleared` |
| 5.4 | Підмінити код відповіді на 400/401 (наприклад поганим токеном) | `Processed: 0 / 1`; запис залишається у SPIFFS і піде на наступному циклі |

---

## 6. Реєстрація результатів

| Дата | Кроки | Результат | Примітки |
|---|---|---|---|
| 2026-12-04 | — | ⏳ не виконано | потребує плати + Wi-Fi |