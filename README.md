<h1 align="center">STORM PS4 PKG INSTALLER</h1>

<p align="center">
  <img src="logo.png" alt="STORM PS4 PKG INSTALLER" width="180" />
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-PlayStation%204-3B82F6?style=for-the-badge" alt="Platform" />
  <img src="https://img.shields.io/badge/Core-C%2B%2B%20%2B%20OpenOrbis-06B6D4?style=for-the-badge" alt="OpenOrbis" />
  <img src="https://img.shields.io/badge/UI-STORM%20MONOLITH-8B5CF6?style=for-the-badge" alt="UI" />
  <img src="https://img.shields.io/badge/Protocols-STORM%20%7C%20PackageFlow%20%7C%20RPI-10B981?style=for-the-badge" alt="Protocols" />
  <img src="https://img.shields.io/badge/Locales-16%20Languages-F59E0B?style=for-the-badge" alt="Languages" />
</p>

<p align="center">
  Нативный сетевой установщик и менеджер пакетов PKG для PlayStation 4 с плавным программным интерфейсом 1080p 60 FPS в едином дизайне STORM MONOLITH (13 тем, 13 акцентов, Century Gothic, 16 языков с поддержкой RTL), фоновыми загрузками SceBgft, обработкой сворачивания и пробуждения системы, автообнаружением консоли, мониторингом температур и томов, браузером USB и каталогом ПК.
</p>

---

## **Происхождение и архитектура**

Оригинальное нативное приложение экосистемы **STORM SOFT** для PlayStation 4, созданное на языке C++ с использованием инструментария **OpenOrbis PS4 Toolchain**. Объединяет многопоточный HTTP-сервер с поддержкой протоколов `STORM`, `PackageFlow` и `Remote Package Installer`, системные вызовы `SceBgft` и `AppInstUtil`, безопасную работу с привилегиями через `libjbc` и нативный 1080p 60 FPS интерфейс на программном буфере `Scene2D` в утвержденном стиле **STORM MONOLITH**.

## **Технологический стек**

- **Ядро и сеть**: C++, POSIX-потоки, событийно-управляемый HTTP-сервер с низкими задержками на базе `select()` и динамическим пулом до 8 одновременных соединений (строгий `POST` для всех изменяющих эндпоинтов с `HTTP 405`, `HTTP 413`/`400` при ошибках тела запроса, `HTTP 404` для неизвестных маршрутов, строгая проверка `titleId`/`contentId`/URL, quote-aware JSON-парсер и полное ожидание фоновых задач перед освобождением ресурсов), автоматическая координация режима мониторинга на порту `:12813` с фоновым PRX-демоном `storm_bg_daemon.prx` (плагин GoldHEN для `[NPXS20001]` `SceShellUI` с индикатором `PRX BG :12813` в шапке), UDP-маяк автообнаружения консоли (`STORM_PS4_DISCOVER`) и асинхронный HTTP-клиент каталога ПК с поддержкой длинных URL до 2048 байт.
- **Системные модули PS4 и жизненный цикл**: `VideoOut`, `SceBgft` (сериализованный через `s_bgftMutex`, с продолжением загрузок в системных уведомлениях PS4 после сворачивания или выхода и автоматическим восстановлением активной очереди из `/data/sppi_tasks.dat` при повторном запуске), `AppInstUtil` (полностью сериализованный через `s_appInstUtilMutex` с корректным завершением), `Sysmodule`, `Net`, `NetCtl`, `UserService`, `SystemService` (динамическая обработка событий `ON_PAUSE`, `ON_RESUME`, `APP_STOP` без зависания на видео-флипе при нажатии кнопки PS), `Pad` (автопереподключение при отключении геймпада) и динамическая загрузка `libSceLncUtil`.
- **Графика и типографика**: Программный CPU-конвейер `Scene2D` с точным целочисленным альфа-блендингом, матовые полупрозрачные шапка и подвал (`a=224`), панели `DrawMonolithPanel` с 4 направленными 1px фасками и 2px акцентной рамкой фокуса, 13 канонических тем (**STORM DAY** по умолчанию с чисто черным `#000000` контрастом текста на светлых темах) и 13 акцентов **STORM MONOLITH**, предрендеренный фон 1920x1080 с двойным радиальным свечением и оптической сеткой точек `22x22 px`, заголовки таблиц в естественном регистре (Sentence case) с центрированными ячейками данных, живой индикатор скорости (`MB/s`), `ETA`, `8px` прогресс-бар в рамке, кэш глифов TrueType (`Century Gothic`), контекстный шейпинг и RTL-разворот для арабского и урду, `stb_truetype` и `stb_image`.
- **Локализация и сборка**: Встроенная поддержка всех 16 канонических языков экосистемы **STORM SOFT** (`Deutsch`, `English`, `Español`, `Français`, `Italiano`, `Português (Brasil)`, `Tiếng Việt`, `Беларуская`, `Русский`, `Українська`, `اردو`, `العربية`, `हिन्दी`, `বাংলা`, `日本語`, `简体中文`) с автоопределением системного языка Orbis OS, сохранением языка, темы и акцента в `/data/sppi_settings.ini`, системным Unicode/CJK-фолбэком шрифтов PS4 и сборкой пакетов через `OpenOrbis PkgTool.Core` с корректным `param.sfo` (`02.20`).

