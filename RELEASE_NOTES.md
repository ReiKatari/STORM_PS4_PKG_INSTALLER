> **Релиз 2.1.0** - *Крупное обновление нативного установщика и менеджера пакетов PKG для PlayStation 4: живой мониторинг температур APU и SoC, многопоточный HTTP-сервер до 8 соединений, проверка двойного места на нескольких томах, 3 вкладки DualShock 4 (очередь, USB, каталог ПК), API запуска, остановки, уведомлений и питания, а также исправление сборки GitHub Actions.*

---

<details>
<summary><b>Deutsch</b></summary>

### Wichtige Änderungen und Verbesserungen

- **APU/SoC-Temperatur und Mehrlaufwerks-Check**: Live-Temperaturanzeige (grün, bernsteinfarben, rot) und überlaufsichere 2x-Speicherprüfung auf `/user` und `/mnt/ext0`.
- **DualShock-4-Tabs (`L2`/`R2`)**: Wechsel zwischen Aufgabenwarteschlange (5-Punkt-Menü), lokalem USB-Browser (`/mnt/usb0`, `/mnt/usb1`) und PC-SENDER-Katalog (`/api/catalog`).
- **Nebenläufiger HTTP-Server und Steuer-API**: Bis zu 8 parallele Verbindungen mit eigenem Puffer, `overwrite`-Flag, `hasPatch`-Erkennung sowie Endpunkten `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` und `/api/tasks/clear_finished`.
- **CI-Fix**: `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` behebt den ICU-Absturz von `PkgTool.Core` in GitHub Actions.

</details>

<details>
<summary><b>English</b></summary>

### Key changes and improvements

- **Live APU/SoC telemetry and multi-volume checks**: Color-coded temperature readout (green <75 C, amber 75-80 C, red >80 C) via dynamic `dlsym` lookup plus overflow-safe 2x free space checks across `/user` and `/mnt/ext0`.
- **Three DualShock 4 tabs (`L2`/`R2`)**: (1) Tasks queue with 5-item `X` action menu, (2) USB browser for `/mnt/usb0` and `/mnt/usb1`, (3) PC SENDER catalog (`http://<lastSenderIp>:<port>/api/catalog`).
- **Concurrent HTTP server and console APIs**: Per-connection heap-allocated buffers capped at 8 detached threads, `hasPatch` detection, `overwrite` support, and explicit handlers for `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` (reboot, shutdown, rest), and `/api/tasks/clear_finished`.
- **GitHub Actions CI fix**: Added `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT: "1"` to prevent `PkgTool.Core` ICU crashes on Linux runners.

</details>

<details>
<summary><b>Español</b></summary>

### Cambios clave y mejoras

- **Telemetría APU/SoC y volúmenes**: Lectura de temperatura en vivo con colores y comprobación de espacio doble (`2x`) en `/user` y `/mnt/ext0`.
- **Tres pestañas DualShock 4 (`L2`/`R2`)**: Cola de tareas, navegador USB (`/mnt/usb0`, `/mnt/usb1`) y catálogo remoto del PC `SENDER`.
- **Servidor HTTP concurrente y nuevas API**: Hasta 8 conexiones simultáneas, `hasPatch`, `overwrite` y comandos `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` y `/api/tasks/clear_finished`.
- **Corrección CI**: `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` corrige el fallo ICU en GitHub Actions.

</details>

<details>
<summary><b>Français</b></summary>

### Changements clés et améliorations

- **Températures APU/SoC et volumes**: Indicateur thermique en direct et vérification d'espace double (`2x`) sur `/user` et `/mnt/ext0`.
- **Trois onglets DualShock 4 (`L2`/`R2`)**: File de tâches, navigateur USB (`/mnt/usb0`, `/mnt/usb1`) et catalogue PC `SENDER`.
- **Serveur HTTP concurrent et API**: Jusqu'à 8 connexions parallèles, `hasPatch`, `overwrite` et routes `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` et `/api/tasks/clear_finished`.
- **Correctif CI**: `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` résout l'erreur ICU de `PkgTool.Core`.

