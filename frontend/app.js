// =====================================================================
// app.js — спільний JS для всіх сторінок Smart Parcel Tracker
// =====================================================================

// ---------- НАЛАШТУВАННЯ ----------
// Список пристроїв приходить з бекенду (GET /parcels). Клієнт може
// додати новий пристрій за Tracker ID + PIN (POST /parcels).

// Адреса бекенду задається в api.js через window.SPT_API_URL
// (за замовчуванням http://127.0.0.1:8000).
// Демо-даних більше немає: усі дані приходять з бекенду.
const DEMO_MODE = false;
// Межа удару (м/с²) — на графіку вона показана червоною лінією.
// Одиниця вимірювання скрізь у проєкті — м/с² (не g).
const SHOCK_LIMIT = 20;

// ---------- СТАН ПРИСТРОЮ ----------
// Трекер прокидається раз на 5 хв, ~60 с тримає Wi-Fi та знову йде в сон.
const WAKE_INTERVAL_MS = 5 * 60 * 1000;   // цикл пробуджень
const AWAKE_WINDOW_MS = 90 * 1000;        // свіжий запис => пристрій ще на зв'язку
const OFFLINE_AFTER_MS = 15 * 60 * 1000;  // давно немає записів => немає зв'язку

// ---------- ДРІБНІ УТИЛІТИ ----------
function escapeHtml(value) {
  return String(value == null ? "" : value).replace(/[&<>"']/g, ch => ({
    "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;"
  }[ch]));
}

async function copyToClipboard(text) {
  try {
    await navigator.clipboard.writeText(text);
    return true;
  } catch (e) {
    const area = document.createElement("textarea");
    area.value = text;
    area.setAttribute("readonly", "");
    area.style.position = "fixed";
    area.style.opacity = "0";
    document.body.appendChild(area);
    area.select();
    let ok = false;
    try { ok = document.execCommand("copy"); } catch (err) { ok = false; }
    document.body.removeChild(area);
    return ok;
  }
}


// ---------- ПОЯСНЕННЯ КОДІВ ДІАГНОСТИКИ ----------
// level: ok (зелений), warn (жовтий), err (червоний)
const DIAG_INFO = {
  bmp: { title: "BMP280", sub: "diag.bmp.sub", codes: {
    0:   ["ok",  "diag.bmp.0"],
    101: ["err", "diag.bmp.101"] } },
  mpu: { title: "MPU6050", sub: "diag.mpu.sub", codes: {
    0:   ["ok",  "diag.mpu.0"],
    201: ["err", "diag.mpu.201"] } },
  gps: { title: "NEO-6M GPS", sub: "diag.gps.sub", codes: {
    0:   ["ok",   "diag.gps.0"],
    301: ["warn", "diag.gps.301"],
    302: ["err",  "diag.gps.302"] } },
  spiffs: { title: "SPIFFS", sub: "diag.spiffs.sub", codes: {
    0:   ["ok",   "diag.spiffs.0"],
    402: ["warn", "diag.spiffs.402"] } }
};

const LEVEL_LABEL = { ok: t("common.ok"), warn: t("common.warning"), err: t("common.error") };

// Роль, логін і JWT надходять від бекенду (/auth/*) та зберігаються
// в localStorage. PIN перевіряє сервер — браузер його не знає.

// ---------- АВТОРИЗАЦІЯ ----------
// Вхід/реєстрація виконуються через SptApi (див. login.html та api.js).

function getUser() { return AuthStore.currentUser(); }
function getUserRole() { return "client"; }

// Якщо не увійшли (або сесія без токена) — повертаємо на сторінку входу
function requireLogin() {
  if (!AuthStore.isLoggedIn()) {
    location.replace("login.html");
    return false;
  }
  return true;
}

function logout() {
  AuthStore.clear();
  parcelsCache = null;
  location.replace("login.html");
}

