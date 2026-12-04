// =====================================================================
// api.js — клієнт REST API бекенду Smart Parcel Tracker (FastAPI)
// ---------------------------------------------------------------------
// Уся робота з сервером зібрана тут. Сторінки та app.js викликають
// SptApi.* і не знають, як саме влаштовані HTTP-запити.
//
// Адреса бекенду: window.SPT_API_URL (задається перед підключенням
// цього файлу) або http://localhost:8000 за замовчуванням.
//
// Сесія: JWT зберігається в localStorage (spt_token), логін і роль —
// у currentUser / userRole (сумісність зі старими сторінками).
// =====================================================================
(function () {
  "use strict";

  const configuredBase = (typeof window !== "undefined" && typeof window.SPT_API_URL === "string")
    ? window.SPT_API_URL
    : ((typeof window !== "undefined" && window.SPT_API_BASE) || (location.port === "5500" ? "http://127.0.0.1:8000" : ""));
  // Порожній рядок = той самий origin, що й фронтенд (відносні URL).
  const API_BASE = String(configuredBase).replace(/\/+$/, "");

  const KEYS = {
    token: "spt_token",
    login: "currentUser",
    legacyLogin: "spt_user",
    role: "userRole"
  };

  // Повідомлення бекенду (англійською) -> ключі перекладу
  const DETAIL_KEYS = {
    "Not authenticated": "err.notAuthenticated",
    "Invalid token": "err.sessionExpired",
    "Invalid or expired token": "err.sessionExpired",
    "User no longer exists": "err.sessionExpired",
    "Invalid login or password": "err.invalidCredentials",
    "User already exists": "err.userExists",
    "Tracker already exists": "err.trackerExists",
    "Tracker not found": "err.trackerNotFound",
    "Tracker is bound to a client; unbind it first": "err.trackerConnected",
    "Only clients can bind trackers": "err.clientsOnly",
    "Invalid tracker ID or PIN": "err.invalidIdPin",
    "Tracker is already connected to another account": "err.alreadyConnected",
    "Simulation is disabled": "err.simulationDisabled",
    "Invalid device credentials": "err.notAuthenticated",
    "Admin only": "err.adminOnly",
    "Clients only": "err.clientsOnly",
    "Not found": "err.notFound",
    "Conflict": "err.conflict",
    "Forbidden": "err.forbidden",
    "Bad request": "err.badRequest",
    "Too many attempts, try again later": "err.tooManyAttempts"
  };

  // 401, які означають саме проблему з токеном (а не, наприклад, хибний PIN)
  const TOKEN_ERRORS = new Set([
    "Not authenticated",
    "Invalid token",
    "Invalid or expired token",
    "User no longer exists"
  ]);

  const STATUS_KEYS = {
    400: "err.badRequest",
    401: "err.unauthorized",
    403: "err.forbidden",
    404: "err.notFound",
    409: "err.conflict",
    422: "err.validation"
  };

  class ApiError extends Error {
    constructor(status, message, payload) {
      super(message);
      this.name = "ApiError";
      this.status = status;
      this.payload = payload || null;
    }
  }

  function normalizeId(id) {
    return String(id == null ? "" : id).trim().toUpperCase();
  }

  function localizeDetail(detail) {
    if (typeof detail !== "string") return "";
    const key = DETAIL_KEYS[detail];
    return key ? t(key) : detail;
  }

  function describeError(status, payload) {
    const detail = payload && payload.detail;
    if (typeof detail === "string" && detail) return localizeDetail(detail);
    if (Array.isArray(detail) && detail.length) {
      return detail.map(item => {
        const loc = Array.isArray(item.loc) ? item.loc[item.loc.length - 1] : "";
        const msg = item.msg || t("err.validation");
        return loc ? loc + ": " + msg : msg;
      }).join("; ");
    }
    const key = STATUS_KEYS[status];
    return key ? t(key) : t("err.server", { code: status });
  }

  // ---------- СЕСІЯ ----------
  const AuthStore = {
    token() {
      return localStorage.getItem(KEYS.token);
    },
    currentUser() {
      return localStorage.getItem(KEYS.login) || localStorage.getItem(KEYS.legacyLogin) || null;
    },
    role() {
      return localStorage.getItem(KEYS.role) || "client";
    },
    isAdmin() {
      return this.role() === "admin";
    },
    isLoggedIn() {
      return !!this.token() && !!this.currentUser();
    },
    setSession(login, role, token) {
      localStorage.setItem(KEYS.login, login);
      localStorage.setItem(KEYS.legacyLogin, login);
      localStorage.setItem(KEYS.role, role === "admin" ? "admin" : "client");
      if (token) localStorage.setItem(KEYS.token, token);
    },
    clear() {
      Object.keys(KEYS).forEach(name => localStorage.removeItem(KEYS[name]));
    }
  };

  // ---------- НИЗЬКОРІВНЕВИЙ ЗАПИТ ----------
  async function request(path, options) {
    const opts = options || {};
    const method = opts.method || "GET";
    const useAuth = opts.auth !== false;

    const headers = { Accept: "application/json" };
    if (opts.body !== undefined) headers["Content-Type"] = "application/json";
    const token = AuthStore.token();
    if (useAuth && token) headers.Authorization = "Bearer " + token;
    if (opts.headers) Object.assign(headers, opts.headers);

    let response;
    try {
      response = await fetch(API_BASE + path, {
        method: method,
        headers: headers,
        body: opts.body === undefined ? undefined : JSON.stringify(opts.body)
      });
    } catch (e) {
      throw new ApiError(0, t("err.network"), null);
    }

    const text = await response.text();
    let payload = null;
    if (text) {
      try {
        payload = JSON.parse(text);
      } catch (e) {
        payload = text;
      }
    }

    if (!response.ok) {
      const rawDetail = payload && typeof payload === "object" ? payload.detail : null;
      if (response.status === 401 && useAuth && TOKEN_ERRORS.has(rawDetail)) {
        AuthStore.clear();
        if (!/login\.html$/i.test(location.pathname)) location.replace("login.html");
      }
      throw new ApiError(response.status, describeError(response.status, payload), payload);
    }

    return payload; // 204 -> null
  }

  const pathId = id => encodeURIComponent(normalizeId(id));

  // ---------- ПУБЛІЧНИЙ API ----------
  const SptApi = {
    API_BASE: API_BASE,
    normalizeId: normalizeId,
    request: request,

    // --- авторизація ---
    login(login, password) {
      return request("/auth/login", { method: "POST", auth: false, body: { login: login, password: password } });
    },
    register(login, password) {
      return request("/auth/register", { method: "POST", auth: false, body: { login: login, password: password } });
    },

    // --- пристрої клієнта ---
    listParcels() {
      return request("/parcels");
    },
    bindParcel(trackerId, pin, name) {
      const body = {
        tracker_id: normalizeId(trackerId),
        pin: String(pin == null ? "" : pin).trim()
      };
      const label = String(name == null ? "" : name).trim();
      if (label) body.name = label;
      return request("/parcels", { method: "POST", body: body });
    },

    // --- телеметрія / діагностика ---
    getRecords(id, limit) {
      const query = limit ? "?limit=" + encodeURIComponent(limit) : "";
      return request("/parcels/" + pathId(id) + "/records" + query);
    },
    getDiagnostics(id) {
      return request("/parcels/" + pathId(id) + "/diagnostics");
    },
    runTest(id, type) {
      return request("/parcels/" + pathId(id) + "/test", { method: "POST", body: { type: type } });
    },

    // --- реєстр (адмін) ---
    listTrackers() {
      return request("/admin/trackers");
    },
    createTracker(id, pin) {
      return request("/admin/trackers", {
        method: "POST",
        body: { id: normalizeId(id), pin: String(pin == null ? "" : pin).trim() }
      });
    },
    deleteTracker(id) {
      return request("/admin/trackers/" + pathId(id), { method: "DELETE" });
    },
    forceUnbind(id) {
      return request("/admin/trackers/" + pathId(id) + "/unbind", { method: "POST" });
    },
    rotateDeviceToken(id) {
      return request("/admin/trackers/" + pathId(id) + "/device-token", { method: "POST" });
    },
    overview() {
      return request("/admin/overview");
    }
  };

  // Глобальні точки доступу для app.js та inline-скриптів сторінок
  window.SptHttp = { request: request, API_BASE: API_BASE, ApiError: ApiError };
  window.AuthStore = AuthStore;
  window.SptApi = SptApi;
})();
