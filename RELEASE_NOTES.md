> 💡 **Релиз 2.0.0** - *Крупное обновление нативного установщика и менеджера пакетов PKG для PlayStation 4 с исправлением ошибок на прошивке 9.00 и поддержкой всех актуальных версий системного ПО.*

---

### 🚀 Ключевые изменения и улучшения

- 🌟 **[Исправление определения прошивки и языка (Issue #1)]**: Исправлено переполнение стека при вызове `sceKernelGetSystemSwVersion` (корректная 64-байтная структура `OrbisKernelSwVersion`), динамическое разрешение `sysctlbyname` через `dlsym` и загрузка модуля `SystemService` до инициализации локализации.
- 🌟 **[Плавность интерфейса и отклик DualShock 4]**: Внедрены кэш глифов шрифтов, предварительно подготовленный фоновый буфер 1920x1080 и полная выборка 64 буферизованных событий контроллера за кадр без потерь нажатий.
- 🌟 **[Стабильная очередь и чтение HTTP]**: Полная циклическая буферизация HTTP-запросов до 64 КБ по заголовку `Content-Length`, вынос установки в отдельный асинхронный рабочий поток `InstallWorkerThread` и исправление утечки слота при повторной установке.
- 🌟 **[Автообнаружение и расширенный API]**: Добавлены UDP-маяк `12814` (`STORM_PS4_DISCOVER`), эндпоинты `/api/discover`, `/apps/list`, `/api/apps/list`, `/apps/title/{id}`, `/apps/remove`, `/api/saves/list` и мониторинг всех томов (`/user`, `/mnt/ext0`, `/mnt/usb0`, `/mnt/usb1`).
- 🌟 **[Новый фирменный дизайн и поддержка всех прошивок]**: Обновлены иконка и фоновые изображения в стиле STORM, некритичная инициализация `libjbc` и полная совместимость с `STORM PS4 PKG SENDER 2.0.0`.

<details>
<summary><b>📋 Полный список изменений (нажмите, чтобы развернуть)</b></summary>

- 🔹 **SystemInfo**: Исправлен вывод версии прошивки (например, корректное отображение 9.00 вместо 11.00), добавлены динамический поиск `GoldHEN` и подсчет свободного места на всех дисках.
- 🔹 **Localization**: Инициализация системного модуля `ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE` перенесена до чтения языка системы, добавлены строки автообнаружения и подсказок управления.
- 🔹 **Graphics**: Постоянный кэш глифов (`std::unordered_map`), быстрое целочисленное смешивание альфа-канала и предрендеренный буфер фона.
- 🔹 **Installer и PkgUtils**: Полноценный парсер `param.sfo` (`APP_VER`, `VERSION`, `CONTENT_ID`), асинхронная связка `ReserveInstallSlot` и `ProcessReservedInstall`, сканирование `/user/appmeta` и `/mnt/ext0/user/appmeta`, генерация JSON-списков приложений и сохранений.
- 🔹 **WebServer**: Порты `12813`, `12800`, `12801` и UDP `12814` с корректным парсингом фрагментированных TCP-пакетов.

</details>

<details>
<summary><b>🌐 English Changelog (click to expand)</b></summary>

- 🔸 **Issue #1 Fixes (PS4 Slim 9.00 / GoldHEN)**: Fixed `sceKernelGetSystemSwVersion` struct size (64-byte `OrbisKernelSwVersion`), dynamic `sysctlbyname` lookup via `dlsym`, and loaded `ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE` before `Localization_Init()` so the system language is detected correctly on first launch.
- 🔸 **60 FPS Rendering and Controller Input**: Added persistent glyph cache, pre-baked 1920x1080 background buffer, and full 64-sample `scePadRead` draining to eliminate input lag and dropped taps.
- 🔸 **Reliable HTTP Server and Async Queue**: Implemented full `Content-Length` body reading (up to 64 KB) for split TCP packets, offloaded installs to a dedicated `InstallWorkerThread`, and fixed install slot leaks.
- 🔸 **Discovery and API Expansion**: Added UDP discovery beacon on port `12814`, `/api/discover`, `/apps/list`, `/api/apps/list`, `/apps/title/{id}`, `/apps/remove`, `/api/saves/list`, and multi-volume storage reporting (`/user`, `/mnt/ext0`, `/mnt/usb0`, `/mnt/usb1`).
- 🔸 **Refreshed Visuals**: Updated STORM neon icon, `pic0`, `pic1`, and background artwork with non-fatal `libjbc` initialization for broader firmware compatibility.

</details>

<details>
<summary><b>📦 Файлы и вложения к релизу (нажмите, чтобы развернуть)</b></summary>

- 📁 **Прикрепленные файлы**: `STORM_PS4_PKG_INSTALLER_2.0.0.pkg` доступен в секции **Assets** ниже.
- 🛡️ **Контроль целостности**: `SHA-256`: `b1eed1f5ea2233428a658947b5a20fc6e51d375f3f339673262bd3383923f3c6` (7 667 712 байт).
- 💻 **Установка**: Скопируйте PKG на USB-накопитель (`exFAT` / `FAT32`) и установите через `Debug Settings` -> `Game` -> `Package Installer`.

</details>
