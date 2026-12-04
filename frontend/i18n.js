// i18n.js — проста система перекладу інтерфейсу Smart Parcel Tracker
// Підтримувані мови: uk (за замовчуванням), en.
// Додати третю мову можна, просто додавши новий словник у I18N.

const I18N = {
  uk: {
    "app.title": "Smart Parcel Tracker",
    "page.index.title": "Smart Parcel — Вхід",
    "index.redirect": "Перенаправлення на <a href=\"login.html\">сторінку входу</a>…",
    "page.login.title": "Smart Parcel — Вхід",
    "page.dashboard.title": "Smart Parcel Tracker — Карта",
    "page.telemetry.title": "Smart Parcel Tracker — Телеметрія",
    "page.diagnostics.title": "Smart Parcel — Діагностика",
    "admin.eyebrow": "Адміністрування",
    "admin.subtitle.full": "Створюйте трекери, копіюйте ID/PIN та керуйте прив'язкою клієнтів.",
    "monitor.title": "Стан усіх трекерів",
    "monitor.subtitle.full": "Онлайн-огляд усіх пристроїв і датчиків.",
    "map.admin.title": "Маршрути всіх трекерів",
    "map.admin.subtitle": "Останні позиції всіх пристроїв і маршрут вибраного трекера.",
    "dashboard.parcels.title": "Мої посилки",
    "dashboard.map.title": "Маршрут посилки",
    "dashboard.cta": "Детальна інформація та графіки",
    "device.add": "+ Додати пристрій",
    "device.modal.title": "Додати пристрій",
    "device.modal.muted": "ID + PIN",
    "device.modal.id": "Tracker ID",
    "device.modal.pin": "PIN-код",
    "device.modal.name": "Назва (необов'язково)",
    "device.modal.name.placeholder": "Наприклад, посилка додому",
    "device.modal.hint": "Введіть Tracker ID і PIN, які видав адміністратор. Пристрій прив'яжеться до вашого акаунта.",
    "device.modal.error.required": "Введіть Tracker ID і PIN",
    "device.modal.error.format": "Tracker ID — мінімум 3 символи, PIN — 4 цифри.",
    "admin.modal.title": "Новий трекер",
    "admin.modal.muted": "admin",
    "telemetry.env.label": "env",
    "admin.modal.pin": "PIN-код",
    "admin.modal.generate": "Згенерувати",
    "admin.modal.hint": "Передайте клієнту Tracker ID та PIN. Після прив'язки трекер стане недоступним для інших клієнтів.",
    "admin.modal.cancel": "Скасувати",
    "admin.modal.create": "Створити",
    "monitor.filter": "фільтр",
    "monitor.table.title": "Стан трекерів",
    "monitor.loading": "Завантаження…",
    "map.legend.awake": "На зв'язку",
    "map.legend.sleep": "У сні",
    "map.legend.offline": "Немає зв'язку",
    "map.legend.unknown": "Немає даних",
    "brand.subtitle": "трекер посилки",
    "login.brand.subtitle": "трекер посилки · esp32",
    "login.stamp": "Крихке",
    "diagnostics.test.title": "Тестування пристрою",
    "diagnostics.test.muted": "ping · sensors · simulate",
    "diagnostics.test.ping": "Перевірити зв'язок",
    "diagnostics.test.sensors": "Опитати датчики",
    "diagnostics.test.simulate": "Симулювати помилку / удар",
    "diagnostics.log.title": "журнал тестів",
    "diagnostics.log.initial": "Результати тестів з'являться тут...",
    "common.client": "Клієнт",
    "common.admin": "Адміністратор",
    "common.logout": "Вийти",
    "common.pcs": "шт.",
    "common.none": "—",
    "common.ok": "OK",
    "common.warning": "WARNING",
    "common.error": "ERROR",
    "common.loading": "Завантаження…",
    "common.copy": "Скопіювати",
    "common.details": "Деталі",
    "common.map": "Карта",
    "common.records": "Записів",
    "common.noData": "Немає даних",
    "common.parcel": "посилка",
    "common.tracker": "трекер",

    "nav.registry": "Реєстр",
    "nav.monitoring": "Моніторинг",
    "nav.map": "Карта",
    "nav.telemetry": "Телеметрія",
    "nav.diagnostics": "Діагностика",

    "login.title": "Smart Parcel — Вхід",
    "login.stamp.sub": "fragile",
    "login.panel.title": "Вхід до трекера",
    "login.panel.muted": "secure label",
    "login.role.label": "Режим входу",
    "login.role.client": "Вхід для клієнта",
    "login.role.admin": "Вхід для адміністратора",
    "login.tab.login": "Увійти",
    "login.tab.register": "Зареєструватися",
    "login.field.login": "Логін",
    "login.field.password": "Пароль",
    "login.placeholder.login": "Ваш логін",
    "login.placeholder.password": "••••••••",
    "login.submit.login": "Увійти",
    "login.submit.register": "Зареєструватися",
    "login.submit.admin": "Увійти як адміністратор",
    "login.error.empty": "Введіть логін і пароль",
    "login.hint.demoClient": "Демо-клієнт: будь-який логін і пароль. Приклад трекера: <code>PARCEL-001</code>, PIN <code>1111</code>.",
    "login.hint.demoAdmin": "Демо-адміністратор: <code>admin</code> / <code>admin123</code>. Керування трекерами — у розділі «Усі трекери».",
    "login.hint.neutral": "Використовуйте облікові дані, видані системою.",
    "login.barcode": "SMART PARCEL TRACKER",

    "role.client": "Клієнт",
    "role.admin": "Адміністратор",

    "device.awake.label": "Трекер на зв'язку",
    "device.awake.note": "Wi-Fi-вікно ~60 с",
    "device.sleep.label": "Трекер спить",
    "device.sleep.note": "прокидається раз на 5 хв",
    "device.offline.label": "Немає зв'язку",
    "device.offline.note": "перевірте живлення",
    "device.unknown.label": "Немає даних",
    "device.unknown.hint": "записів телеметрії ще немає",
    "device.noTime.hint": "не вдалося прочитати час записів",
    "device.api.hint": "не вдалося отримати записи",
    "device.api.note": "перевірте бекенд",
    "device.title": "Стан трекера",
    "device.stateHint": "Стан визначається за часом останнього запису телеметрії.",
    "header.role": "Роль",
    "lang.switch": "Мова інтерфейсу",
    "lang.uk": "Українська",
    "lang.en": "Англійська",

    "header.parcel": "посилка",
    "header.tracker": "трекер",
    "header.add": "+ Додати",
    "header.unbind": "Відв'язати",
    "header.noParcels": "Немає посилок",

    "modal.parcel.title": "Нова посилка",
    "modal.parcel.tracker": "tracker",
    "modal.parcel.name": "Назва посилки",
    "modal.parcel.name.placeholder": "Наприклад, подарунок",
    "modal.parcel.id": "ID трекера",
    "modal.parcel.pin": "PIN-код",
    "modal.parcel.hint": "ID та PIN видає адміністратор. Трекер можна прив'язати лише до одного клієнта.",
    "modal.cancel": "Скасувати",
    "modal.save": "Додати",
    "modal.error.noParcel": "Немає посилки для відв'язування",

    "dashboard.map.muted": "openstreetmap",
    "dashboard.noParcels": "У вас ще немає пристроїв. Натисніть «+ Додати пристрій» і введіть Tracker ID та PIN.",
    "dashboard.noTelemetry": "Для цієї посилки ще немає записів телеметрії.",
    "dashboard.parcel.empty": "У вас ще немає пристроїв. Натисніть «+ Додати пристрій» і введіть Tracker ID та PIN.",
    "dashboard.parcel.ok": "OK",

    "admin.title": "Усі трекери",
    "admin.subtitle": "Створюйте трекери, копіюйте ID/PIN та керуйте прив'язкою клієнтів.",
    "admin.add": "+ Додати трекер",
    "admin.total": "Усього",
    "admin.free": "Вільних",
    "admin.connected": "Підключених",
    "admin.registry.title": "Реєстр трекерів",
    "admin.tracker.id": "Tracker ID",
    "admin.tracker.pin": "PIN-код",
    "admin.tracker.status": "Статус",
    "admin.tracker.client": "Клієнт",
    "admin.tracker.actions": "Дії",
    "admin.status.free": "Вільний",
    "admin.status.connected": "Підключений",
    "admin.delete": "Видалити",
    "admin.unbind": "Відв'язати",
    "admin.empty": "Реєстр порожній. Натисніть «+ Додати трекер».",
    "admin.modal.admin": "admin",
    "admin.modal.id": "Tracker ID",
    "admin.confirm.delete": "Видалити трекер",
    "admin.confirm.unbind": "Примусово відв'язати",
    "admin.confirm.unbind.suffix": "Посилка зникне з кабінету клієнта.",
    "admin.confirm.rotate": "Згенерувати новий токен для",
    "admin.confirm.rotate.suffix": "Старий токен одразу перестане працювати.",
    "admin.token.title": "Токен пристрою",
    "admin.token.button": "Токен",
    "admin.token.hint": "Вставте цей токен у прошивку ESP32 як заголовок X-Device-Token (разом із X-Tracker-Id).",
    "admin.token.warning": "Скопіюйте токен зараз: на сервері зберігається лише його хеш, повторно токен не покажеться.",
    "admin.modal.close": "Закрити",
    "admin.provision.title": "Новий трекер створено",
    "admin.provision.hint": "Введіть ID і PIN у пристрій при першому запуску — він сам отримає токен і збереже його.",
    "admin.provision.warning": "Токен більше не показується. Якщо пристрій втратить токен — натисніть «Токен», щоб згенерувати новий (старий перестане працювати).",

    "monitor.subtitle": "Онлайн-огляд усіх пристроїв і датчиків.",
    "monitor.refresh": "Оновити",
    "monitor.awake": "На зв'язку",
    "monitor.sleep": "У сні",
    "monitor.offline": "Немає зв'язку",
    "monitor.problems": "З проблемами",
    "monitor.filter.all": "Усі",
    "monitor.filter.problems": "Лише з проблемами",
    "monitor.filter.awake": "Лише на зв'язку",
    "monitor.filter.offline": "Лише офлайн",
    "monitor.error": "Не вдалося завантажити моніторинг:",
    "monitor.empty": "Немає трекерів для відображення.",
    "monitor.status": "Стан",
    "monitor.lastRecord": "Останній запис",
    "monitor.shocks24": "Удари за 24 год",
    "monitor.sensors": "Датчики",
    "monitor.map": "Карта",
    "monitor.details": "Деталі",

    "map.admin.showRoute": "Показати маршрут",

    "telemetry.title": "Smart Parcel Tracker — Телеметрія",
    "telemetry.message.add": "Додайте посилку, щоб побачити дані.",
    "telemetry.message.noRecords": "Для цієї посилки ще немає записів телеметрії.",
    "telemetry.message.error": "Не вдалося отримати телеметрію:",
    "telemetry.env.title": "Температура та тиск",
    "telemetry.accel.title": "Прискорення та удари",
    "telemetry.imu.unit": "imu · м/с²",
    "unit.ms2": "м/с²",
    "unit.kmh": "км/год",
    "telemetry.card.coords": "Координати",
    "telemetry.card.speed": "Швидкість",
    "telemetry.card.shock": "Сила удару",
    "telemetry.card.shock.hit": "(удар!)",
    "telemetry.card.tilt": "Нахил (Pitch / Roll)",
    "telemetry.card.temp": "Температура",
    "telemetry.card.pressure": "Тиск",
    "telemetry.card.time": "Час UTC",
    "telemetry.card.date": "Дата",
    "telemetry.card.boots": "Кількість пробуджень",
    "telemetry.chart.env.title.temp": "Температура, °C",
    "telemetry.chart.env.title.pressure": "Тиск, hPa",
    "telemetry.chart.accel.title": "Прискорення, м/с²",
    "telemetry.chart.shockLimit": "Межа удару",
    "telemetry.table.title": "Усі записи",
    "telemetry.table.date": "Дата",
    "telemetry.table.time": "Час UTC",
    "telemetry.table.coords": "Координати",
    "telemetry.table.speed": "км/год",
    "telemetry.table.shock": "Удар, м/с²",
    "telemetry.table.temp": "°C",
    "telemetry.table.pressure": "hPa",
    "telemetry.records.count": "Записів:",

    "diagnostics.title": "Smart Parcel — Діагностика",
    "diagnostics.message.add": "Додайте посилку, щоб побачити діагностику.",
    "diagnostics.message.error": "Не вдалося отримати діагностику:",
    "diagnostics.log.noParcel": "Спочатку додайте посилку.",
    "diagnostics.log.start": "Запуск тесту",
    "diagnostics.log.error": "Помилка:",
    "diagnostics.log.shock": "Симуляція удару 31.5 м/с² виконана.",
    "diagnostics.log.shock.added": "Новий запис додано.",
    "diagnostics.log.link": "Зв'язок з",
    "diagnostics.log.link.ok": "ОК",
    "diagnostics.log.link.ms": "42 мс",

    "diag.bmp.title": "BMP280",
    "diag.bmp.sub": "Температура / тиск",
    "diag.mpu.title": "MPU6050",
    "diag.mpu.sub": "Удари / нахил",
    "diag.gps.title": "NEO-6M GPS",
    "diag.gps.sub": "Координати",
    "diag.spiffs.title": "SPIFFS",
    "diag.spiffs.sub": "Пам'ять",
    "diag.code": "код",
    "diag.unknown": "Невідомий код помилки",
    "diag.bmp.0": "ОК — датчик працює",
    "diag.bmp.101": "Датчик не відповідає, перевірте дроти",
    "diag.mpu.0": "ОК — датчик працює",
    "diag.mpu.201": "Датчик не знайдено, удари не фіксуються",
    "diag.gps.0": "ОК — координати отримуємо",
    "diag.gps.301": "Шукає супутники",
    "diag.gps.302": "Немає сигналу від модуля",
    "diag.spiffs.0": "ОК — пам'ять у нормі",
    "diag.spiffs.402": "Пам'ять майже заповнена",

    "err.server": "Помилка сервера (код {code})",
    "err.trackerNotFound": "Трекер не знайдено",
    "err.invalidIdPin": "Невірний ID трекера або PIN",
    "err.invalidAdmin": "Невірний логін або пароль адміністратора",
    "err.adminServerOnly": "Адмін-вхід доступний лише через сервер",
    "err.idFormat": "ID трекера: 3–20 символів, лише A–Z, 0–9 та дефіс",
    "err.pinFormat": "PIN-код має містити рівно 4 цифри",
    "err.trackerExists": "Трекер з таким ID вже існує",
    "err.trackerConnected": "Трекер підключений до клієнта. Спочатку відв'яжіть його.",
    "err.trackerNotFound2": "Трекер з таким ID не знайдено. Зверніться до адміністратора.",
    "err.wrongPin": "Невірний PIN-код трекера",
    "err.alreadyConnected": "Цей трекер уже підключений до іншого клієнта",
    "err.alreadyInList": "Ця посилка вже у списку",
    "err.noParcelUnbind": "Немає посилки для відв'язування",
    "err.addParcel": "Не вдалося отримати телеметрію:",
    "err.diag": "Не вдалося отримати діагностику:",
    "err.monitor": "Не вдалося завантажити моніторинг:",
    "err.network": "Немає зв'язку з сервером. Перевірте, чи запущений бекенд, і чи правильна адреса API.",
    "err.badRequest": "Некоректний запит.",
    "err.unauthorized": "Потрібна авторизація.",
    "err.forbidden": "Недостатньо прав.",
    "err.notFound": "Не знайдено.",
    "err.conflict": "Конфлікт даних.",
    "err.validation": "Некоректні дані запиту.",
    "err.sessionExpired": "Сесія завершилася. Увійдіть знову.",
    "err.notAuthenticated": "Потрібно увійти в систему.",
    "err.invalidCredentials": "Невірний логін або пароль.",
    "err.userExists": "Користувач з таким логіном уже існує.",
    "err.userGone": "Користувача більше не існує.",
    "err.loginShort": "Логін має містити щонайменше 3 символи.",
    "err.passwordShort": "Пароль має містити щонайменше 6 символів.",
    "err.clientsOnly": "Ця дія доступна лише клієнту.",
    "err.adminOnly": "Ця дія доступна лише адміністратору.",
    "err.simulationDisabled": "Симуляція вимкнена на сервері (ENABLE_SIMULATION=false).",
    "err.tooManyAttempts": "Забагато спроб. Спробуйте пізніше.",

    "time.s": "с",
    "time.min": "хв",
    "time.h": "год",
    "time.d": "дн",
    "time.ago.s": "с тому",
    "time.ago.min": "хв тому",
    "time.ago.h": "год тому",
    "time.ago.d": "дн тому",


    "map.shock": "Удар:",
    "map.speed": "км/год",
    "map.utc": "UTC",

  },
  en: {
    "app.title": "Smart Parcel Tracker",
    "page.index.title": "Smart Parcel — Sign in",
    "index.redirect": "Redirecting to the <a href=\"login.html\">sign-in page</a>…",
    "page.login.title": "Smart Parcel — Sign in",
    "page.dashboard.title": "Smart Parcel Tracker — Map",
    "page.telemetry.title": "Smart Parcel Tracker — Telemetry",
    "page.diagnostics.title": "Smart Parcel — Diagnostics",
    "admin.eyebrow": "Administration",
    "admin.subtitle.full": "Create trackers, copy ID/PIN and manage client binding.",
    "monitor.title": "Status of all trackers",
    "monitor.subtitle.full": "Live overview of all devices and sensors.",
    "map.admin.title": "Routes of all trackers",
    "map.admin.subtitle": "Latest positions of all devices and route of the selected tracker.",
    "dashboard.parcels.title": "My parcels",
    "dashboard.map.title": "Parcel route",
    "dashboard.cta": "Detailed information and charts",
    "device.add": "+ Add device",
    "device.modal.title": "Add device",
    "device.modal.muted": "ID + PIN",
    "device.modal.id": "Tracker ID",
    "device.modal.pin": "PIN code",
    "device.modal.name": "Name (optional)",
    "device.modal.name.placeholder": "For example, parcel home",
    "device.modal.hint": "Enter the Tracker ID and PIN issued by the administrator. The device will be linked to your account.",
    "device.modal.error.required": "Enter Tracker ID and PIN",
    "device.modal.error.format": "Tracker ID must be at least 3 characters; PIN must be 4 digits.",
    "admin.modal.title": "New tracker",
    "admin.modal.muted": "admin",
    "telemetry.env.label": "env",
    "admin.modal.pin": "PIN code",
    "admin.modal.generate": "Generate",
    "admin.modal.hint": "Give the client Tracker ID and PIN. After binding, the tracker becomes unavailable to other clients.",
    "admin.modal.cancel": "Cancel",
    "admin.modal.create": "Create",
    "monitor.filter": "filter",
    "monitor.table.title": "Trackers status",
    "monitor.loading": "Loading…",
    "map.legend.awake": "Online",
    "map.legend.sleep": "Asleep",
    "map.legend.offline": "No connection",
    "map.legend.unknown": "No data",
    "brand.subtitle": "parcel tracker",
    "login.brand.subtitle": "parcel tracker · esp32",
    "login.stamp": "Fragile",
    "diagnostics.test.title": "Device testing",
    "diagnostics.test.muted": "ping · sensors · simulate",
    "diagnostics.test.ping": "Check connection",
    "diagnostics.test.sensors": "Query sensors",
    "diagnostics.test.simulate": "Simulate error / shock",
    "diagnostics.log.title": "test log",
    "diagnostics.log.initial": "Test results will appear here...",
    "common.client": "Client",
    "common.admin": "Administrator",
    "common.logout": "Log out",
    "common.pcs": "pcs",
    "common.none": "—",
    "common.ok": "OK",
    "common.warning": "WARNING",
    "common.error": "ERROR",
    "common.loading": "Loading…",
    "common.copy": "Copy",
    "common.details": "Details",
    "common.map": "Map",
    "common.records": "Records",
    "common.noData": "No data",
    "common.parcel": "parcel",
    "common.tracker": "tracker",

    "nav.registry": "Registry",
    "nav.monitoring": "Monitoring",
    "nav.map": "Map",
    "nav.telemetry": "Telemetry",
    "nav.diagnostics": "Diagnostics",

    "login.title": "Smart Parcel — Sign in",
    "login.stamp.sub": "fragile",
    "login.panel.title": "Sign in to tracker",
    "login.panel.muted": "secure label",
    "login.role.label": "Sign-in mode",
    "login.role.client": "Client sign in",
    "login.role.admin": "Administrator sign in",
    "login.tab.login": "Sign in",
    "login.tab.register": "Register",
    "login.field.login": "Login",
    "login.field.password": "Password",
    "login.placeholder.login": "Your login",
    "login.placeholder.password": "••••••••",
    "login.submit.login": "Sign in",
    "login.submit.register": "Register",
    "login.submit.admin": "Sign in as administrator",
    "login.error.empty": "Enter login and password",
    "login.hint.demoClient": "Demo client: any login and password. Example tracker: <code>PARCEL-001</code>, PIN <code>1111</code>.",
    "login.hint.demoAdmin": "Demo administrator: <code>admin</code> / <code>admin123</code>. Tracker management is in “All trackers”.",
    "login.hint.neutral": "Use credentials issued by the system.",
    "login.barcode": "SMART PARCEL TRACKER",

    "role.client": "Client",
    "role.admin": "Administrator",

    "device.awake.label": "Tracker online",
    "device.awake.note": "Wi-Fi window ~60 s",
    "device.sleep.label": "Tracker asleep",
    "device.sleep.note": "wakes every 5 min",
    "device.offline.label": "No connection",
    "device.offline.note": "check power",
    "device.unknown.label": "No data",
    "device.unknown.hint": "no telemetry records yet",
    "device.noTime.hint": "could not read record time",
    "device.api.hint": "could not fetch records",
    "device.api.note": "check backend",
    "device.title": "Tracker status",
    "device.stateHint": "State is determined by the time of the last telemetry record.",
    "header.role": "Role",
    "lang.switch": "Interface language",
    "lang.uk": "Ukrainian",
    "lang.en": "English",

    "header.parcel": "parcel",
    "header.tracker": "tracker",
    "header.add": "+ Add",
    "header.unbind": "Unbind",
    "header.noParcels": "No parcels",

    "modal.parcel.title": "New parcel",
    "modal.parcel.tracker": "tracker",
    "modal.parcel.name": "Parcel name",
    "modal.parcel.name.placeholder": "For example, gift",
    "modal.parcel.id": "Tracker ID",
    "modal.parcel.pin": "PIN code",
    "modal.parcel.hint": "ID and PIN are issued by the administrator. A tracker can be bound to only one client.",
    "modal.cancel": "Cancel",
    "modal.save": "Add",
    "modal.error.noParcel": "No parcel to unbind",

    "dashboard.map.muted": "openstreetmap",
    "dashboard.noParcels": "You have no devices yet. Click “+ Add device” and enter the tracker ID and PIN.",
    "dashboard.noTelemetry": "No telemetry records for this parcel yet.",
    "dashboard.parcel.empty": "You have no devices yet. Click “+ Add device” and enter the tracker ID and PIN.",
    "dashboard.parcel.ok": "OK",

    "admin.title": "All trackers",
    "admin.subtitle": "Create trackers, copy ID/PIN and manage client binding.",
    "admin.add": "+ Add tracker",
    "admin.total": "Total",
    "admin.free": "Free",
    "admin.connected": "Connected",
    "admin.registry.title": "Tracker registry",
    "admin.tracker.id": "Tracker ID",
    "admin.tracker.pin": "PIN code",
    "admin.tracker.status": "Status",
    "admin.tracker.client": "Client",
    "admin.tracker.actions": "Actions",
    "admin.status.free": "Free",
    "admin.status.connected": "Connected",
    "admin.delete": "Delete",
    "admin.unbind": "Unbind",
    "admin.empty": "Registry is empty. Click “+ Add tracker”.",
    "admin.modal.admin": "admin",
    "admin.modal.id": "Tracker ID",
    "admin.confirm.delete": "Delete tracker",
    "admin.confirm.unbind": "Force unbind",
    "admin.confirm.unbind.suffix": "The parcel will disappear from the client cabinet.",
    "admin.confirm.rotate": "Generate a new token for",
    "admin.confirm.rotate.suffix": "The old token will stop working immediately.",
    "admin.token.title": "Device token",
    "admin.token.button": "Token",
    "admin.token.hint": "Put this token into the ESP32 firmware as the X-Device-Token header (together with X-Tracker-Id).",
    "admin.token.warning": "Copy the token now: the server stores only its hash, so it will not be shown again.",
    "admin.modal.close": "Close",
    "admin.provision.title": "New tracker created",
    "admin.provision.hint": "Enter the ID and PIN into the device on first boot — it will obtain and store the token itself.",
    "admin.provision.warning": "The token is no longer shown. If the device loses its token, click “Token” to generate a new one (the old one stops working).",

    "monitor.subtitle": "Live overview of all devices and sensors.",
    "monitor.refresh": "Refresh",
    "monitor.awake": "Online",
    "monitor.sleep": "Asleep",
    "monitor.offline": "No connection",
    "monitor.problems": "With problems",
    "monitor.filter.all": "All",
    "monitor.filter.problems": "Only with problems",
    "monitor.filter.awake": "Only online",
    "monitor.filter.offline": "Only offline",
    "monitor.error": "Could not load monitoring:",
    "monitor.empty": "No trackers to display.",
    "monitor.status": "Status",
    "monitor.lastRecord": "Last record",
    "monitor.shocks24": "Shocks in 24 h",
    "monitor.sensors": "Sensors",
    "monitor.map": "Map",
    "monitor.details": "Details",

    "map.admin.showRoute": "Show route",

    "telemetry.title": "Smart Parcel Tracker — Telemetry",
    "telemetry.message.add": "Add a parcel to see data.",
    "telemetry.message.noRecords": "No telemetry records for this parcel yet.",
    "telemetry.message.error": "Could not fetch telemetry:",
    "telemetry.env.title": "Temperature and pressure",
    "telemetry.accel.title": "Acceleration and shocks",
    "telemetry.imu.unit": "imu · m/s²",
    "unit.ms2": "m/s²",
    "unit.kmh": "km/h",
    "telemetry.card.coords": "Coordinates",
    "telemetry.card.speed": "Speed",
    "telemetry.card.shock": "Shock force",
    "telemetry.card.shock.hit": "(shock!)",
    "telemetry.card.tilt": "Tilt (Pitch / Roll)",
    "telemetry.card.temp": "Temperature",
    "telemetry.card.pressure": "Pressure",
    "telemetry.card.time": "Time UTC",
    "telemetry.card.date": "Date",
    "telemetry.card.boots": "Boot count",
    "telemetry.chart.env.title.temp": "Temperature, °C",
    "telemetry.chart.env.title.pressure": "Pressure, hPa",
    "telemetry.chart.accel.title": "Acceleration, m/s²",
    "telemetry.chart.shockLimit": "Shock limit",
    "telemetry.table.title": "All records",
    "telemetry.table.date": "Date",
    "telemetry.table.time": "Time UTC",
    "telemetry.table.coords": "Coordinates",
    "telemetry.table.speed": "km/h",
    "telemetry.table.shock": "Shock, m/s²",
    "telemetry.table.temp": "°C",
    "telemetry.table.pressure": "hPa",
    "telemetry.records.count": "Records:",

    "diagnostics.title": "Smart Parcel — Diagnostics",
    "diagnostics.message.add": "Add a parcel to see diagnostics.",
    "diagnostics.message.error": "Could not fetch diagnostics:",
    "diagnostics.log.noParcel": "Add a parcel first.",
    "diagnostics.log.start": "Starting test",
    "diagnostics.log.error": "Error:",
    "diagnostics.log.shock": "Simulated shock 31.5 m/s².",
    "diagnostics.log.shock.added": "New record added.",
    "diagnostics.log.link": "Connection to",
    "diagnostics.log.link.ok": "OK",
    "diagnostics.log.link.ms": "42 ms",

    "diag.bmp.title": "BMP280",
    "diag.bmp.sub": "Temperature / pressure",
    "diag.mpu.title": "MPU6050",
    "diag.mpu.sub": "Shocks / tilt",
    "diag.gps.title": "NEO-6M GPS",
    "diag.gps.sub": "Coordinates",
    "diag.spiffs.title": "SPIFFS",
    "diag.spiffs.sub": "Memory",
    "diag.code": "code",
    "diag.unknown": "Unknown error code",
    "diag.bmp.0": "OK — sensor works",
    "diag.bmp.101": "Sensor does not respond, check wires",
    "diag.mpu.0": "OK — sensor works",
    "diag.mpu.201": "Sensor not found, shocks are not recorded",
    "diag.gps.0": "OK — coordinates received",
    "diag.gps.301": "Searching for satellites",
    "diag.gps.302": "No signal from module",
    "diag.spiffs.0": "OK — memory is fine",
    "diag.spiffs.402": "Memory almost full",

    "err.server": "Server error (code {code})",
    "err.trackerNotFound": "Tracker not found",
    "err.invalidIdPin": "Invalid tracker ID or PIN",
    "err.invalidAdmin": "Invalid administrator login or password",
    "err.adminServerOnly": "Administrator sign-in is available only through the server",
    "err.idFormat": "Tracker ID: 3–20 characters, only A–Z, 0–9 and hyphen",
    "err.pinFormat": "PIN code must contain exactly 4 digits",
    "err.trackerExists": "A tracker with this ID already exists",
    "err.trackerConnected": "Tracker is connected to a client. Unbind it first.",
    "err.trackerNotFound2": "Tracker with this ID not found. Contact the administrator.",
    "err.wrongPin": "Invalid tracker PIN",
    "err.alreadyConnected": "This tracker is already connected to another client",
    "err.alreadyInList": "This parcel is already in the list",
    "err.noParcelUnbind": "No parcel to unbind",
    "err.addParcel": "Could not fetch telemetry:",
    "err.diag": "Could not fetch diagnostics:",
    "err.monitor": "Could not load monitoring:",
    "err.network": "No connection to the server. Check that the backend is running and the API address is correct.",
    "err.badRequest": "Bad request.",
    "err.unauthorized": "Authorization required.",
    "err.forbidden": "Not enough permissions.",
    "err.notFound": "Not found.",
    "err.conflict": "Data conflict.",
    "err.validation": "Invalid request data.",
    "err.sessionExpired": "Session expired. Sign in again.",
    "err.notAuthenticated": "Please sign in.",
    "err.invalidCredentials": "Invalid login or password.",
    "err.userExists": "A user with this login already exists.",
    "err.userGone": "This user no longer exists.",
    "err.loginShort": "Login must contain at least 3 characters.",
    "err.passwordShort": "Password must contain at least 6 characters.",
    "err.clientsOnly": "This action is available to clients only.",
    "err.adminOnly": "This action is available to administrators only.",
    "err.simulationDisabled": "Simulation is disabled on the server (ENABLE_SIMULATION=false).",
    "err.tooManyAttempts": "Too many attempts. Try again later.",

    "time.s": "s",
    "time.min": "min",
    "time.h": "h",
    "time.d": "d",
    "time.ago.s": "s ago",
    "time.ago.min": "min ago",
    "time.ago.h": "h ago",
    "time.ago.d": "d ago",


    "map.shock": "Shock:",
    "map.speed": "km/h",
    "map.utc": "UTC"
  }
};