// Спільне малювання маршруту (клієнт і адміністратор)
function drawRoute(mapObj, layerGroup, records, trackerId) {
  layerGroup.clearLayers();
  if (!records || !records.length) return;

  const points = records.map(r => [r.lat, r.lng]).filter(p =>
    Number.isFinite(p[0]) && Number.isFinite(p[1])
  );
  if (points.length) {
    L.polyline(points, { color: "#3f6a3a", weight: 4, opacity: .85 }).addTo(layerGroup);
  }

  const last = records[records.length - 1];
  if (Number.isFinite(last.lat) && Number.isFinite(last.lng)) {
    L.circleMarker([last.lat, last.lng], {
      radius: 10, color: "#f7efdc", weight: 3,
      fillColor: "#7a4e28", fillOpacity: 1
    }).addTo(layerGroup)
      .bindPopup("<b>" + escapeHtml(trackerId) + "</b><br>" + escapeHtml(last.speed + " " + t("map.speed")));
  }

  records.filter(r => r.shock).forEach(r => {
    if (!Number.isFinite(r.lat) || !Number.isFinite(r.lng)) return;
    L.circleMarker([r.lat, r.lng], {
      radius: 9, color: "#f7efdc", weight: 2,
      fillColor: "#ab3828", fillOpacity: 1
    }).addTo(layerGroup)
      .bindPopup(t("map.shock") + " " + escapeHtml(r.accel + " " + t("unit.ms2")) + "<br>" + escapeHtml(timeUTC(r.time) + " " + t("map.utc")));
  });

  if (points.length) mapObj.fitBounds(points, { padding: [40, 40] });
}

// Зведення по всіх трекерах для адмінського моніторингу.
// Один запит GET /admin/overview (без N+1): бекенд сам віддає останній
// запис, кількість ударів за 24 год, діагностику й налаштування тривог.
async function getAdminOverview() {
  const items = await SptApi.overview();
  if (!Array.isArray(items)) return [];

  return items.map(item => {
    const last = item.last_record || null;
    return {
      tracker: {
        id: item.tracker.id,
        pin: item.tracker.pin,
        owner: item.tracker.owner,
        createdAt: item.tracker.created_at,
        boundAt: item.tracker.bound_at
      },
      last: last,
      // Стан визначаємо за одним останнім записом — інтервал пробуджень
      // тоді береться типовий (5 хв), цього достатньо для моніторингу.
      state: getDeviceState(last ? [last] : []),
      shocks24h: Number(item.shocks_24h) || 0,
      diag: item.diagnostics || null,
      alertSettings: item.alert_settings || null,
      error: null
    };
  });
}

// ---------- МОЇ ПОСИЛКИ ----------
// Список завжди приходить з бекенду (GET /parcels). Тримаємо його в
// пам'яті, щоб синхронні місця (шапка, select) могли його читати.
let parcelsCache = null;

async function loadParcels() {
  // Список пристроїв, прив'язаних до поточного користувача.
  parcelsCache = await SptApi.listParcels();
  if (!Array.isArray(parcelsCache)) parcelsCache = [];
  return parcelsCache;
}

function getMyParcels() {
  return Array.isArray(parcelsCache) ? parcelsCache : [];
}

function activeParcelKey() {
  return "spt_active_" + (getUser() || "");
}

// Яка посилка зараз вибрана (якщо нічого не вибрано — перша зі списку)
function getActiveId() {
  const list = getMyParcels();
  const saved = localStorage.getItem(activeParcelKey());
  if (saved && list.some(p => p.id === saved)) return saved;
  return list.length ? list[0].id : "";
}

function setActiveId(id) { localStorage.setItem(activeParcelKey(), id); }

// ---------- ДАНІ ТРЕКЕРА ----------
// Усі HTTP-запити живуть у api.js (SptApi). Тут — лише кеш і обгортки.

// Усі записи трекера (від старого до нового).
// Короткий кеш, щоб сторінка та індикатор стану не робили два однакові запити.
let recordsCache = { id: null, at: 0, promise: null };

