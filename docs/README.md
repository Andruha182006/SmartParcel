# Документація — Smart Parcel Tracker

Архітектурна документація проєкту: діаграми та описи для звіту та розробки.

## Архітектурні документи (Markdown + Mermaid)

| Документ | Що всередині |
|---|---|
| [`architecture/01-system-overview.md`](./architecture/01-system-overview.md) | Загальна архітектура: C4-діаграма контейнерів, протоколи на стрілках, потоки даних, ADR |
| [`architecture/02-web-app-architecture.md`](./architecture/02-web-app-architecture.md) | Бекенд: компонентна діаграма, UML-діаграма класів, ERD бази даних, архітектура фронтенду |
| [`architecture/03-esp32-firmware.md`](./architecture/03-esp32-firmware.md) | Прошивка: layered-архітектура (HAL/OS/App), UML State Machine, модульна діаграма |
| [`architecture/04-sequence-flows.md`](./architecture/04-sequence-flows.md) | Sequence-діаграми: provisioning, цикл телеметрії, керування пристроєм |

## Діаграми draw.io + зображення

| Файл | Діаграма |
|---|---|
| `вся система.drawio` / `img/вся система.png` | Архітектура всієї системи (C4-style) |
| `веб система.drawio` / `img/веб система.png` | Веб-система: бекенд + фронтенд |
| `Моделі даних.drawio` / `img/Моделі даних.png` | Діаграма моделей даних |
| `ERD (Схема бази даних).drawio` / `img/ERD (Схема бази даних).png` | ER-діаграма PostgreSQL |
| `архітектра прошивки.drawio` / `img/архітектра прошивки.png` | Layered-архітектура прошивки ESP32 |
| `Життєлий цикл .drawio` / `img/Життєвий цикл .png` | State machine життєвого циклу пристрою |

## Як відкрити

- **draw.io-файли**: [app.diagrams.net](https://app.diagrams.net) → *File → Open From → Device*.
- **Markdown з Mermaid**: GitHub/GitLab рендерить автоматично; локально — плагін Mermaid у VS Code.
- **PNG у `img/`**: експорт 2x (300+ dpi), придатні для вставки в звіт Word.

## Пересадка діаграм у звіт

1. Відкрити `.drawio` → `Ctrl+A` → `Ctrl+C` → `Ctrl+V` у Word (вставиться векторний EMF).
2. Або `Insert → Pictures` і вибрати готовий `.png` з `img/`.
3. Підпис: *References → Insert Caption* → label «Рисунок».
4. Ширина рисунка — не більше 16,5 см для A4 книжкової.