// Зворотна мапа: оригінальний текст (uk) -> ключ словника
const I18N_REVERSE = {};
(function buildReverse() {
  const dict = I18N.uk || {};
  Object.keys(dict).forEach(key => {
    const value = dict[key];
    if (typeof value === "string" && !(value in I18N_REVERSE)) {
      I18N_REVERSE[value] = key;
    }
  });
})();

function getLang() {
  const saved = localStorage.getItem("spt_lang");
  return saved && I18N[saved] ? saved : "uk";
}

function setLang(code) {
  localStorage.setItem("spt_lang", I18N[code] ? code : "uk");
  location.reload();
}

const LOCALE_CODES = { uk: "uk-UA", en: "en-GB" };
const LANG_BUTTON_LABELS = { uk: "UA", en: "EN" };

function localeCode() {
  const lang = getLang();
  return LOCALE_CODES[lang] || lang;
}

function langSwitchButtons() {
  return Object.keys(I18N).map(code => {
    const active = code === getLang() ? " is-active" : "";
    const label = t("lang." + code);
    const buttonText = LANG_BUTTON_LABELS[code] || code.toUpperCase();
    return `<button type="button" class="lang-btn${active}" data-lang="${code}" aria-label="${label}">${buttonText}</button>`;
  }).join("");
}

