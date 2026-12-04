# 04 — Сценарії взаємодії (UML Sequence Diagrams)

> Три критичні флоу: provisioning + перша телеметрія, цикл збору даних, і
> цільовий флоу керування пристроїм (commands/ACK).

> **Про рівень реалізації:** Scenario 1 та 2 відображають **поточну**, працюючу систему.
> Scenario 3 — цільова (target) архітектура керування, якої зараз ще немає
> у репозиторії; проєктовано за IoT-практиками і позначено як *planned*.

---

## 1. Provisioning + перший успішний інгест

```mermaid
sequenceDiagram
    autonumber
    actor U as "Operator (Serial)"
    participant E as "ESP32 (firmware)"
    participant W as "Wi-Fi AP"
    participant A as "FastAPI /device"
    participant PG as "PostgreSQL"

    Note over E,A: Потрібен наявний трекер у реєстрі (created by Admin)

    E->>E: power_begin(): boot_count++, wakeup_reason
    E->>E: nvs_flash_init() (erase on version error)
    E->>E: sensors_init() + storage_init()
    E->>E: load_from_nvs(): ssid / tracker_id / pin

    alt no tracker or pin
        U->>E: "PROVISION PARCEL-001 1234"
        E->>E: save_to_nvs(tracker_id, pin)
        E-->>U: "[PROV] Restarting..."
        E->>E: esp_restart()
    end

    E->>W: esp_wifi STA connect (timeout)
    W-->>E: IP_EVENT_STA_GOT_IP

    E->>A: POST /device/claim {pin}
    activate A
    A->>A: authenticate via TrackerRepository (for_update)
    A->>PG: UPDATE trackers SET device_token_hash
    A-->>E: 201 {"device_token": "..."}
    deactivate A
    E->>E: save_to_nvs("device_token", token)

    E->>A: POST /device/records (X-Tracker-Id, X-Device-Token)
    activate A
    A->>A: device auth (sha256 compare)
    A->>PG: INSERT ... ON CONFLICT DO NOTHING
    PG-->>A: rowcount = 1
    A-->>E: 201 {"accepted":1,"duplicates":0}
    deactivate A
    E->>E: storage_clear()
```

---

## 2. Цикл збору телеметрії → БД → оновлення графіків

```mermaid
sequenceDiagram
    autonumber
    participant S as "Sensors (BMP/MPU/GPS)"
    participant E as "ESP32"
    participant FS as "SPIFFS JSONL"
    participant A as "FastAPI"
    participant PG as "PostgreSQL"
    participant F as "Frontend"

    loop Every SEND_INTERVAL_MS (60s)
        E->>S: sensors_update()
        S-->>E: g-peak, NMEA chars

        E->>S: sensors_sample()
        S-->>E: telemetry_t (temp, pressure, accel, lat/lng, utc)

        E->>E: telemetry_to_json()
        E->>FS: storage_append(line)

        opt Wi-Fi available
            E->>A: POST /device/records (batch <=20)
            activate A
            A->>PG: INSERT ON CONFLICT(tracker_id,time) DO NOTHING
            PG-->>A: rowcount
            A-->>E: 201 {"accepted":N,"duplicates":M}
            deactivate A

            alt accepted + duplicates == sent
                E->>FS: storage_clear()
            else network fail / partial
                E->>FS: keep records, retry next cycle
            end
        end
    end

    F->>A: GET /parcels
    F->>A: GET /parcels/{id}/records?limit=1000
    A->>PG: SELECT records ORDER BY time
    PG-->>A: rows
    A-->>F: 200 JSON[]
    F->>F: app.js: render charts, drawRoute(), state badge
```

Realtime-розширення (target):

```mermaid
sequenceDiagram
    autonumber
    participant E as "ESP32"
    participant B as "MQTT Broker"
    participant TW as "TelemetryWorker"
    participant A as "FastAPI"
    participant PG as "PostgreSQL"
    participant F as "Frontend (WebSocket)"

    E->>B: publish devices/{id}/telemetry (QoS1, retain=false)
    B->>TW: subscribe
    TW->>A: service.ingest(payload)
    A->>PG: bulk_insert + upsert diagnostics
    PG-->>A: accepted / duplicates
    A->>TW: result
    TW->>F: ws_push {"tracker":id,"record":...}
    F->>F: store.dispatch TELEMETRY_UPDATED -> re-render
```

---

## 3. Керування командним навантаженням (planned)

```mermaid
sequenceDiagram
    autonumber
    actor U as "User"
    participant F as "Frontend"
    participant A as "FastAPI"
    participant PG as "PostgreSQL"
    participant B as "MQTT Broker"
    participant E as "ESP32"

    U->>F: click "Turn relay ON"
    F->>A: POST /device/commands {"relay":"on"}
    activate A
    A->>A: auth + RBAC + owner check
    A->>PG: INSERT device_commands (state=pending)
    A->>B: publish devices/{id}/cmd/relay (QoS1)
    A-->>F: 202 {"command_id":"...","state":"pending"}
    deactivate A

    B->>E: "subscribe devices/{id}/cmd/#"
    E->>E: task: validate + mutate relay GPIO
    E->>B: publish devices/{id}/ack (status=done, ts)
    B->>A: subscribe ack -> CommandWorker
    A->>PG: UPDATE device_commands SET state='done'
    A->>F: ws_push command.ack

    alt timeout (no ack in T)
        A->>PG: set state='timeout'
        A->>F: ws_push command.failed
    end
```

Кроки цільового флоу:

| Крок | Компонент | Дія |
|---|---|---|
| 1 | Frontend | Відправляє команду користувача |
| 2 | API | RBAC, власник, rate-limit; `202 Accepted` + `command_id` |
| 3 | API | Persist у `device_commands` + publish у брокер |
| 4 | ESP32 | Subscribe cmd-topic, валідація, виконання |
| 5 | ESP32 | Publish ACK із фактичним станом |
| 6 | Worker | Update стану команди → WebSocket-subscriber |

### Цільова таблиця `device_commands`

| Поле | Тип | Призначення |
|---|---|---|
| `id` | UUID PK | Ідентифікатор команди |
| `tracker_id` | FK | Цільовий пристрій |
| `payload` | JSONB | Аргументи (relay, mode, threshold) |
| `state` | enum | pending / sent / done / timeout / failed |
| `created_at` | timestamp | Коли створено |
| `acked_at` | timestamp | Коли отримано підтвердження |

---

## 4. Обґрунтування для Scenario 3

Поточний код (`main.c`, `backend_client.c`) не має downlink-механізму: пристрій
лише ініціює зʼєднання (`sync_network`). Тому для завдання керування обрано:

- **MQTT замість HTTP-поллінгу**: стабільний двунаправлений канал із збереженням черги на брокері, коли пристрій у deep sleep.
- **Власна `device_commands` таблиця**: audit trail, відповідність `202 Accepted` на `ACK`, повторна доставка, TTL-політика.
- **QoS1 + idempotency-key** для команд: виключаємо дублювання при retry на рівні брокера.

Поки цей флоу не реалізований, керування можна емулювати через `POST /parcels/{id}/test`
(див. `backend/app/api/routers/parcels.py`) — але це **не** вплив на пристрій, лише на запис.
