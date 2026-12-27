<p align="center">
  <img src="assets/icon.png" alt="STORM PS4 PKG INSTALLER" width="128" height="128"/>
</p>

<h1 align="center">STORM PS4 PKG INSTALLER</h1>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-PlayStation_4-3b82f6?style=for-the-badge" alt="Platform PlayStation 4"/>
  <img src="https://img.shields.io/badge/Core-C%2B%2B_%26_OpenOrbis-06b6d4?style=for-the-badge&logo=cplusplus&logoColor=white" alt="Core C++ & OpenOrbis"/>
  <img src="https://img.shields.io/badge/UI-STORM_HYPER_VELVET-10b981?style=for-the-badge" alt="UI STORM HYPER VELVET"/>
  <img src="https://img.shields.io/badge/Display-1080p_60_FPS-6366f1?style=for-the-badge" alt="Display 1080p 60 FPS"/>
  <img src="https://img.shields.io/badge/Protocols-STORM_%7C_PackageFlow_%7C_RPI-8b5cf6?style=for-the-badge" alt="Protocols STORM | PackageFlow | RPI"/>
  <img src="https://img.shields.io/badge/Locales-16_Languages-f59e0b?style=for-the-badge" alt="Locales 16 Languages"/>
</p>

## Описание

**STORM PS4 PKG INSTALLER** - нативный сетевой установщик и менеджер пакетов PKG для PlayStation 4 с плавным программным интерфейсом 1080p 60 FPS в стиле **STORM HYPER VELVET**, автообнаружением консоли в локальной сети, живым мониторингом температур APU и SoC, проверкой томов, встроенным браузером USB-накопителей, сетевым каталогом ПК и поддержкой всех актуальных системных прошивок с активным GoldHEN.

<details>
<summary><strong>Скриншоты интерфейса</strong></summary>

<p align="center">
  <img src="assets/screenshots/pc_catalog.png" alt="Сетевой каталог пакетов активного ПК STORM PS4 PKG SENDER" width="900"/>
</p>
<p align="center">
  <img src="assets/screenshots/queue.png" alt="Очередь установки PKG с температурами APU и SoC, томами и статусами" width="900"/>
</p>
<p align="center">
  <img src="assets/screenshots/task_menu.png" alt="Модальное меню управления задачей DualShock 4" width="900"/>
</p>
<p align="center">
  <img src="assets/screenshots/usb_browser.png" alt="Встроенный браузер локальных пакетов PKG на USB-накопителях" width="900"/>
</p>

</details>

### **Сетевые порты и API**

| Порт | Протокол | Назначение |
| --- | --- | --- |
| `12814` | UDP | Автообнаружение консоли в локальной сети (`STORM_PS4_DISCOVER`) |
| `12813` | TCP / HTTP | Основной API `STORM`, телеметрия температур, очередь задач, запуск, питание, уведомления и сохранения |
| `12801` | TCP / HTTP | Совместимость с протоколом `PackageFlow` (`/apps/list`, `/apps/remove`) |
| `12800` | TCP / HTTP | Совместимость с протоколом `Remote Package Installer` |

### **Управление с контроллера DualShock 4**

- **L2 / R2**: Переключение между вкладками очереди задач, USB-браузера и каталога ПК `SENDER`.
- **L1 / R1**: Постраничная прокрутка списка.
- **Крестовина вверх / вниз**: Навигация по строкам списка или пунктам меню.
- **Крест (X)**: Открытие меню управления задачей или запуск установки выбранного пакета.
- **Квадрат**: Полноразмерный просмотр иконки игры (в очереди) либо обновление списка USB PKG или каталога ПК.
- **Треугольник**: Циклическое переключение языка интерфейса.
- **Круг**: Закрытие меню действий или возврат.
- **Options**: Выход в системное меню PlayStation 4.

## Происхождение и форки

Оригинальное нативное приложение экосистемы **STORM SOFT** для PlayStation 4, созданное на языке C++ с использованием инструментария **OpenOrbis PS4 Toolchain**. Объединяет многопоточный HTTP-сервер с поддержкой протоколов `STORM`, `PackageFlow` и `Remote Package Installer`, системные вызовы `BGFT` и `AppInstUtil`, безопасную работу с привилегиями через `libjbc` и нативный 1080p 60 FPS интерфейс на программном буфере `Scene2D` в утвержденном стиле **STORM HYPER VELVET**.