const I18N_WARNED = new Set();

function t(key, params) {
  const lang = getLang();
  let value = I18N[lang] && I18N[lang][key];
  if (value === undefined) {
    value = I18N.uk && I18N.uk[key];
    if (value === undefined) {
      if (!I18N_WARNED.has(key)) {
        I18N_WARNED.add(key);
        console.warn("Missing i18n key:", key);
      }
      return key;
    }
  }
  if (params) {
    value = String(value).replace(/\{(\w+)\}/g, (m, name) => {
      return params[name] === undefined ? m : params[name];
    });
  }
  return value;
}

function applyTranslations(root) {
  root = root || document;
  document.documentElement.lang = getLang();

  // Явні ключі через data-i18n
  root.querySelectorAll("[data-i18n]").forEach(el => {
    el.textContent = t(el.getAttribute("data-i18n"));
  });
  root.querySelectorAll("[data-i18n-html]").forEach(el => {
    el.innerHTML = t(el.getAttribute("data-i18n-html"));
  });
  root.querySelectorAll("[data-i18n-placeholder]").forEach(el => {
    el.setAttribute("placeholder", t(el.getAttribute("data-i18n-placeholder")));
  });
  root.querySelectorAll("[data-i18n-title]").forEach(el => {
    const value = t(el.getAttribute("data-i18n-title"));
    if (el.tagName.toLowerCase() === "title") {
      document.title = value;
    } else {
      el.setAttribute("title", value);
    }
  });
  root.querySelectorAll("[data-i18n-aria-label]").forEach(el => {
    el.setAttribute("aria-label", t(el.getAttribute("data-i18n-aria-label")));
  });

  // Автоматичний переклад статичних текстових вузлів за словником
  const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT, null);
  let node;
  while ((node = walker.nextNode())) {
    const trimmed = node.nodeValue.trim();
    if (!trimmed) continue;
    const parent = node.parentNode;
    if (!parent) continue;
    const tag = parent.nodeName.toLowerCase();
    if (tag === "script" || tag === "style") continue;
    const key = I18N_REVERSE[trimmed];
    if (key) {
      const leading = node.nodeValue.match(/^\s*/)[0];
      const trailing = node.nodeValue.match(/\s*$/)[0];
      node.nodeValue = leading + t(key) + trailing;
    }
  }

  // Атрибути placeholder/title зі значеннями зі словника
  root.querySelectorAll("[placeholder]").forEach(el => {
    const value = el.getAttribute("placeholder");
    if (value && I18N_REVERSE[value]) {
      el.setAttribute("placeholder", t(I18N_REVERSE[value]));
    }
  });
  root.querySelectorAll("[title]").forEach(el => {
    const value = el.getAttribute("title");
    if (value && I18N_REVERSE[value]) {
      el.setAttribute("title", t(I18N_REVERSE[value]));
    }
  });

  // Заголовок сторінки
  if (document.title && I18N_REVERSE[document.title]) {
    document.title = t(I18N_REVERSE[document.title]);
  }
}
