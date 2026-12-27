<h1 align="center">STORM PS4 PKG INSTALLER</h1>

<p align="center">
  <img src="logo.png" alt="STORM PS4 PKG INSTALLER" width="180" />
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-PlayStation%204-3B82F6?style=for-the-badge" alt="Platform" />
  <img src="https://img.shields.io/badge/Core-C%2B%2B%20%2B%20OpenOrbis-06B6D4?style=for-the-badge" alt="OpenOrbis" />
  <img src="https://img.shields.io/badge/UI-STORM%20HYPER%20VELVET-10B981?style=for-the-badge" alt="UI" />
  <img src="https://img.shields.io/badge/Protocols-STORM%20%7C%20PackageFlow%20%7C%20RPI-8B5CF6?style=for-the-badge" alt="Protocols" />
  <img src="https://img.shields.io/badge/Locales-16%20Languages-F59E0B?style=for-the-badge" alt="Languages" />
</p>

<p align="center">
  Нативный сетевой установщик и менеджер пакетов PKG для PlayStation 4 с плавным программным интерфейсом 1080p 60 FPS в стиле STORM HYPER VELVET, автообнаружением консоли, мониторингом температур и томов, браузером USB, каталогом ПК и поддержкой всех актуальных системных прошивок.
</p>

---

## **Происхождение и архитектура**

Оригинальное нативное приложение экосистемы **STORM SOFT** для PlayStation 4, созданное на языке C++ с использованием инструментария **OpenOrbis PS4 Toolchain**. Объединяет многопоточный HTTP-сервер с поддержкой протоколов `STORM`, `PackageFlow` и `Remote Package Installer`, системные вызовы `BGFT` и `AppInstUtil`, безопасную работу с привилегиями через `libjbc` и нативный 1080p 60 FPS интерфейс на программном буфере `Scene2D` в утвержденном стиле **STORM HYPER VELVET**.

## **Технологический стек**

- **Ядро и сеть**: C++, POSIX-потоки, динамический пул до 8 одновременных HTTP-соединений (без wildcard CORS, с резервированием границ JSON и строгим разбором параметров), UDP-маяк автообнаружения консоли (`STORM_PS4_DISCOVER`), JSON-парсер и асинхронный HTTP-клиент каталога ПК.
- **Системные модули PS4**: `VideoOut`, `BGFT`, `AppInstUtil` (сериализованный через мьютекс для локальных и сетевых задач), `Sysmodule`, `Net`, `NetCtl`, `UserService`, `SystemService`, `Pad` и динамическая загрузка `libSceLncUtil` и `libSceSystemService`.
- **Графика и типографика**: Программный CPU-конвейер `Scene2D` с точным целочисленным альфа-блендингом, предрендеренным фоном 1920x1080, тонкими 1px гранями панелей и строк, гармоничными плашками статусов с белым текстом `#ffffff`, полужирным синтезом заголовков и кэшем глифов TrueType (`Century Gothic` с кириллицей, Unicode и системным CJK-фолбэком PS4), `stb_truetype` и `stb_image`.
- **Локализация и сборка**: Встроенная поддержка всех 16 канонических языков экосистемы **STORM SOFT** (`Deutsch`, `English`, `Español`, `Français`, `Italiano`, `Português (Brasil)`, `Tiếng Việt`, `Беларуская`, `Русский`, `Українська`, `اردو`, `العربية`, `हिन्दी`, `বাংলা`, `日本語`, `简体中文`) с автоопределением системного языка Orbis OS, системным Unicode/CJK-фолбэком шрифтов PS4 и сборкой пакетов через `OpenOrbis PkgTool.Core`.

## **Ключевые возможности**