async function getRecords(id, force) {
  const now = Date.now();
  if (!force && recordsCache.id === id && recordsCache.promise && now - recordsCache.at < 2000) {
    return recordsCache.promise;
  }
  const promise = SptApi.getRecords(id, 1000);
  recordsCache = { id: id, at: now, promise: promise };
  promise.catch(() => {
    if (recordsCache.promise === promise) recordsCache = { id: null, at: 0, promise: null };
  });
  return promise;
}

// ---------- СТАН ПРИСТРОЮ: СПИТЬ / НА ЗВ'ЯЗКУ ----------
function timeAgo(ms) {
  const s = Math.round(ms / 1000);
  if (s < 60) return s + " " + t("time.ago.s");
  const m = Math.round(s / 60);
  if (m < 60) return m + " " + t("time.ago.min");
  const h = Math.round(m / 60);
  if (h < 24) return h + " " + t("time.ago.h");
  return Math.round(h / 24) + " " + t("time.ago.d");
}

function hhmm(ts) {
  return new Date(ts).toLocaleTimeString(localeCode(), { hour: "2-digit", minute: "2-digit" });
}

// Визначаємо стан за часом останнього запису:
// свіжий запис — ще на зв'язку; кілька хвилин тиші — пішов у сон; багато — немає зв'язку.
function getDeviceState(records) {
  if (!records || !records.length) {
    return { kind: "unknown", label: t("device.unknown.label"), hint: t("device.unknown.hint"), note: t("common.none") };
  }
  const times = records.map(r => Date.parse(r.time)).filter(t => isFinite(t)).sort((a, b) => a - b);
  if (!times.length) {
    return { kind: "unknown", label: t("device.unknown.label"), hint: t("device.noTime.hint"), note: t("common.none") };
  }
  const lastMs = times[times.length - 1];
  const age = Math.max(0, Date.now() - lastMs);

  // Реальний інтервал пробуджень беремо з самих записів (за замовчуванням 5 хв)
  const gaps = [];
  for (let i = Math.max(1, times.length - 10); i < times.length; i++) {
    const g = times[i] - times[i - 1];
    if (g > 30 * 1000 && g < 60 * 60 * 1000) gaps.push(g);
  }
  gaps.sort((a, b) => a - b);
  const interval = gaps.length ? gaps[Math.floor(gaps.length / 2)] : WAKE_INTERVAL_MS;
  const hint = t("monitor.lastRecord").toLowerCase() + " " + timeAgo(age);

  if (age <= AWAKE_WINDOW_MS) {
    return { kind: "awake", label: t("device.awake.label"), hint: hint, note: t("device.awake.note") };
  }
  if (age <= OFFLINE_AFTER_MS) {
    const next = lastMs + interval * Math.max(1, Math.ceil(age / interval));
    return { kind: "sleep", label: t("device.sleep.label"), hint: hint, note: t("device.sleep.note") + " " + hhmm(next) };
  }
  return { kind: "offline", label: t("device.offline.label"), hint: hint, note: t("device.offline.note") };
}

function renderDeviceStrip(st) {
  const box = document.getElementById("deviceState");
  if (!box) return;
  box.className = "device-strip device-strip--" + st.kind;
  document.getElementById("deviceStateLabel").textContent = st.label;
  document.getElementById("deviceStateHint").textContent = st.hint;
  document.getElementById("deviceStateNote").textContent = st.note || "";
  box.title = st.label + " — " + st.hint + "\n" + t("device.stateHint");
}

function updateDeviceState(records) {
  renderDeviceStrip(getDeviceState(records));
}

let deviceStateSeq = 0;

async function refreshDeviceState(force) {
  const id = getActiveId();
  const seq = ++deviceStateSeq;

  if (!id) {
    renderDeviceStrip({
      kind: "unknown", label: t("device.unknown.label"),
      hint: t("device.unknown.hint"), note: t("common.none")
    });
    return;
  }

  try {
    const records = await getRecords(id, force);
    if (seq !== deviceStateSeq) return;   // користувач уже перемкнув посилку
    updateDeviceState(records);
  } catch (e) {
    if (seq !== deviceStateSeq) return;
    renderDeviceStrip({
      kind: "offline", label: t("device.offline.label"),
      hint: t("device.api.hint"), note: t("device.api.note")
    });
  }
}