## Описание технологического стека

- **Ядро и сеть**: C++, POSIX-потоки, динамический пул до 8 одновременных HTTP-соединений (без wildcard CORS, с резервированием границ JSON и строгим разбором параметров), UDP-маяк автообнаружения консоли (`STORM_PS4_DISCOVER`), JSON-парсер и асинхронный HTTP-клиент каталога ПК.
- **Системные модули PS4**: `VideoOut`, `BGFT`, `AppInstUtil` (сериализованный через мьютекс для локальных и сетевых задач), `Sysmodule`, `Net`, `NetCtl`, `UserService`, `SystemService`, `Pad`, `libjbc` и динамическая загрузка `libSceLncUtil` и `libSceSystemService`.
- **Графика и типографика**: Программный CPU-конвейер `Scene2D` с точным целочисленным альфа-блендингом, предрендеренным фоном 1920x1080, тонкими 1px гранями панелей и строк, гармоничными плашками статусов с белым текстом `#ffffff`, полужирным синтезом заголовков и кэшем глифов TrueType (`Century Gothic` с кириллицей, Unicode и системным CJK-фолбэком PS4), `stb_truetype` и `stb_image`.
- **Локализация и сборка**: Встроенная поддержка всех 16 канонических языков экосистемы **STORM SOFT** (`Deutsch`, `English`, `Español`, `Français`, `Italiano`, `Português (Brasil)`, `Tiếng Việt`, `Беларуская`, `Русский`, `Українська`, `اردو`, `العربية`, `हिन्दी`, `বাংলা`, `日本語`, `简体中文`) с автоопределением системного языка Orbis OS, системным Unicode/CJK-фолбэком шрифтов PS4 и сборкой пакетов через `OpenOrbis PkgTool.Core`.

## Ключевые возможности

- **Высокоскоростной многопоточный HTTP-сервер**: Динамическое выделение буфера на каждое соединение и пул до 8 одновременных потоков исключают гонки памяти и обеспечивают стабильный прием очередей.
- **Автоматическое обнаружение и расширенный API**: UDP-маяк `12814` (`STORM_PS4_DISCOVER`), `/api/discover` и `/system/info` возвращают IP-адрес, модель консоли, прошивку, температуру APU и SoC, активный том по умолчанию и список всех подключенных накопителей.
- **Совместимость с протоколами**: Одновременная поддержка `STORM`, `PackageFlow` и `RPI` с прямой связкой с десктопной и мобильной версиями **STORM PS4 PKG SENDER**.
- **Телеметрия температур и томов**: Живой индикатор температур APU и SoC (зеленый, янтарный, красный) и предварительная проверка двойного свободного места (`2x`) на `/user`, `/mnt/ext0`, `/mnt/usb0` и `/mnt/usb1`.
- **Три вкладки управления DualShock 4**: Переключение клавишами `L2` и `R2` между очередью задач (пауза, продолжение, остановка, удаление, очистка завершенных), встроенным браузером локальных PKG на USB (`/mnt/usb0`, `/mnt/usb1`) и сетевым каталогом активного ПК **SENDER** (`/api/catalog`).
- **Удаленное управление консолью**: Безопасные API-команды запуска и остановки приложений (`/api/launch`, `/api/kill_app`), экранных уведомлений (`/api/notify`), питания (`/api/power`: перезагрузка, выключение, режим покоя), очистки завершенных задач (`/api/tasks/clear_finished`) и флага перезаписи (`overwrite`).
- **Точное определение прошивки, патчей и языка**: Корректное чтение структуры `OrbisKernelSwVersion`, проверка наличия установленного патча (`hasPatch`) для каждого приложения и автоматическая загрузка `libSceSystemService.sprx` для точного определения системного языка.
- **Плавный интерфейс и кэширование**: Предрендеренный фон 1920x1080, кэш растровых глифов шрифтов, полная выборка буфера DualShock 4 (`scePadRead`) и сохранение выбранного языка между запусками.

## Поддерживаемые платформы и форматы