</details>

<details>
<summary><b>Italiano</b></summary>

### Modifiche principali e miglioramenti

- **Temperature APU/SoC e volumi**: Lettura termica in tempo reale e controllo spazio doppio (`2x`) su `/user` e `/mnt/ext0`.
- **Tre schede DualShock 4 (`L2`/`R2`)**: Coda attività, browser USB (`/mnt/usb0`, `/mnt/usb1`) e catalogo PC `SENDER`.
- **Server HTTP multithread e nuove API**: Fino a 8 connessioni simultanee, `hasPatch`, `overwrite` e comandi `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` e `/api/tasks/clear_finished`.
- **Fix CI**: `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` risolve il crash ICU su GitHub Actions.

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

### Principais mudanças e melhorias

- **Telemetria APU/SoC e volumes**: Temperatura ao vivo com cores e verificação de espaço 2x em `/user` e `/mnt/ext0`.
- **Três abas DualShock 4 (`L2`/`R2`)**: Fila de tarefas, navegador USB (`/mnt/usb0`, `/mnt/usb1`) e catálogo PC `SENDER`.
- **Servidor HTTP simultâneo e novas APIs**: Até 8 conexões paralelas, `hasPatch`, `overwrite` e rotas `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` e `/api/tasks/clear_finished`.
- **Correção de CI**: `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` corrige falha de ICU no `PkgTool.Core`.

</details>

<details>
<summary><b>Tiếng Việt</b></summary>

### Thay đổi chính và cải tiến

- **Nhiệt độ APU/SoC và kiểm tra dung lượng**: Hiển thị nhiệt độ trực tiếp theo màu và kiểm tra trống 2x trên `/user` và `/mnt/ext0`.
- **Ba tab DualShock 4 (`L2`/`R2`)**: Hàng đợi tác vụ, duyệt USB (`/mnt/usb0`, `/mnt/usb1`) và danh mục PC `SENDER`.
- **Máy chủ HTTP đa luồng và API mới**: Tối đa 8 kết nối song song, `hasPatch`, `overwrite` cùng các lệnh `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` và `/api/tasks/clear_finished`.
- **Sửa lỗi CI**: Thêm `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` khắc phục lỗi ICU của `PkgTool.Core`.

</details>

<details>
<summary><b>Беларуская</b></summary>

### Ключавыя змены і паляпшэнні

- **Тэмпературы APU і SoC, тамы**: Жывы індыкатар тэмпературы (зялёны, бурштынавы, чырвоны) і праверка падвойнага вольнага месца (`2x`) на `/user` і `/mnt/ext0`.
- **Тры ўкладкі DualShock 4 (`L2`/`R2`)**: Чарга задач (меню з 5 пунктаў), USB-браўзер (`/mnt/usb0`, `/mnt/usb1`) і каталог ПК `SENDER`.
- **Шматпаточны HTTP-сервер і API**: Да 8 паралельных злучэнняў без гонак памяці, `hasPatch`, `overwrite` і маршруты `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power`, `/api/tasks/clear_finished`.
- **Выпраўленне CI**: `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` ліквідуе збой ICU у GitHub Actions.

</details>

<details>
<summary><b>Русский</b></summary>

### Ключевые изменения и улучшения

- **Живая телеметрия температур APU и SoC и томов**: Добавлено динамическое чтение температур через `dlsym` и `sceKernelLoadStartModule` с цветовой индикацией (зеленый до 75 C, янтарный 75-80 C, красный выше 80 C), а также безопасная проверка двойного свободного места (`2x`) на `/user` и `/mnt/ext0`.
- **Три вкладки управления DualShock 4 (`L2`/`R2`)**: Реализованы переключение между очередью задач (5-пунктовое меню по `X`: пауза, продолжение, остановка, удаление, очистка завершенных), браузером локальных PKG на `/mnt/usb0` и `/mnt/usb1`, и сетевым каталогом активного ПК `SENDER` (`/api/catalog`).
- **Потокобезопасный HTTP-сервер и расширенный API**: Переход на динамический буфер на каждое соединение (до 8 одновременных потоков), снятие `O_NONBLOCK` с принятых сокетов, флаг `hasPatch` в `/apps/list`, поддержка `overwrite`, явные обработчики `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` (`reboot`, `shutdown`, `rest` с задержкой 300 мс) и `/api/tasks/clear_finished`.
- **Исправление GitHub Actions CI**: В `.github/workflows/build.yml` добавлена переменная `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT: "1"`, устраняющая сбой `PkgTool.Core` из-за отсутствия ICU на сборочных раннерах.

