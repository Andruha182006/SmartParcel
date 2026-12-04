# End-to-End тестування — Smart Parcel Tracker

Скрипт `device_simulator.py` імітує ESP32 проти реального бекенду:
claim токена → прив'язка до клієнта → відправка маршруту по Львову → удар → верифікація через API.

Тільки стандартна бібліотека Python — ніяких залежностей.

---

## 1. Підняти систему

```powershell
cd C:\Users\Admin\Desktop\SmartParcel

# PostgreSQL + API (backend слухає :8001 за docker-compose, мапуємо на :8000)
docker compose -f backend\docker-compose.yml up --build -d
```

Трекер має існувати в реєстрі. Через API (потрібен адмін — див. відому проблему з `/auth/admin`):

```powershell
curl.exe -sS -X POST http://localhost:8000/admin/trackers ^
  -H "Content-Type: application/json" -H "Authorization: Bearer <JWT-адміна>" ^
  -d "{\"id\":\"PARCEL-001\",\"pin\":\"1234\"}"
```

або напряму в БД:

```sql
INSERT INTO trackers (id, pin, created_at) VALUES ('PARCEL-001', '1234', now());
```

## 2. Запустити симулятор

```powershell
python e2e\device_simulator.py `
  --base http://localhost:8000 `
  --tracker PARCEL-001 --pin 1234 `
  --records 6 --bind
```

Очікуваний вивід:

```text
[SIM] POST /device/claim -> 201
[SIM] device_token = mKG6kbr0h0qf...
[SIM] POST /parcels -> 201 {'id': 'PARCEL-001', 'name': 'E2E посилка'}
[SIM] POST /device/records -> 201  {'accepted': 6, 'duplicates': 0}
[SIM] repeat ingest -> 201  {'accepted': 0, 'duplicates': 6}  (очікуємо accepted=0, duplicates=6)
[SIM] GET /parcels/PARCEL-001/records -> 200 (6 записів)
[SIM] GET diagnostics -> 200 {'bmp': 0, 'mpu': 0, 'gps': 0, 'spiffs': 0}
```

Що це доводить:
- provisioning працює (201 + токен у вигляді sha256-хеша в БД);
- batch ingest працює;
- **ідемпотентність**: повторний той самий батч дає `accepted:0, duplicates:6` (`ON CONFLICT DO NOTHING`);
- прив’язка + права доступу працюють (`GET /parcels` → 200);
- до прив’язаного трекера видно всі записи, відсортовані за часом;
- фінальний запис має `shock:true` (є що показати у frontend).

## 3. Перевірити у фронтенді

```text
http://localhost:8000/login.html
логін sim_client / пароль SimPass1! (значення --password)
```

Очікувано: посилка `E2E посилка` у списку, маршрут на карті Львова, червоний маркер удару, графік аксельометра, діагностика `0/0/0/0`.

## 4. Параметри

| Прапорець | За разу за разом | Опис |
|---|---|---|
| `--base` | `http://localhost:8000` | база API |
| `--tracker` | `PARCEL-001` | tracker_id |
| `--pin` | `1234` | 4-значний PIN |
| `--records` | `6` | кількість точок маршруту |
| `--seed` | `20261204` | seed генератора маршруту (щоб маршрут був відтворюваний) |
| `--bind` | off | створити клієнта + прив’язати трекер |
| `--login` / `--password` | `sim_client` / `SimPass1!` | облікові дані клієнта для `--bind` |

## 5. Нотатки

- **Порядок дій важливий**: прив’язка (`--bind`) йде **до** інгесту, бо backend показує клієнту лише записи після `tracker.bound_at`.
- Час записів генерується на кілька хвилин у майбутнє: коректно для клієнта і не ламає валідатор (`<= +10 хв`).
- Маршрут — псевдовипадковий шлях навколо центру Львова (`49.8396, 24.0297`) з фінальним ударом.
- Симулятор править тими самими HTTP-викликами, що й прошивка (`main/backend_client.c`), тому тестує той самий контракт.

## 6. Що варто додати

1. Playwright-перевірка UI: залогінитись → побачити маркер удару.
2. Кілька симуляторів одночаас (навантажувальний тест `bulk_insert`).
3. Сценарій «бекенд відповідає 400/500» → перевірити, що записи лишаються в офлайн-буфері прошивки.