- **Консоль и окружение**: PlayStation 4 и PlayStation 4 Pro с активным `GoldHEN` на всех поддерживаемых версиях системного ПО Orbis OS.
- **Форматы пакетов**: Локальные и сетевые `PKG` и `FPKG` (игры, обновления и DLC с проверкой флага `hasPatch` и опцией перезаписи `overwrite`).
- **Накопители и файловые системы**: Внутренний накопитель (`/user`), внешнее расширенное хранилище (`/mnt/ext0`) и USB-накопители `exFAT` / `FAT32` (`/mnt/usb0`, `/mnt/usb1`).
- **Связка с экосистемой**: Прямая интеграция с десктопным и мобильным клиентом **STORM PS4 PKG SENDER** (удаленный запуск, завершение приложений, экранные уведомления, управление питанием и обмен каталогами).

## Установка и запуск

- **Загрузка пакета**: Скачайте файл `.pkg` (а также `SHA256SUMS.txt` для проверки контрольной суммы) из раздела **Releases** на странице репозитория.
- **Подготовка USB-накопителя**: Скопируйте скачанный файл `.pkg` в корневой каталог USB-накопителя с файловой системой `exFAT` или `FAT32`.
- **Установка на PlayStation 4**: На консоли с активным `GoldHEN` откройте `Debug Settings` - `Game` - `Package Installer`, выберите файл `.pkg` и подтвердите установку.
- **Запуск и интеграция**: Запустите **STORM PS4 PKG INSTALLER** из главного меню консоли и подключите его к **STORM PS4 PKG SENDER** на ПК или Android для высокоскоростной отправки игр, работы с сохранениями, бэкпортов и загрузки с порталов.

## Благодарности

- **Инструментарий и библиотеки**: **OpenOrbis PS4 Toolchain** (открытый кросс-компилятор, системные заголовки и сборщик пакетов `PkgTool.Core`), **libjbc** (безопасная работа с привилегиями пользовательского пространства), **stb_truetype** и **stb_image** (рендеринг шрифтов и декодирование изображений).
- **Форматы, протоколы и сервисы**: **GoldHEN** и **flatz** (Remote Package Installer), а также **PackageFlow** за развитие открытых протоколов сетевой установки на PlayStation 4.
- **Тестирование и диагностика**: **DerMensch34** за подробный баг-репорт и диагностику работы на консоли PS4 Slim.
- **Дизайн-система и экосистема**: **STORM TEAM** и утвержденный стандарт **STORM HYPER VELVET** (единая визуальная система, типографика, 16-языковая локализация и связка со **STORM PS4 PKG SENDER**).

## Локализация и описание на 16 языках

<details>
<summary><strong>Deutsch</strong></summary>

<div>

**Nativer PS4-Netzwerk-PKG-Installer mit 1080p-60-FPS-Oberfläche, APU/SoC-Temperaturüberwachung, USB-Browser und PC-Katalog.**

- Multithreaded-HTTP-Server für bis zu 8 gleichzeitige Verbindungen mit eigener Pufferzuweisung pro Anfrage.
- Automatische Konsolenerkennung per UDP-Beacon 12814 sowie gleichzeitige Unterstützung von STORM, PackageFlow und RPI.
- Live-Temperaturanzeige für APU und SoC sowie 2x-Speicherplatzprüfung auf /user, /mnt/ext0, /mnt/usb0 und /mnt/usb1.
- Drei DualShock-4-Tabs für Aufgabenwarteschlange, lokalen USB-PKG-Browser und den Netzwerk-Katalog von PC SENDER.
- Flüssige 1080p-60-FPS-Oberfläche im STORM-HYPER-VELVET-Stil mit Schriftarten-Cache und 16 Sprachen.

Laden Sie die .pkg-Datei aus den Releases herunter, kopieren Sie sie auf ein exFAT- oder FAT32-USB-Laufwerk und installieren Sie sie auf der PS4 über GoldHEN Package Installer.

</div>

</details>

<details>
<summary><strong>English</strong></summary>

<div>

**Native PlayStation 4 network PKG installer with a 1080p 60 FPS UI, auto-discovery, live APU/SoC thermals, USB browser, and PC catalog.**

- High-speed multithreaded HTTP server handling up to 8 concurrent connections with per-connection buffer isolation.
- UDP beacon 12814 auto-discovery with simultaneous STORM, PackageFlow, and Remote Package Installer protocol support.
- Live APU and SoC thermal telemetry alongside 2x free-space preflight checks across /user, /mnt/ext0, and USB drives.
- Three DualShock 4 tabs for task queue management, local USB PKG browsing, and live PC SENDER catalog access.
- Smooth 1080p 60 FPS STORM HYPER VELVET software UI with glyph caching and automatic 16-language Orbis OS detection.