## **Ключевые возможности**

- **Дизайн STORM MONOLITH на PS4 (1080p 60 FPS)**: 13 канонических тем оформления (`STORM DAY` по умолчанию) и 13 акцентных палитр с мгновенным переключением с контроллера DualShock 4 (`L3` - тема, `R3` - акцент) и пересборкой студийного радиального фона, 4-сторонние 1px фаски панелей, матовые шапка и подвал, центрированные ячейки таблиц и сохранение настроек между запусками.
- **Безопасный жизненный цикл и фоновые загрузки SceBgft**: При нажатии кнопки PS (`ON_PAUSE`) приложение ставит рендеринг и видео-флип на паузу, позволяя `SceBgft` продолжать скачивание и установку в системных уведомлениях PS4, а при возврате (`ON_RESUME`) мгновенно обновляет сеть, телеметрию и контроллер; при закрытии (`APP_STOP` или `Options`) активные фоновые загрузки сохраняются в `/data/sppi_tasks.dat` и автоматически подхватываются при следующем запуске.
- **Живая скорость, ETA и статусные бейджи в шапке**: Расчет скорости загрузки по скользящему среднему (`MB/s`) и оставшегося времени (`ETA`), `8px` прогресс-бар в рамке в каждой строке очереди, а также компактные статусные бейджи `[NET Online:12813]` (или `[PRX BG :12813]` при работе `storm_bg_daemon.prx` в Monitor Mode) и `[BGFT: N | PC: <ip>]` в шапке и поля `speed_bps`/`eta_sec` в `/api/tasks` и `/api/get_task_progress`.
- **Фоновый PRX-демон GoldHEN (`storm_bg_daemon.prx`)**: Отдельный системный плагин для процесса `[NPXS20001]` (`SceShellUI`), принимающий PKG-запросы на порту `:12813` даже тогда, когда на PlayStation 4 запущена любая другая игра и основное приложение закрыто; при открытии **STORM PS4 PKG INSTALLER** оба компонента автоматически координируют порт `:12813` в режиме мониторинга (`PRX BG :12813`) без конфликта сокетов.
- **Высокоскоростной событийно-управляемый HTTP-сервер**: Реализация с низкой задержкой на базе `select()`, динамическое выделение буфера на каждое соединение, пул до 8 одновременных потоков, безопасная сериализация `sceAppInstUtil` и `sceBgftService*`, проверка свободного места до регистрации в BGFT, возврат числовых кодов ошибок (`error_code`) и служебный эндпоинт `/api/status`.
- **Автоматическое обнаружение и расширенный API**: UDP-маяк `12814` (`STORM_PS4_DISCOVER`), `/api/discover`, `/api/status` и `/system/info` возвращают IP-адрес, модель консоли, прошивку, версию GoldHEN SDK, температуру APU и SoC, активный том по умолчанию и список всех подключенных накопителей.
- **Совместимость с протоколами**: Одновременная поддержка `STORM`, `PackageFlow` и `RPI` с прямой связкой с десктопной и мобильной версиями **STORM PS4 PKG SENDER**.
- **Телеметрия температур и томов**: Живой индикатор температур APU и SoC (зеленый, янтарный, красный) и проверка свободного места на `/user`, `/mnt/ext0`, `/mnt/usb0` и `/mnt/usb1`.
- **Три вкладки управления DualShock 4**: Переключение клавишами `L2` и `R2` между очередью задач (пауза, продолжение, остановка, удаление, очистка завершенных), встроенным браузером локальных PKG на USB (`/mnt/usb0`, `/mnt/usb1`) и сетевым каталогом активного ПК **SENDER** (`/api/catalog`).
- **Удаленное управление консолью**: Защищенные `POST`-команды запуска и остановки приложений (`/api/launch`, `/api/kill_app`), экранных уведомлений (`/api/notify`), питания (`/api/power`: перезагрузка, выключение, режим покоя), очистки завершенных задач (`/api/tasks/clear_finished`) и флага перезаписи (`overwrite`).

