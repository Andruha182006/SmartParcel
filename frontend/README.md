# Frontend — Smart Parcel Tracker

Browser interface for the system: a static site with no build step (pure HTML/CSS/JS).

## Files

| File | Purpose |
|---|---|
| `index.html` | Redirects to `login.html` |
| `login.html` | User login / registration |
| `dashboard.html` | Parcel list, map, and administrator monitoring |
| `telemetry.html` | Telemetry charts |
| `diagnostics.html` | Tracker module diagnostics |
| `api.js` | REST client: `SptApi`, `AuthStore`, `ApiError`, error mapping |
| `app.js` | Shared UI logic: parcel/record caching, route rendering, Leaflet integration |
| `i18n.js` | Translations (`t()`, `applyTranslations()`) |
| `style.css` | Unified theme stylesheet |

## Running

**Option 1 — via Backend (recommended).** FastAPI mounts this directory as static files:

```powershell
cd ..\backend
docker compose up --build
# http://localhost:8000/login.html
```

**Option 2 — standalone development server:**

```powershell
npx serve .                 # or Live Server in VS Code (port 5500)
```

Then set the backend URL **before** importing `api.js`:

```html
<script>window.SPT_API_URL = "http://localhost:8000";</script>
<script src="api.js?v=30"></script>
```

## Authentication

- JWT is stored in `localStorage` (`spt_token`).
- The user role (`client`/`admin`) is provided by the backend; all permission checks are enforced server-side.
- A `401` response with token errors automatically clears the session and redirects to `login.html`.

## Notes

- Zero external dependencies or `package.json` — everything runs directly in the browser or via CDN.
- The map uses Leaflet (imported in `dashboard.html`).
- To bust browser cache when making changes, increment `?v=N` in `<script src="...">`.