Download the .pkg file from Releases, copy it to the root of an exFAT or FAT32 USB drive, and install via GoldHEN Debug Settings Package Installer on PS4.

</div>

</details>

<details>
<summary><strong>Español</strong></summary>

<div>

**Instalador nativo de PKG en red para PlayStation 4 con interfaz 1080p a 60 FPS, detección automática, temperaturas APU/SoC, explorador USB y catálogo PC.**

- Servidor HTTP multihilo de hasta 8 conexiones simultáneas con aislamiento de búfer por cada solicitud.
- Autodescubrimiento UDP en el puerto 12814 y compatibilidad simultánea con los protocolos STORM, PackageFlow y RPI.
- Telemetría térmica en vivo de APU y SoC junto con comprobación previa de doble espacio (2x) en almacenamiento interno y USB.
- Tres pestañas con DualShock 4 para cola de tareas, explorador USB de PKG locales y catálogo de red de PC SENDER.
- Interfaz por software a 1080p y 60 FPS en estilo STORM HYPER VELVET con caché de glifos y soporte para 16 idiomas.

Descargue el archivo .pkg desde Releases, cópielo a una unidad USB en exFAT o FAT32 e instálelo en su PS4 mediante Package Installer en GoldHEN.

</div>

</details>

<details>
<summary><strong>Français</strong></summary>

<div>

**Installateur réseau natif de PKG pour PlayStation 4 avec interface 1080p 60 FPS, découverte auto, températures APU/SoC, navigateur USB et catalogue PC.**

- Serveur HTTP multithread gérant jusqu'à 8 connexions simultanées avec allocation de tampon dédiée par requête.
- Découverte automatique par balise UDP 12814 et prise en charge simultanée des protocoles STORM, PackageFlow et RPI.
- Télémétrie thermique APU/SoC en direct et vérification préalable d'espace double (2x) sur stockage interne, étendu et USB.
- Trois onglets DualShock 4 pour la file d'attente, le navigateur USB de PKG locaux et le catalogue réseau PC SENDER.
- Interface logicielle 1080p 60 FPS au style STORM HYPER VELVET avec cache de glyphes et détection de 16 langues.

Téléchargez le fichier .pkg depuis Releases, copiez-le sur une clé USB exFAT ou FAT32 et installez-le sur PS4 via le Package Installer de GoldHEN.

</div>

</details>

<details>
<summary><strong>Italiano</strong></summary>

<div>

**Installer di rete nativo PKG per PlayStation 4 con interfaccia 1080p 60 FPS, rilevamento automatico, temperature APU/SoC, browser USB e catalogo PC.**

- Server HTTP multithread fino a 8 connessioni simultanee con allocazione dedicata del buffer per ogni richiesta.
- Rilevamento automatico UDP sulla porta 12814 e compatibilità simultanea con i protocolli STORM, PackageFlow e RPI.
- Telemetria termica APU e SoC in tempo reale e controllo preventivo di spazio doppio (2x) su archiviazione interna, esterna e USB.
- Tre schede DualShock 4 per coda attività, browser USB per PKG locali e catalogo di rete PC SENDER.
- Interfaccia software a 1080p e 60 FPS in stile STORM HYPER VELVET con cache dei glifi e supporto per 16 lingue.

Scarica il file .pkg da Releases, copialo su una chiavetta USB exFAT o FAT32 e installalo su PS4 tramite Package Installer di GoldHEN.

</div>

</details>

<details>
<summary><strong>Português (Brasil)</strong></summary>

<div>

**Instalador nativo de PKG em rede para PlayStation 4 com interface 1080p 60 FPS, autodescoberta, temperaturas APU/SoC, navegador USB e catálogo no PC.**

- Servidor HTTP multithread com até 8 conexões simultâneas e isolamento de buffer por solicitação.
- Descoberta automática via UDP 12814 e compatibilidade simultânea com os protocolos STORM, PackageFlow e RPI.
- Telemetria térmica em tempo real de APU e SoC com verificação prévia de espaço duplo (2x) em armazenamento interno, externo e USB.
- Três abas no DualShock 4 para fila de tarefas, navegador USB de PKGs locais e catálogo de rede do PC SENDER.
- Interface por software em 1080p a 60 FPS no estilo STORM HYPER VELVET com cache de glifos e suporte a 16 idiomas.