### Полный список изменений

- `STORM PS4 PKG INSTALLER/Makefile`, `sce_sys/param.sfo`: Повышение версии до `2.1.0`.
- `.github/workflows/build.yml`: Добавлен `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT: "1"`.
- `include/SystemInfo.h`, `source/SystemInfo.cpp`: Температуры APU/SoC, `SystemInfo_GetDefaultInstallVolume`, `SystemInfo_HasDoubleSpace` и удаление дублирующего объявления `OrbisKernelSwVersion`.
- `include/Installer.h`, `source/Installer.cpp`: `hasPatch`, `overwrite`, `LaunchApp`, `KillApp`, `InstallLocalPkg`, `ClearFinishedTasks` и статус `Paused`.
- `include/HttpHelper.h`, `source/HttpHelper.cpp`: Добавлен `HttpHelper_GetText` с таймаутами 3 с и динамическим разрешением `sceHttpSetRecvTimeOut`.
- `include/WebServer.h`, `source/WebServer.cpp`: Потоковый прием до 8 соединений, расширение `/api/discover`, `/system/info`, `/apps/list`, добавление `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power`, `/api/tasks/clear_finished` и `WebServer_GetLastSender`.
- `include/Localization.h`, `source/Localization.cpp`: Обновление заголовка до `2.1.0` и 11 новых ключей локализации для всех 6 встроенных языков.
- `source/minimal_main.cpp`: Интерфейс с 3 вкладками DualShock 4, живым индикатором APU/SoC и отображением томов.

</details>

<details>
<summary><b>Українська</b></summary>

### Ключові зміни та покращення

- **Телеметрія APU/SoC і томів**: Живий індикатор температури (зелений, бурштиновий, червоний) та перевірка подвійного вільного місця (`2x`) на `/user` і `/mnt/ext0`.
- **Три вкладки DualShock 4 (`L2`/`R2`)**: Черга завдань, USB-браузер (`/mnt/usb0`, `/mnt/usb1`) і каталог ПК `SENDER`.
- **Багатопотоковий HTTP-сервер і API**: До 8 паралельних з'єднань, `hasPatch`, `overwrite` та команди `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power`, `/api/tasks/clear_finished`.
- **Виправлення CI**: `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` усуває збій ICU в GitHub Actions.

</details>

<details>
<summary><b>اردو</b></summary>

### اہم تبدیلیاں اور بہتری

- APU/SoC درجہ حرارت کا لائیو اشارہ اور `/user` و `/mnt/ext0` پر 2x خالی جگہ کی جانچ۔
- `L2`/`R2` سے تین DualShock 4 ٹیبز: قطار، USB براؤزر اور PC `SENDER` کیٹلاگ۔
- 8 متوازی کنکشن والا HTTP سرور، `hasPatch`، `overwrite` اور `/api/launch`، `/api/kill_app`، `/api/notify`، `/api/power` APIs۔
- GitHub Actions CI کے ICU مسئلے کا حل۔

</details>

<details>
<summary><b>العربية</b></summary>

### التغييرات الرئيسية والتحسينات

- مؤشر حي لحرارة APU و SoC وفحص المساحة المضاعفة (`2x`) على `/user` و `/mnt/ext0`.
- ثلاث تبويبات DualShock 4 (`L2`/`R2`): قائمة المهام، متصفح USB وكتالوج الحاسوب `SENDER`.
- خادم HTTP يدعم 8 اتصالات متزامنة مع `hasPatch` و `overwrite` ومسارات `/api/launch` و `/api/kill_app` و `/api/notify` و `/api/power`.
- إصلاح خطأ ICU في GitHub Actions بإضافة `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1`.