- **Высокоскоростной многопоточный HTTP-сервер**: Динамическое выделение буфера на каждое соединение и пул до 8 одновременных потоков исключают гонки памяти и обеспечивают стабильный прием очередей.
- **Автоматическое обнаружение и расширенный API**: UDP-маяк `12814` (`STORM_PS4_DISCOVER`), `/api/discover` и `/system/info` возвращают IP-адрес, модель консоли, прошивку, температуру APU и SoC, активный том по умолчанию и список всех подключенных накопителей.
- **Совместимость с протоколами**: Одновременная поддержка `STORM`, `PackageFlow` и `RPI` с прямой связкой с десктопной и мобильной версиями **STORM PS4 PKG SENDER**.
- **Телеметрия температур и томов**: Живой индикатор температур APU и SoC (зеленый, янтарный, красный) и предварительная проверка двойного свободного места (`2x`) на `/user`, `/mnt/ext0`, `/mnt/usb0` и `/mnt/usb1`.
- **Три вкладки управления DualShock 4**: Переключение клавишами `L2` и `R2` между очередью задач (пауза, продолжение, остановка, удаление, очистка завершенных), встроенным браузером локальных PKG на USB (`/mnt/usb0`, `/mnt/usb1`) и сетевым каталогом активного ПК **SENDER** (`/api/catalog`).
- **Удаленное управление консолью**: Безопасные API-команды запуска и остановки приложений (`/api/launch`, `/api/kill_app`), экранных уведомлений (`/api/notify`), питания (`/api/power`: перезагрузка, выключение, режим покоя), очистки завершенных задач (`/api/tasks/clear_finished`) и флага перезаписи (`overwrite`).
- **Точное определение прошивки, патчей и языка**: Корректное чтение структуры `OrbisKernelSwVersion`, проверка наличия установленного патча (`hasPatch`) для каждого приложения и автоматическая загрузка `libSceSystemService.sprx` для точного определения системного языка.
- **Плавный интерфейс и кэширование**: Предрендеренный фон 1920x1080, кэш растровых глифов шрифтов, полная выборка буфера DualShock 4 (`scePadRead`) и сохранение выбранного языка между запусками.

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
| `12813` | TCP / HTTP | Основной API `STORM`, телеметрия температур, очередь задач, запуск, питание, уведомления и сохранения |
| `12801` | TCP / HTTP | Совместимость с протоколом `PackageFlow` (`/apps/list`, `/apps/remove`) |
| `12800` | TCP / HTTP | Совместимость с протоколом `Remote Package Installer` |

## **Установка и запуск**

1. Скачайте файл `STORM_PS4_PKG_INSTALLER_<версия>.pkg` из раздела **Releases** на странице репозитория.
2. Скопируйте пакет в корень USB-накопителя (формат `exFAT` или `FAT32`).
3. На консоли PlayStation 4 с активным `GoldHEN` откройте `Debug Settings`, выберите `Game` и затем `Package Installer`.
4. Установите `STORM_PS4_PKG_INSTALLER_<версия>.pkg` и запустите приложение из главного меню консоли.
5. Для высокоскоростной отправки игр, работы с сохранениями, бэкпортов, потокового чтения архивов и загрузки с порталов используйте **STORM PS4 PKG SENDER** на ПК или Android.

## **Управление с контроллера DualShock 4**

- **L2 / R2**: Переключение между вкладками очереди задач, USB-браузера и каталога ПК `SENDER`.
- **L1 / R1**: Постраничная прокрутка списка.
- **Крестовина вверх / вниз**: Навигация по строкам списка или пунктам меню.
- **Крест (X)**: Открытие меню управления задачей или запуск установки выбранного пакета.
- **Квадрат**: Полноразмерный просмотр иконки игры (в очереди) либо обновление списка USB PKG или каталога ПК.
- **Треугольник**: Циклическое переключение языка интерфейса.
- **Круг**: Закрытие меню действий или возврат.
- **Options**: Выход в системное меню PlayStation 4.

## **Краткое описание на 16 языках**

<details>
<summary><b>Deutsch / English / Español / Français / Italiano / Português (Brasil) / Tiếng Việt / Беларуская / Русский / Українська / اردو / العربية / हिन्दी / বাংলা / 日本語 / 简体中文</b></summary>

