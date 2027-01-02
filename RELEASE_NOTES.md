> 💡 **Релиз 2.3.0** - *Новая 3D PBR-иконка приложения и обновленные фоновые ресурсы PS4 (`sce_sys`), объемные кристальные иконки вкладок в стиле STORM PRISM 5.0.0 с темной темой STORM MIDNIGHT по умолчанию, а также комплексный аудит стабильности, безопасности и надежности HTTP-сервера, SceBgft, PRX-демона и рендерера.*

---

### 🚀 Ключевые изменения и улучшения
- 🌟 **Новая 3D PBR-иконка и графика PS4**: Обновлены `assets/icon.png`, `assets/AppIcon.ico`, `logo.png` и строго 24-битные RGB-ресурсы PlayStation 4 (`sce_sys/icon0.png` 512x512, `sce_sys/pic0.png` 1000x560, `sce_sys/pic1.png` 1920x1080 и `assets/bg.png` 1920x1080 в палитре `STORM MIDNIGHT` с сеткой точек `22px`).
- 🌟 **Объемные иконки вкладок STORM PRISM 5.0.0**: В `UiRenderer.cpp` добавлен рендеринг граненых кристальных 22x22 иконок (`DrawMonolithStudio3DIcon`) для вкладок «Очередь», «USB» и «Каталог» с безопасным отступом текста на всех 16 языках, тема по умолчанию переключена на `STORM MIDNIGHT`, обновлены токены в `design_tokens_ps4.css`.
- 🌟 **Стабильность HTTP-сервера и защиты данных**: Перевод сокетов и `WebServer_ProbeLocalDaemon` на `poll()`, таймаут 8 с (`-408`), безопасное освобождение `s_activeSocks` и баланс `s_installerRefs`, поддержка `task_id=0`, экранирование JSON (`Storm_JsonEscape`), блокировка восьмеричных и IPv6 loopback URL, компактные UDP-ответы `<1400` Б и увеличенные буферы `/apps/list` (256 КБ) и `/api/tasks` (128 КБ).
- 🌟 **Надежность SceBgft, PRX-демона и рендера**: Снятие `s_appInstUtilMutex` перед `sync()`/`sceAppInstUtilAppInstallPkg`, сохранение задач под `s_tasksFileMutex` с монотонными поколениями, безопасная остановка с `WebServer_WaitForDrain(5000)`, защита `SIGSYS` вокруг `syscall(500)`, выровненный по 64 Б `shadowBuffer` с `SubmitFlip()`, ограниченный кэш глифов (2048 -> 1024) и `thumb72`-кэш иконок.

<details>

<summary><b>📋 Полный список изменений (нажмите, чтобы развернуть)</b></summary>

- 🔹 **Новые иконки и `sce_sys`**: Мастер-иконка в стиле `sculpted_toy_hd` (миниатюрный корпус PS4 Pro, световая полоса, кристальная молния, индикаторы DualShock 4), мультислойный `AppIcon.ico`, `logo.png` и новые 24-битные RGB `icon0.png`, `pic0.png`, `pic1.png` и `bg.png`.
- 🔹 **Интерфейс `STORM PRISM 5.0.0`**: `DrawMonolithStudio3DIcon` для вкладок в `UiRenderer.cpp`, бейдж версии `2.3.0` (без `v`) и `STORM PRISM`, локализованные статусные бейджи шапки на 16 языках, экспоненциальный backoff с очисткой кэша ошибок иконок (`UiRenderer_PruneIconFailCache`), тема по умолчанию `STORM MIDNIGHT` (индекс `2`) во всех ветках `Localization.cpp`.
- 🔹 **Сеть и `WebServer.cpp`**: Атомарный `UpdateLastSender`, корректный JSON-unescape в `ExtractUrl`, удаление лишнего `close(conn)` в `/api/power`, строгая проверка ошибок `PollHttpListener`, единый `Storm_JsonEscape` во всех ответах API.
- 🔹 **Установщик и жизненный цикл**: Общий `EvictOldestFinishedLocked()`, корректное сохранение завершенных задач в Monitor Mode, ограничение BGFT `0x80990088` только для категории `gd`, защита `ScanUsbDir` (глубина 4, лимит 2048 записей), троттлинг кадров в простое, повтор кнопок по времени (`320 мс / 90 мс`), обновление `param.sfo` (`02.30`) и `-std=c++17` в `Makefile`.
- 🔹 **Очистка кодовой базы**: Удален неиспользуемый `source/Runtime.cpp`, переведены пути в `generate_font_header.py` на относительные.

</details>

<details>

<summary><b>🌐 English Changelog (click to expand)</b></summary>

- 🔸 **New PBR 3D App Icon & PS4 `sce_sys` Artwork**: Deployed a new `sculpted_toy_hd` miniature PS4 Pro app icon across `assets/icon.png`, `assets/AppIcon.ico`, `logo.png`, and strict 24-bit RGB PS4 assets (`sce_sys/icon0.png` 512x512, `sce_sys/pic0.png` 1000x560, `sce_sys/pic1.png` 1920x1080, and `assets/bg.png` 1920x1080 in `STORM MIDNIGHT` with a 22px dot-grid).
- 🔸 **STORM PRISM 5.0.0 Crystal Tab Icons**: Added `DrawMonolithStudio3DIcon` faceted 22x22 crystal tab icons in `UiRenderer.cpp` for Queue, USB, and Catalog with safe label spacing across all 16 languages, switched default theme to `STORM MIDNIGHT` across `Localization.cpp` and `UiRenderer.cpp`, and updated `assets/design_tokens_ps4.css`.
- 🔸 **HTTP Server & Security Hardening**: Unified `poll()` usage (including `WebServer_ProbeLocalDaemon`), 8s `-408` request deadline, safe socket release and balanced `s_installerRefs`, `task_id=0` support, `Storm_JsonEscape` across all JSON responses, octal/IPv6 loopback blocking, compact `<1400` B UDP replies, and enlarged `/apps/list` (256 KB) and `/api/tasks` (128 KB) buffers.
- 🔸 **SceBgft, PRX Daemon & Renderer Reliability**: Released `s_appInstUtilMutex` before `sync()`/`sceAppInstUtilAppInstallPkg`, added generation-guarded `s_tasksFileMutex` task persistence, safe `WebServer_WaitForDrain(5000)` teardown, `SIGSYS` guard around `syscall(500)`, 64-byte aligned CPU `shadowBuffer` with `SubmitFlip()`, bounded glyph cache eviction (2048 -> 1024), lazy `thumb72` icon caching, USB scan caps (depth 4, 2048 entries), idle frame throttling, `-std=c++17`, and `param.sfo` `02.30`.

</details>

<details>

<summary><b>📦 Файлы и вложения к релизу (нажмите, чтобы развернуть)</b></summary>

- 📁 **Прикреплённые файлы**: Исполняемые пакеты доступны в секции **Assets** ниже (`STORM_PS4_PKG_INSTALLER_2.3.0.pkg`, `STORM_BG_DAEMON_2.3.0.prx`, `SHA256SUMS.txt`).
- 🛡️ **Контроль целостности**: Все бинарные файлы собраны из официального исходного кода и проверены перед публикацией.
- 💻 **Установка**: Скопируйте `.pkg` на USB-накопитель (`exFAT`/`FAT32`) и установите через `Debug Settings -> Game -> Package Installer` на PlayStation 4 с активным GoldHEN.

</details>
