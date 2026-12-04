# Frontend — Smart Parcel Tracker

Браузерний інтерфейс системи: static site без build-step (чистий HTML/CSS/JS).

## Файли

| Файл | Призначення |
|---|---|
| `index.html` | редірект на `login.html` |
| `login.html` | вхід / реєстрація користувача |
| `dashboard.html` | список посилок, карта, адмін-моніторинг |
| `telemetry.html` | графіки телеметрії |
| `diagnostics.html` | діагностика модулів трекера |
| `api.js` | REST-клієнт: `SptApi`, `AuthStore`, `ApiError`, мапінг помилок |
| `app.js` | спільний UI-JS: кеш посилок/записів, рендер маршруту, Leaflet |
| `i18n.js` | переклади (`t()`, `applyTranslations()`) |
| `style.css` | єдина тема |

## Запуск

**Варіант 1 — через бекенд (рекомендовано).** FastAPI монтує цю папку як static:

```powershell
cd ..\backend
docker compose up --build
# http://localhost:8000/login.html
```

**Варіант 2 — окремий сервер для розробки:**

```powershell
npx serve .                 # або Live Server у VS Code (порт 5500)
```

Потім у `api.js` задайте адресу бекенду **перед** підключенням файлу:

```html
<script>window.SPT_API_URL = "http://localhost:8000";</script>
<script src="api.js?v=30"></script>
```

## Авторизація

- JWT зберігається в `localStorage` (`spt_token`).
- Роль (`client`/`admin`) приходить з бекенду, усі перевірки прав — на сервері.
- 401 з помилками токена автоматично чистить сесію і повертає на `login.html`.

## Нотатки

- Жодних залежностей і `package.json` — все працює з CDN/браузера.
- Мапа використовує Leaflet (підключається у `dashboard.html`).
- Щоб не ламати кеш при змінах — додавайте `?v=N` до `<script src="...">`.