## **Скриншоты интерфейса**

<details>
<summary><b>Показать скриншоты интерфейса (нажмите, чтобы развернуть)</b></summary>

<p align="center">
  <img src="assets/screenshots/queue.png" alt="Очередь установки PKG с температурами APU и SoC, томами и статусами" width="49%" />
  <img src="assets/screenshots/task_menu.png" alt="Модальное меню управления задачей DualShock 4" width="49%" />
</p>
<p align="center">
  <img src="assets/screenshots/usb_browser.png" alt="Встроенный браузер локальных пакетов PKG на USB-накопителях" width="49%" />
  <img src="assets/screenshots/pc_catalog.png" alt="Сетевой каталог пакетов активного ПК STORM PS4 PKG SENDER" width="49%" />
</p>

</details>

## **Поддерживаемые платформы и форматы**

- **Платформа**: PlayStation 4 и PlayStation 4 Pro с активным `GoldHEN` на всех поддерживаемых версиях системного ПО.
- **Пакеты и накопители**: Локальные и сетевые `PKG` и `FPKG`, внутренний накопитель (`/user`), внешнее расширенное хранилище (`/mnt/ext0`) и USB-накопители `exFAT` / `FAT32` (`/mnt/usb0`, `/mnt/usb1`).
- **Сетевые порты и API**:

| Порт | Протокол | Назначение |
| --- | --- | --- |
| `12814` | UDP | Автообнаружение консоли в локальной сети (`STORM_PS4_DISCOVER`) |
| `12813` | TCP / HTTP | Основной API `STORM`, `/api/status`, телеметрия температур, скорость и ETA, очередь задач, запуск, питание, уведомления и сохранения |
| `12801` | TCP / HTTP | Совместимость с протоколом `PackageFlow` (`/apps/list`, `/apps/remove`) |
| `12800` | TCP / HTTP | Совместимость с протоколом `Remote Package Installer` |

## **Установка и запуск**

1. Скачайте файл `STORM_PS4_PKG_INSTALLER_<версия>.pkg` из раздела **Releases** на странице репозитория.
2. Скопируйте пакет в корень USB-накопителя (формат `exFAT` или `FAT32`).
3. На консоли PlayStation 4 с активным `GoldHEN` откройте `Debug Settings`, выберите `Game` и затем `Package Installer`.
4. Установите `STORM_PS4_PKG_INSTALLER_<версия>.pkg` и запустите приложение из главного меню консоли.
5. **Установка фонового PRX-демона (опционально)**: Для приема PKG-запросов по порту `12813` во время запущенных игр скачайте файл релиза `STORM_BG_DAEMON_<версия>.prx`, скопируйте его на консоль по пути `/data/GoldHEN/plugins/storm_bg_daemon.prx` и добавьте строку `/data/GoldHEN/plugins/storm_bg_daemon.prx` в секцию `[NPXS20001]` файла `/data/GoldHEN/plugins.ini`, либо установите и активируйте плагин в 1 клик прямо из раздела GoldHEN в **STORM PS4 PKG SENDER**.
6. Для высокоскоростной отправки игр, работы с сохранениями, потокового чтения архивов, Remote Play и управления очередью используйте **STORM PS4 PKG SENDER** на ПК или Android.