Baixe o arquivo .pkg em Releases, copie para um pendrive exFAT ou FAT32 e instale no PS4 pelo Package Installer do GoldHEN.

</div>

</details>

<details>
<summary><strong>Tiếng Việt</strong></summary>

<div>

**Trình cài đặt PKG mạng gốc cho PlayStation 4 với giao diện 1080p 60 FPS, tự động phát hiện, đo nhiệt độ APU/SoC, duyệt USB và danh mục PC.**

- Máy chủ HTTP đa luồng xử lý tối đa 8 kết nối đồng thời với vùng đệm riêng biệt cho từng yêu cầu.
- Tự động phát hiện qua UDP 12814 và hỗ trợ đồng thời các giao thức STORM, PackageFlow cùng Remote Package Installer.
- Theo dõi nhiệt độ APU và SoC theo thời gian thực cùng kiểm tra dung lượng trống gấp đôi (2x) trên bộ nhớ trong và USB.
- Ba thẻ điều khiển DualShock 4 cho hàng đợi tác vụ, trình duyệt PKG trên USB và danh mục mạng PC SENDER.
- Giao diện phần mềm 1080p 60 FPS phong cách STORM HYPER VELVET với bộ nhớ đệm glyph và 16 ngôn ngữ.

Tải tệp .pkg từ mục Releases, chép vào ổ USB định dạng exFAT hoặc FAT32 rồi cài đặt trên PS4 qua Package Installer của GoldHEN.

</div>

</details>

<details>
<summary><strong>Беларуская</strong></summary>

<div>

**Натыўны сеткавы ўсталёўшчык PKG для PlayStation 4 з інтэрфейсам 1080p 60 FPS, тэлеметрыяй APU/SoC, USB-браўзерам і каталогам ПК.**

- Шматпаточны HTTP-сервер да 8 адначасовых злучэнняў з асобным вылучэннем буфера на кожны запыт.
- Аўтавыяўленне па UDP-маяку 12814 і адначасовая падтрымка пратаколаў STORM, PackageFlow і RPI.
- Жывы маніторынг тэмператур APU і SoC і праверка падвойнага вольнага месца (2x) на /user, /mnt/ext0 і USB.
- Тры ўкладкі кіравання DualShock 4: чарга задач, убудаваны USB-браўзер PKG і сеткавы каталог ПК SENDER.
- Інтэрфейс 1080p 60 FPS у стылі STORM HYPER VELVET з кэшам гліфаў і падтрымкай 16 моў.

Спампуйце файл .pkg са старонкі Releases, скапіруйце на USB-назапашвальнік (exFAT/FAT32) і ўсталюйце праз Package Installer у GoldHEN на PS4.

</div>

</details>

<details>
<summary><strong>Русский</strong></summary>

<div>

**Нативный сетевой установщик PKG для PlayStation 4 с интерфейсом 1080p 60 FPS, автообнаружением, мониторингом температур APU/SoC, браузером USB и каталогом ПК.**

- Многопоточный HTTP-сервер с пулом до 8 одновременных соединений и динамическим выделением буфера на каждый запрос.
- Автообнаружение по UDP-маяку 12814 и одновременная поддержка протоколов STORM, PackageFlow и Remote Package Installer.
- Живой мониторинг температур APU и SoC с проверкой двойного свободного места (2x) на /user, /mnt/ext0, /mnt/usb0 и /mnt/usb1.
- Три вкладки управления DualShock 4: очередь задач, встроенный USB-браузер локальных PKG и сетевой каталог ПК SENDER.
- Плавный интерфейс 1080p 60 FPS в стиле STORM HYPER VELVET с кэшем глифов и поддержкой 16 языков.

Скачайте файл .pkg из раздела Releases, скопируйте его на USB-накопитель (exFAT или FAT32) и установите на PS4 через Package Installer в GoldHEN.

</div>

</details>

<details>
<summary><strong>Українська</strong></summary>

<div>

**Нативний мережевий інсталятор PKG для PlayStation 4 з інтерфейсом 1080p 60 FPS, автовиявленням, моніторингом температур APU/SoC, браузером USB і каталогом ПК.**