// Коди діагностики: { bmp, mpu, gps, spiffs }
async function getDiagnostics(id) { return SptApi.getDiagnostics(id); }

// Тест пристрою: type = "ping" | "sensors" | "simulate". Повертає масив рядків для логу
async function runTest(id, type) {
  const r = await SptApi.runTest(id, type);
  return (r && Array.isArray(r.log)) ? r.log : [];
}

// ---------- ШАПКА САЙТУ (спільна для 3 сторінок) ----------
// page — назва поточної сторінки, щоб підсвітити пункт меню
function renderHeader(page) {
  // Сайт для одного трекера: адмін-інтерфейс приховано.
  const isAdmin = false;
  const user = getUser() || "";

  const links = isAdmin
    ? [["dashboard.html#admin", t("nav.registry")], ["dashboard.html#monitor", t("nav.monitoring")], ["dashboard.html#map", t("nav.map")], ["telemetry.html", t("nav.telemetry")], ["diagnostics.html", t("nav.diagnostics")]]
    : [["dashboard.html", t("nav.map")], ["telemetry.html", t("nav.telemetry")], ["diagnostics.html", t("nav.diagnostics")]];

  const menu = links.map(l => {
    let active = false;
    if (isAdmin) {
      if (l[0] === "dashboard.html#admin") active = page === "dashboard.html" && (location.hash === "#admin" || !location.hash);
      else active = l[0] === page;
    } else {
      active = l[0] === page;
    }
    return `<a href="${l[0]}" class="nav-link${active ? " is-active" : ""}">${l[1]}</a>`;
  }).join("");

  const logo = `<svg viewBox="0 0 64 64" aria-hidden="true">
      <path d="M8 20.5 32 8l24 12.5v25L32 58 8 45.5z" fill="#e8d3aa" stroke="#2f1e0f" stroke-width="2.4" stroke-linejoin="round"/>
      <path d="M8 20.5 32 33l24-12.5M32 33v25" fill="none" stroke="#2f1e0f" stroke-width="2.4" stroke-linejoin="round"/>
      <path d="M8 20.5 32 33v25L8 45.5z" fill="rgba(120,80,40,.10)"/>
      <path d="M14 37h10M14 43h7" stroke="#2f1e0f" stroke-width="2.4" stroke-linecap="round" opacity=".55"/>
      <rect x="41" y="41" width="9" height="8" rx="1" fill="none" stroke="#ab3828" stroke-width="2"/>
      <path d="M45.5 37.5v13M41 41l4.5-4 4.5 4" fill="none" stroke="#ab3828" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
    </svg>`;

  document.getElementById("header").innerHTML = `
    <header class="site-header">
      <div class="site-header-inner">
        <div class="lang-switch lang-switch--header" role="group" aria-label="${t("lang.switch")}">
          ${langSwitchButtons()}
        </div>
        <a class="brand" href="${isAdmin ? "dashboard.html#admin" : "dashboard.html"}">
          ${logo}
          <span class="brand-text"><b>Smart Parcel</b><span>${t("brand.subtitle")}</span></span>
        </a>
        <nav class="nav">${menu}</nav>
        <div class="head-controls">
          <span class="role-badge role-badge--${isAdmin ? "admin" : "client"}"
                title="${t("header.role")}: ${isAdmin ? t("role.admin") : t("role.client")}${user ? " · " + escapeHtml(user) : ""}">
            ${isAdmin ? t("role.admin") : t("role.client")}
          </span>
          <label class="picker">
            <span>${isAdmin ? t("header.tracker") : t("header.parcel")}</span>
            <select id="parcelSelect"></select>
          </label>
          ${""}
          <button id="logoutBtn" class="btn btn--small btn--header-ghost" type="button">${t("common.logout")}</button>
        </div>
      </div>
    </header>

    <div class="device-strip device-strip--unknown" id="deviceState" title="${t("device.title")}">
      <span class="device-strip__dot" aria-hidden="true"></span>
      <b id="deviceStateLabel">${t("device.title")}</b>
      <span class="device-strip__hint" id="deviceStateHint">${t("common.loading")}</span>
      <span class="device-strip__note" id="deviceStateNote">—</span>
    </div>

    `;

  document.getElementById("logoutBtn").onclick = logout;
  document.querySelectorAll(".lang-btn").forEach(btn => {
    btn.onclick = () => setLang(btn.dataset.lang);
  });

  window.__currentPage = page;
  highlightNav();
  applyTranslations();


  fillSelect();

  // Перемикання між пристроями клієнта.
  const parcelSelect = document.getElementById("parcelSelect");
  if (parcelSelect) {
    parcelSelect.onchange = (e) => {
      setActiveId(e.target.value);
      notifyChange();
    };
  }
}