## **Управление с контроллера DualShock 4**

- **L2 / R2**: Переключение между вкладками очереди задач, USB-браузера и каталога ПК `SENDER`.
- **L1 / R1**: Постраничная прокрутка списка.
- **Крестовина вверх / вниз**: Навигация по строкам списка или пунктам меню.
- **Крест (X)**: Открытие меню управления задачей или запуск установки выбранного пакета.
- **Квадрат**: Полноразмерный просмотр иконки игры (в очереди) либо обновление списка USB PKG или каталога ПК.
- **Треугольник**: Циклическое переключение языка интерфейса (16 языков).
- **L3**: Циклическое переключение 13 тем оформления **STORM MONOLITH** с сохранением.
- **R3**: Циклическое переключение 13 акцентных палитр **STORM MONOLITH** с пересборкой фонового свечения и сохранением.
- **Круг**: Закрытие меню действий или возврат.
- **Options**: Выход в системное меню PlayStation 4 с сохранением активных фоновых загрузок `SceBgft` и безопасным завершением потоков.

## **Краткое описание на 16 языках**

<details>
<summary><b>Deutsch / English / Español / Français / Italiano / Português (Brasil) / Tiếng Việt / Беларуская / Русский / Українська / اردو / العربية / हिन्दी / বাংলা / 日本語 / 简体中文</b></summary>