- Багатопотоковий HTTP-сервер до 8 одночасних з'єднань з окремим буфером для кожного підключення.
- Автовиявлення через UDP-маяк 12814 і одночасна підтримка протоколів STORM, PackageFlow та Remote Package Installer.
- Живий моніторинг температур APU і SoC разом із перевіркою подвійного вільного місця (2x) на /user, /mnt/ext0 і USB-накопичувачах.
- Три вкладки керування DualShock 4: черга завдань, вбудований USB-браузер PKG і мережевий каталог ПК SENDER.
- Плавний інтерфейс 1080p 60 FPS у стилі STORM HYPER VELVET з кешем гліфів та підтримкою 16 мов.

Завантажте файл .pkg зі сторінки Releases, скопіюйте на USB-накопичувач (exFAT або FAT32) і встановіть на PS4 через Package Installer у GoldHEN.

</div>

</details>

<details>
<summary><strong>اردو</strong></summary>

<div dir="rtl">

**1080p 60 FPS انٹرفیس، آٹو ڈسکوری، لائیو APU/SoC درجہ حرارت، USB براؤزر اور PC کیٹلاگ کے ساتھ PlayStation 4 کے لیے مقامی نیٹ ورک PKG انسٹالر۔**

- فی کنکشن بفر علیحدگی کے ساتھ 8 بیک وقت کنکشنز سنبھالنے والا تیز رفتار ملٹی تھریڈڈ HTTP سرور۔
- UDP بیکن 12814 آٹو ڈسکوری اور STORM، PackageFlow اور RPI پروٹوکولز کی بیک وقت معاونت۔
- براہ راست APU اور SoC درجہ حرارت کی نگرانی اور اندرونی، بیرونی اور USB اسٹوریج پر 2x خالی جگہ کی جانچ۔
- ٹاسک قطار، مقامی USB PKG براؤزر اور PC SENDER نیٹ ورک کیٹلاگ کے لیے DualShock 4 کے تین ٹیبز۔
- گلف کیشنگ اور 16 زبانوں کی خودکار شناخت کے ساتھ ہموار 1080p 60 FPS STORM HYPER VELVET انٹرفیس۔

Releases سے .pkg فائل ڈاؤن لوڈ کریں، exFAT یا FAT32 USB ڈرائیو میں کاپی کریں اور PS4 پر GoldHEN Package Installer کے ذریعے انسٹال کریں۔

</div>

</details>

<details>
<summary><strong>العربية</strong></summary>

<div dir="rtl">

**مثبت حزم PKG شبكي أصلي لجهاز PlayStation 4 بواجهة 1080p 60 FPS ومراقبة حرارة APU و SoC ومتصفح USB وكتالوج الحاسوب.**

- خادم HTTP متعدد الخيوط حتى 8 اتصالات متزامنة مع عزل الذاكرة لكل اتصال.
- اكتشاف تلقائي عبر UDP على المنفذ 12814 مع توافق كامل لبروتوكولات STORM و PackageFlow و RPI.
- قراءة مباشرة لحرارة APU و SoC وفحص المساحة المزدوجة 2x عبر التخزين الداخلي والمحركات الخارجية.
- ثلاث تبويبات تحكم عبر DualShock 4 لقائمة المهام ومتصفح USB وكتالوج الحاسوب.
- واجهة 1080p بمعدل 60 إطارا في الثانية بنمط STORM HYPER VELVET مع دعم 16 لغة.

قم بتنزيل ملف .pkg من صفحة الإصدارات، انسخه إلى ذاكرة USB بصيغة exFAT أو FAT32، ثم ثبته عبر GoldHEN Package Installer على PS4.

</div>

</details>

<details>
<summary><strong>हिन्दी</strong></summary>

<div>

**1080p 60 FPS इंटरफेस, ऑटो-डिस्कवरी, लाइव APU/SoC तापमान, USB ब्राउजर और PC कैटलॉग के साथ PlayStation 4 के लिए नेटिव नेटवर्क PKG इंस्टॉलर।**

- प्रति कनेक्शन बफर आइसोलेशन के साथ 8 समवर्ती कनेक्शन तक संभालने वाला मल्टी-थ्रेडेड HTTP सर्वर।
- UDP बीकन 12814 ऑटो-डिस्कवरी और STORM, PackageFlow तथा RPI प्रोटोकॉल का एक साथ समर्थन।
- लाइव APU और SoC तापमान टेलीमेट्री तथा /user, /mnt/ext0 और USB ड्राइव पर 2x खाली स्थान जांच।
- टास्क कतार, लोकल USB PKG ब्राउजर और PC SENDER नेटवर्क कैटलॉग के लिए तीन DualShock 4 टैब।
- ग्लिफ कैशिंग और 16 भाषाओं के समर्थन के साथ स्मूथ 1080p 60 FPS STORM HYPER VELVET इंटरफेस।