// Підсвітка активного пункту меню (враховує hash для адміністратора)
function highlightNav() {
  const page = window.__currentPage || (location.pathname.split("/").pop() || "dashboard.html");
  document.querySelectorAll(".nav .nav-link").forEach(link => {
    const href = link.getAttribute("href") || "";
    let active = false;
    if (href.indexOf("#") >= 0) {
      const parts = href.split("#");
      const p = parts[0];
      const h = "#" + parts[1];
      active = (p === page && location.hash === h);
    } else {
      active = (href === page && !location.hash);
    }
    link.classList.toggle("is-active", active);
  });
}

// Заповнюємо випадаючий список посилок
function fillSelect() {
  const list = getMyParcels();
  const active = getActiveId();
  const sel = document.getElementById("parcelSelect");
  if (!sel) return;
  sel.innerHTML = list.length
    ? list.map(p => {
        return `<option value="${escapeHtml(p.id)}" ${p.id === active ? "selected" : ""}>${escapeHtml(p.name)} (${escapeHtml(p.id)})</option>`;
      }).join("")
    : `<option>${t("header.noParcels")}</option>`;
}

// Повідомляємо сторінку, що вибрана інша посилка (сторінка сама визначає onParcelChange)
function notifyChange() {
  if (typeof onParcelChange === "function") onParcelChange(getActiveId());
  if (typeof renderParcelList === "function") renderParcelList();
  refreshDeviceState();
  applyTranslations();
}

// Запуск сторінки: перевірка входу, завантаження посилок, шапка, дані
async function initPage(page) {
  if (!requireLogin()) return;

  try {
    await loadParcels();
  } catch (e) {
    parcelsCache = Array.isArray(parcelsCache) ? parcelsCache : [];
    console.error("Не вдалося завантажити список посилок:", e);
    if (e.status === 401) return; // сесія прострочена — api.js уже відправив на login
  }

  renderHeader(page);
  notifyChange();
  applyTranslations();
}

// Допоміжне: дата і час UTC з ISO-рядка бекенду
function dateUTC(iso) {
  const d = new Date(iso);
  return isFinite(d.getTime()) ? d.toISOString().slice(0, 10) : "—";
}

function timeUTC(iso) {
  const d = new Date(iso);
  return isFinite(d.getTime()) ? d.toISOString().slice(11, 19) : "—";
}

// Число з одиницею або «—», якщо датчик нічого не прислав (null)
function fmtNum(value, unit, digits) {
  if (value === null || value === undefined || value === "") return "—";
  const n = Number(value);
  if (!Number.isFinite(n)) return "—";
  const text = digits === undefined ? String(n) : n.toFixed(digits);
  return unit ? text + " " + unit : text;
}

function fmtCoord(value) {
  const n = Number(value);
  return Number.isFinite(n) ? n.toFixed(5) : "—";
}
