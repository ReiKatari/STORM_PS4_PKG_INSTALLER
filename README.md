<h1 align="center">STORM PS4 PKG INSTALLER</h1>

<p align="center">
  <img src="logo.png" alt="STORM PS4 PKG INSTALLER" width="180" />
</p>

<p align="center">
  Нативный сетевой установщик и менеджер пакетов PKG для PlayStation 4 с аппаратным ускорением интерфейса, автообнаружением консоли, мониторингом температур и томов, браузером USB, каталогом ПК и поддержкой всех актуальных системных прошивок.
</p>

---

## **Основные возможности**

- **Высокоскоростной многопоточный HTTP-сервер**: Динамическое выделение буфера на соединение и пул до 8 одновременных потоков исключают гонки памяти и обеспечивают стабильный прием очередей.
- **Автоматическое обнаружение и расширенный API**: UDP-маяк `12814` (`STORM_PS4_DISCOVER`), `/api/discover` и `/system/info` возвращают IP-адрес, модель, прошивку, температуру APU и SoC, активный том по умолчанию и список всех подключенных накопителей.
- **Совместимость с протоколами**: Одновременная поддержка `STORM` (`12813`), `PackageFlow` (`12801`) и `RPI` (`12800`) с прямой связкой с десктопной и мобильной версиями `STORM PS4 PKG SENDER`.
- **Телеметрия температур и томов**: Живой индикатор температур APU и SoC (зеленый, янтарный, красный) и предварительная проверка двойного свободного места (`2x`) на `/user` и `/mnt/ext0`.
- **Три вкладки управления DualShock 4**: Переключение клавишами `L2` и `R2` между очередью задач (пауза, продолжение, остановка, удаление, очистка завершенных), встроенным браузером локальных PKG на USB (`/mnt/usb0`, `/mnt/usb1`) и сетевым каталогом активного ПК `SENDER` (`/api/catalog`).
- **Удаленное управление консолью**: Безопасные API-команды запуска и остановки приложений (`/api/launch`, `/api/kill_app`), экранных уведомлений (`/api/notify`), питания (`/api/power`: перезагрузка, выключение, режим покоя), очистки завершенных задач (`/api/tasks/clear_finished`) и флага перезаписи (`overwrite`).
- **Точное определение прошивки, патчей и языка**: Корректное чтение структуры `OrbisKernelSwVersion`, проверка наличия установленного патча (`hasPatch`) для каждого приложения и автоматическая загрузка модуля `SystemService` для точного определения системного языка.
- **Плавный интерфейс и локализация**: Кэш глифов шрифтов, предрендеренный фон 1920x1080, полная выборка буфера DualShock 4 и поддержка 6 встроенных языков интерфейса.

---

## **Визуальный обзор**

<p align="center">
  <img src="STORM%20PS4%20PKG%20INSTALLER/sce_sys/icon0.png" alt="Иконка STORM PS4 PKG INSTALLER" width="220" />
  <img src="STORM%20PS4%20PKG%20INSTALLER/sce_sys/pic0.png" alt="Оформление меню PlayStation 4" width="380" />
  <img src="STORM%20PS4%20PKG%20INSTALLER/sce_sys/pic1.png" alt="Фоновый экран запуска на PlayStation 4" width="380" />
</p>

---

## **Сетевые порты и API**

| Порт | Протокол | Назначение |
| --- | --- | --- |
| `12814` | UDP | Автообнаружение консоли в локальной сети (`STORM_PS4_DISCOVER`) |
| `12813` | TCP / HTTP | Основной API `STORM`, телеметрия температур, очередь задач, запуск, питание, уведомления и сохранения |
| `12801` | TCP / HTTP | Совместимость с протоколом `PackageFlow` (`/apps/list`, `/apps/remove`) |
| `12800` | TCP / HTTP | Совместимость с протоколом `Remote Package Installer` |

---

## **Установка на консоль**

1. Скачайте файл `STORM_PS4_PKG_INSTALLER_<версия>.pkg` из раздела **Releases** на странице репозитория.
2. Скопируйте пакет в корень USB-накопителя (формат `exFAT` или `FAT32`).
3. На консоли PlayStation 4 с активным `GoldHEN` откройте `Debug Settings`, выберите `Game` и затем `Package Installer`.
4. Установите `STORM_PS4_PKG_INSTALLER_<версия>.pkg` и запустите приложение из главного меню консоли.
5. Для высокоскоростной отправки игр, работы с сохранениями, бэкпортов, потокового чтения архивов и загрузки с порталов используйте **STORM PS4 PKG SENDER** на ПК или Android.

---

## **Управление с контроллера DualShock 4**

- **L2 / R2**: Переключение между вкладками очереди задач, USB-браузера и каталога ПК `SENDER`.
- **Крестовина влево / вправо**: Переключение языка интерфейса.
- **Крестовина вверх / вниз**: Навигация по списку задач, файлов USB или игр из каталога.
- **Крест (X)**: Открытие меню действий для выбранной задачи или запуск локальной установки.
- **Квадрат**: Обновление сетевой информации, температур, списка USB и статуса подключений.
- **Options**: Выход в системное меню PlayStation 4.

---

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
- **বাংলা**: মাল্টি-থ্রেডেড HTTP সার্ভার, APU/SoC তাপমাত্রা, দ্বিগুণ স্থান যাচাই, DualShock 4 ট্যাব (সারি, USB, PC ক্যাটালগ) এবং রিমোট কন্ট্রোল API সহ PS4 নেটিভ নেটওয়ার্ক PKG ইনস্টলার।
- **日本語**: 最大8接続のHTTPサーバー、APU/SoC温度表示、2倍空き容量チェック、キュー/USB/PCカタログ切替タブ、リモート制御APIを備えたPS4ネイティブPKGインストーラーです。
- **简体中文**: 原生 PS4 网络 PKG 安装器，具备 8 并发 HTTP 服务、APU/SoC 温度监控、2 倍空间校验、DualShock 4 三标签页（队列、USB 浏览、电脑目录）与远程控制 API。

</details>

---

## **Благодарности**

- **OpenOrbis PS4 Toolchain** за открытый кросс-компилятор, системные заголовки и инструментарий сборки пакетов PlayStation 4.
- **libjbc** за библиотеку безопасной работы с привилегиями пользовательского пространства.
- **stb_truetype** и **stb_image** за компактный рендеринг шрифтов и декодирование графики.
- **GoldHEN** и **flatz** (Remote Package Installer) за развитие экосистемы и протоколов сетевой установки на PlayStation 4.
- **DerMensch34** за подробный баг-репорт и диагностику работы на консоли PS4 Slim.
- **STORM TEAM** за единый дизайн и инфраструктуру экосистемы приложений.