Releases से .pkg फाइल डाउनलोड करें, exFAT या FAT32 USB ड्राइव में कॉपी करें, और PS4 पर GoldHEN Package Installer से इंस्टॉल करें।

</div>

</details>

<details>
<summary><strong>বাংলা</strong></summary>

<div>

**1080p 60 FPS ইন্টারফেস, APU/SoC তাপমাত্রা পর্যবেক্ষণ, USB ব্রাউজার এবং পিসি ক্যাটালগসহ PlayStation 4-এর নেটিভ নেটওয়ার্ক PKG ইনস্টলার।**

- প্রতিটি কানেকশনের জন্য পৃথক বাফারসহ সর্বোচ্চ 8টি সমান্তরাল HTTP থ্রেড সমর্থিত সার্ভার।
- UDP 12814 অটো-ডিসকভারি এবং STORM, PackageFlow ও RPI প্রোটোকলের পূর্ণ সামঞ্জস্য।
- লাইভ APU/SoC তাপমাত্রা মনিটরিং এবং /user, /mnt/ext0 ও USB ড্রাইভে 2x ফাঁকা জায়গা যাচাই।
- টাস্ক কিউ, লোকাল USB ব্রাউজার এবং পিসি ক্যাটালগের জন্য DualShock 4 চালিত তিনটি ট্যাব।
- 16টি ভাষার সমর্থন ও গ্লিফ ক্যাশসহ মসৃণ 1080p 60 FPS STORM HYPER VELVET ইন্টারফেস।

Releases থেকে .pkg ফাইলটি ডাউনলোড করে exFAT বা FAT32 USB ড্রাইভে কপি করুন এবং PS4-এ GoldHEN Package Installer দিয়ে ইনস্টল করুন।

</div>

</details>

<details>
<summary><strong>日本語</strong></summary>

<div>

**1080p 60 FPSのUI、自動検出、APU/SoC温度監視、USBブラウザ、PCカタログを備えたPlayStation 4ネイティブのネットワークPKGインストーラーです。**

- 接続ごとにバッファを確保し、最大8本の同時接続を処理するマルチスレッドHTTPサーバーを搭載。
- UDP 12814による自動検出に対応し、STORM・PackageFlow・RPIの各プロトコルを同時にサポート。
- APUおよびSoCのリアルタイム温度監視と、内部・拡張・USBストレージに対する2倍空き容量チェックを実行。
- DualShock 4のL2/R2で、タスクキュー・ローカルUSB PKGブラウザ・PC SENDERネットワークカタログを切り替え可能。
- グリフキャッシュと16言語の自動検出を備えた滑らかな1080p 60 FPSのSTORM HYPER VELVET UIを採用。

Releasesから.pkgファイルをダウンロードし、exFATまたはFAT32のUSBドライブにコピーしてPS4のGoldHEN Package Installerからインストールしてください。

</div>

</details>

<details>
<summary><strong>简体中文</strong></summary>

<div>

**面向 PlayStation 4 的原生网络 PKG 安装器，具备 1080p 60 FPS 界面、自动发现、APU/SoC 温度监控、USB 浏览与电脑目录功能。**

- 多线程 HTTP 服务器支持最多 8 个并发连接，并为每个连接独立分配缓冲区以避免内存竞争。
- 支持 UDP 12814 自动发现信标，并同时兼容 STORM、PackageFlow 与 Remote Package Installer 协议。
- 实时监控 APU 与 SoC 温度，并在 /user、/mnt/ext0 及 USB 驱动器上执行 2 倍可用空间预检。
- 通过 DualShock 4 手柄 L2/R2 在任务队列、本地 USB PKG 浏览器与 PC SENDER 网络目录三个标签页间切换。
- 采用 STORM HYPER VELVET 风格的 1080p 60 FPS 软件渲染界面，内置字形缓存与 16 种语言自动识别。

从 Releases 页面下载 .pkg 文件并复制到 exFAT 或 FAT32 格式的 U 盘根目录，在 PS4 的 GoldHEN Package Installer 中安装即可。

</div>

</details>