- **Deutsch**: Nativer PS4-PKG-Netzwerkinstaller mit 8-fach parallelem HTTP-Server, APU/SoC-Temperaturanzeige, Mehrlaufwerks-Prüfung, DualShock-4-Tabs für Warteschlange, USB und PC-Katalog sowie Fernsteuerung.
- **English**: Native PS4 network PKG installer featuring an 8-connection concurrent HTTP server, live APU/SoC temperature readout, multi-volume 2x space checks, DualShock 4 tabs for Queue, USB browser, and PC SENDER catalog, plus launch/kill/notify/power APIs.
- **Español**: Instalador nativo de PKG en red para PS4 con servidor HTTP multihilo, lectura de temperaturas APU/SoC, comprobación de espacio doble, pestañas DualShock 4 (cola, USB y catálogo PC) y control remoto.
- **Français**: Installateur réseau natif de PKG pour PS4 avec serveur HTTP concurrent, affichage des températures APU/SoC, vérification d'espace 2x, onglets DualShock 4 (file, USB, catalogue PC) et API de contrôle.
- **Italiano**: Installer di rete nativo PKG per PS4 con server HTTP multithread, temperature APU/SoC, controllo spazio doppio, schede DualShock 4 (coda, USB, catalogo PC) e API remote.
- **Português (Brasil)**: Instalador de rede nativo PKG para PS4 com servidor HTTP simultâneo, leitura térmica APU/SoC, verificação de espaço 2x, abas DualShock 4 (fila, USB, catálogo PC) e controle remoto.
- **Tiếng Việt**: Trình cài đặt PKG mạng gốc cho PS4 với máy chủ HTTP đa luồng, đo nhiệt độ APU/SoC, kiểm tra dung lượng 2x, tab DualShock 4 (hàng đợi, USB, danh mục PC) và API điều khiển từ xa.
- **Беларуская**: Натыўны сеткавы ўсталёўшчык PKG для PS4 са шматпаточным HTTP-серверам, маніторынгам тэмпературы APU і SoC, праверкай падвойнага месца, укладкамі DualShock 4 (чарга, USB, каталог ПК) і API кіравання.
- **Русский**: Нативный сетевой установщик PKG для PlayStation 4 с многопоточным HTTP-сервером, мониторингом температур APU и SoC, проверкой двойного места, вкладками DualShock 4 (очередь, USB, каталог ПК) и API удаленного управления.
- **Українська**: Нативний мережевий інсталятор PKG для PS4 з багатопотоковим HTTP-сервером, моніторингом температури APU і SoC, перевіркою подвійного місця, вкладками DualShock 4 (черга, USB, каталог ПК) та API керування.
- **اردو**: ملٹی تھریڈ HTTP سرور، APU/SoC درجہ حرارت، دوگنی جگہ کی جانچ، USB براؤزر، PC کیٹلاگ اور ریموٹ کنٹرول API کے ساتھ PS4 کا مقامی نیٹ ورک PKG انسٹالر۔
- **العربية**: مثبت حزم PKG شبكي أصلي لجهاز PS4 مع خادم HTTP متعدد الاتصالات وقراءة حرارة APU و SoC وفحص المساحة المضاعفة وتبويبات DualShock 4 للقائمة و USB وكتالوج الحاسوب.
- **हिन्दी**: मल्टी-थ्रेडेड HTTP सर्वर, APU/SoC तापमान, दोहरी जगह जांच, DualShock 4 टैब (कतार, USB, PC कैटलॉग) और रिमोट कंट्रोल API के साथ PS4 नेटिव नेटवर्क PKG इंस्टॉलर।
- **বাংলা**: মাল্টি-थ্রেডেড HTTP সার্ভার, APU/SoC তাপমাত্রা, দ্বিগুণ স্থান যাচাই, DualShock 4 ট্যাব (সারি, USB, PC ক্যাটালগ) এবং রিমোট কন্ট্রোল API সহ PS4 নেটিভ নেটওয়ার্ক PKG ইনস্টলার।
- **日本語**: 最大8接続のHTTPサーバー、APU/SoC温度表示、2倍空き容量チェック、キュー/USB/PCカタログ切替タブ、リモート制御APIを備えたPS4ネイティブPKGインストーラーです。
- **简体中文**: 原生 PS4 网络 PKG 安装器，具备 8 并发 HTTP 服务、APU/SoC 温度监控、2 倍空间校验、DualShock 4 三标签页（队列、USB 浏览、电脑目录）与远程控制 API。

</details>

## **Благодарности**

- **Инструментарий и библиотеки**: **OpenOrbis PS4 Toolchain** (открытый кросс-компилятор, системные заголовки и сборщик пакетов), **libjbc** (безопасная работа с привилегиями пользовательского пространства), **stb_truetype** и **stb_image** (рендеринг шрифтов и декодирование изображений).
- **Протоколы и экосистема PlayStation 4**: **GoldHEN** и **flatz** (Remote Package Installer), а также **PackageFlow** за развитие открытых протоколов сетевой установки.
- **Тестирование и оформление**: **DerMensch34** за подробный баг-репорт и диагностику работы на консоли PS4 Slim, и **STORM TEAM** за утвержденный дизайн **STORM HYPER VELVET** и инфраструктуру экосистемы приложений.