</details>

<details>
<summary><b>हिन्दी</b></summary>

### मुख्य बदलाव और सुधार

- लाइव APU/SoC तापमान संकेतक और `/user` व `/mnt/ext0` पर 2x खाली स्थान जांच।
- `L2`/`R2` से तीन DualShock 4 टैब: कतार, USB ब्राउज़र और PC `SENDER` कैटलॉग।
- 8 समानांतर कनेक्शन HTTP सर्वर, `hasPatch`, `overwrite` और `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` API।
- GitHub Actions में `PkgTool.Core` ICU क्रैश का समाधान।

</details>

<details>
<summary><b>বাংলা</b></summary>

### প্রধান পরিবর্তন ও উন্নতি

- লাইভ APU/SoC তাপমাত্রা সূচক এবং `/user` ও `/mnt/ext0` এ 2x ফাঁকা স্থান যাচাই।
- `L2`/`R2` দিয়ে তিনটি DualShock 4 ট্যাব: সারি, USB ব্রাউজার ও PC `SENDER` ক্যাটালগ।
- 8 সমান্তরাল সংযোগসহ HTTP সার্ভার, `hasPatch`, `overwrite` এবং `/api/launch`, `/api/kill_app`, `/api/notify`, `/api/power` API।
- GitHub Actions-এ ICU ত্রুটির সমাধান।

</details>

<details>
<summary><b>日本語</b></summary>

### 主な変更点と改善

- **APU/SoC 温度と 2 倍空き容量チェック**: 動的 `dlsym` による温度表示（緑・琥珀・赤）と `/user`・`/mnt/ext0` の空き容量チェックを追加。
- **3 つの DualShock 4 タブ (`L2`/`R2`)**: キュー管理、USB ブラウザ (`/mnt/usb0`, `/mnt/usb1`)、PC `SENDER` カタログを切替可能。
- **最大 8 接続 HTTP サーバーと制御 API**: `hasPatch`、`overwrite`、`/api/launch`、`/api/kill_app`、`/api/notify`、`/api/power`、`/api/tasks/clear_finished` を追加。
- **CI 修正**: `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` により `PkgTool.Core` の ICU クラッシュを解消。

</details>

<details>
<summary><b>简体中文</b></summary>

### 核心更新与优化

- **APU/SoC 实时温度与双倍空间校验**: 动态读取温度并分级着色，同时在 `/user` 和 `/mnt/ext0` 上进行溢出安全的 `2x` 空间检查。
- **DualShock 4 三标签页 (`L2`/`R2`)**: 支持在任务队列、USB 本地浏览 (`/mnt/usb0`, `/mnt/usb1`) 和电脑 `SENDER` 目录间快速切换。
- **8 并发 HTTP 服务与远程控制 API**: 独立连接缓冲、支持 `hasPatch`、`overwrite`，并新增 `/api/launch`、`/api/kill_app`、`/api/notify`、`/api/power` 与 `/api/tasks/clear_finished`。
- **修复 CI 构建**: 添加 `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` 解决 GitHub Actions 中 `PkgTool.Core` 的 ICU 崩溃。

</details>

<details>
<summary><b>📦 Файлы и вложения к релизу (нажмите, чтобы развернуть)</b></summary>

- 📁 **Прикрепленные файлы**: `STORM_PS4_PKG_INSTALLER_2.1.0.pkg` доступен в секции **Assets** ниже.
- 🛡️ **Контроль целостности**: `SHA-256`: `47beec566d9a09a420d359fdbbe4a810cb057ea6945513091ef47a1d5a4260da` (7 667 712 байт, 7.31 МБ).
- 💻 **Установка**: Скопируйте PKG в корень USB-накопителя (`exFAT` / `FAT32`) и установите через `Debug Settings` -> `Game` -> `Package Installer`.

</details>