- **Deutsch**: Nativer PS4-PKG-Netzwerkinstaller im STORM MONOLITH Design (13 Themes, 13 Akzente) mit SceBgft-Hintergrunddownloads, SystemService Pause/Resume, Live-Geschwindigkeit (MB/s), ETA, APU/SoC-Temperaturanzeige und DualShock-4-Tabs.
- **English**: Native PS4 network PKG installer featuring the STORM MONOLITH UI (13 themes, 13 accents), persistent SceBgft background downloads, SystemService suspend/resume lifecycle, live MB/s and ETA telemetry, APU/SoC temperature readout, and DualShock 4 tabs.
- **Español**: Instalador nativo de PKG en red para PS4 con diseño STORM MONOLITH (13 temas, 13 acentos), descargas persistentes SceBgft en segundo plano, ciclo de suspensión/reanudación, velocidad MB/s y ETA en vivo, lectura térmica APU/SoC y pestañas DualShock 4.
- **Français**: Installateur réseau natif de PKG pour PS4 avec interface STORM MONOLITH (13 thèmes, 13 accents), téléchargements persistants SceBgft en arrière-plan, gestion veille/reprise, débit MB/s et ETA en direct, températures APU/SoC et onglets DualShock 4.
- **Italiano**: Installer di rete nativo PKG per PS4 con design STORM MONOLITH (13 temi, 13 accenti), download persistenti SceBgft in background, gestione sospensione/ripresa, velocità MB/s ed ETA in tempo reale, temperature APU/SoC e schede DualShock 4.
- **Português (Brasil)**: Instalador de rede nativo PKG para PS4 com design STORM MONOLITH (13 temas, 13 destaques), downloads persistentes SceBgft em segundo plano, suspensão/retomada segura, velocidade MB/s e ETA ao vivo, leitura APU/SoC e abas DualShock 4.
- **Tiếng Việt**: Trình cài đặt PKG mạng gốc cho PS4 với giao diện STORM MONOLITH (13 chủ đề, 13 màu nhấn), tải nền SceBgft bền vững, xử lý tạm dừng/tiếp tục hệ thống, tốc độ MB/s và ETA trực tiếp, đo nhiệt độ APU/SoC và tab DualShock 4.
- **Беларуская**: Натыўны сеткавы ўсталёўшчык PKG для PS4 у дызайне STORM MONOLITH (13 тэм, 13 акцэнтаў) з фонавымі загрузкамі SceBgft, падтрымкай паўзы/аднаўлення, хуткасцю MB/s і ETA, маніторынгам тэмпературы APU і SoC і ўкладкамі DualShock 4.
- **Русский**: Нативный сетевой установщик PKG для PlayStation 4 в дизайне STORM MONOLITH (13 тем, 13 акцентов) с фоновыми загрузками SceBgft, обработкой сворачивания и пробуждения системы, живой скоростью MB/s и ETA, мониторингом температур APU и SoC и вкладками DualShock 4.
- **Українська**: Нативний мережевий інсталятор PKG для PS4 у дизайні STORM MONOLITH (13 тем, 13 акцентів) із фоновими завантаженнями SceBgft, підтримкою призупинення/відновлення, швидкістю MB/s і ETA, моніторингом температури APU і SoC та вкладками DualShock 4.
- **اردو**: STORM MONOLITH ڈیزائن (13 تھیمز، 13 رنگ)، پس منظر SceBgft ڈاؤن لوڈز، سسٹم پاز/ریزیوم، لائیو MB/s اور ETA، APU/SoC درجہ حرارت اور DualShock 4 ٹیبز کے ساتھ PS4 کا مقامی PKG انسٹالر۔
- **العربية**: مثبت حزم PKG شبكي أصلي لجهاز PS4 بتصميم STORM MONOLITH (13 سمة و13 لونا) مع تنزيلات SceBgft في الخلفية ودعم الإيقاف والاستئناف ومقياس MB/s و ETA وقراءة حرارة APU و SoC وتبويبات DualShock 4 ودعم العربية RTL.
- **हिन्दी**: STORM MONOLITH डिज़ाइन (13 थीम, 13 रंग), पृष्ठभूमि SceBgft डाउनलोड, सिस्टम सस्पेंड/रिज़्यूम, लाइव MB/s व ETA, APU/SoC तापमान और DualShock 4 टैब के साथ PS4 नेटिव PKG इंस्टॉलर।
- **বাংলা**: STORM MONOLITH ডিজাইন (13টি থিম, 13টি রঙ), ব্যাকগ্রাউন্ড SceBgft ডাউনলোড, সাসপেন্ড/রিজিউম, লাইভ MB/s ও ETA, APU/SoC তাপমাত্রা এবং DualShock 4 ট্যাব সহ PS4 নেটিভ PKG ইনস্টলার।
- **日本語**: STORM MONOLITH デザイン（13テーマ・13アクセント）、SceBgftバックグラウンドダウンロード、サスペンド/レジューム対応、リアルタイムMB/s・ETA表示、APU/SoC温度表示、DualShock 4タブを備えたPS4ネイティブPKGインストーラーです。
- **简体中文**: 采用 STORM MONOLITH 设计（13 主题与 13 强调色）的原生 PS4 网络 PKG 安装器，支持 SceBgft 后台持续下载、系统挂起与恢复、实时 MB/s 与 ETA、APU/SoC 温度监控以及 DualShock 4 三标签页。

</details>

## **Благодарности**

- **Инструментарий и библиотеки**: **OpenOrbis PS4 Toolchain** (открытый кросс-компилятор, системные заголовки и сборщик пакетов), **libjbc** (безопасная работа с привилегиями пользовательского пространства), **stb_truetype** и **stb_image** (рендеринг шрифтов и декодирование изображений).
- **Протоколы и экосистема PlayStation 4**: **GoldHEN** и **flatz** (Remote Package Installer), а также **PackageFlow** за развитие открытых протоколов сетевой установки.
- **Тестирование и оформление**: **DerMensch34** за подробный баг-репорт и диагностику работы на консоли PS4 Slim, и **STORM TEAM** за единый дизайн **STORM MONOLITH** и инфраструктуру экосистемы приложений.
