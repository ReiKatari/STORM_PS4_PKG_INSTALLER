> 💡 **Релиз 2.2.0** - *Полный переход нативного 1080p 60 FPS интерфейса PlayStation 4 на единый дизайн STORM MONOLITH (13 тем со светлой STORM DAY по умолчанию, 13 акцентов, 4-сторонние 1px фаски панелей, двойное радиальное студийное свечение и 22x22 px оптическое поле точек), выпуск фонового GoldHEN PRX-демона storm_bg_daemon.prx для приема PKG по порту 12813 через SceShellUI во время запущенных игр с автоматической координацией Monitor Mode (индикатор PRX BG :12813 в шапке), событийно-управляемый HTTP-сервер с низкими задержками на select(), безопасный жизненный цикл PS4 (ON_PAUSE / ON_RESUME / APP_STOP) с сохранением загрузок SceBgft, живой расчет MB/s и ETA, исправление param.sfo (02.20) и усиление надежности C++.*

---

<details>
<summary><b>Deutsch</b></summary>

### Wichtige Änderungen und Verbesserungen

- **STORM MONOLITH auf PS4 (1080p 60 FPS)**: 13 Themen mit `STORM DAY` als Standard (`L3`), 13 Akzente (`R3` mit neuem Studio-Radialglow-Hintergrund), `DrawMonolithPanel` mit 4-seitigen 1px-Fasen und 22x22-px-Punktfeld, satinierte Kopf- und Fußleiste (`a=224`), normale Satzschreibung in allen 16 Sprachen, zentrierte Datenzellen, `#000000`-WCAG-Kontrast auf hellen Themen sowie Live-Anzeige von `MB/s`, `ETA`, 8px-Fortschrittsbalken und `[NET Online:12813]`/`[BGFT | PC]`-Status-Pills.
- **Sicherer PS4-Lebenszyklus und persistente SceBgft-Warteschlange**: Dynamisch geladenes `sceSystemServiceReceiveEvent` (`ON_PAUSE` pausiert Video-Flip ohne Abbruch laufender BGFT-Downloads, `ON_RESUME` aktualisiert IP, Telemetrie und Pad, `APP_STOP` beendet sauber ohne laufende BGFT-Aufgaben abzubrechen), plus Speicherung/Wiederherstellung aktiver BGFT-Tasks über `/data/sppi_tasks.dat`.
- **GoldHEN PRX-Hintergrunddaemon und select()-HTTP-Server**: Neues Release-Asset `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) für den PKG-Empfang über `:12813` während laufender Spiele, automatische Monitor-Mode-Koordination mit `[PRX BG :12813]`-Header-Badge sowie ereignisgesteuerter `select()`-HTTP-Server mit geringer Latenz.
- **SFO und C++-Zuverlässigkeit**: Binäre `param.sfo`-Korrektur (`APP_VER`/`VERSION` = `02.20`), vollständige `s_bgftMutex`-Serialisierung aller `sceBgftService*`-Aufrufe, sicheres Warten auf Hintergrundjobs vor `delete installer`, UTF-8-sichere 128-Byte-Titel, Speicherplatzprüfung vor BGFT-Registrierung, `0x80990088`-Abschluss-Erkennung, automatischer DualShock-4-Reconnect, periodisches `sceNetCtlGetInfo`, `libjbc` `-ENOSYS`-Fallback, SSL-freier `HttpHelper`-Fallback, RTL-`DrawTextClipped`-Shaping, `alignas(16)`-BGFT-Heap und GoldHEN-SDK-Abfrage via Syscall 500.

</details>

<details>
<summary><b>English</b></summary>

### Key changes and improvements

- **STORM MONOLITH native PS4 UI (1080p 60 FPS)**: Upgraded to all 13 canonical themes (`STORM DAY` default via `L3`), 13 accents (`R3` rebuilding the prebaked dual radial studio glow + 22x22 px optical dot-field), `DrawMonolithPanel` with 4-directional 1px bevels and inner top sheen, frosted translucent header/footer (`a=224`), Sentence-case column headers/statuses/categories across all 16 languages, horizontally centered body cells and `72x72` icons, `#000000` WCAG contrast on light themes, live `MB/s` and `ETA` telemetry (`speed_bps`/`eta_sec` in JSON), `8px` framed progress bars, and compact `[NET Online:12813]` + `[BGFT: N | PC: <ip>]` header status pills.
- **Safe PS4 lifecycle and persistent SceBgft background queue**: Dynamically resolved `sceSystemServiceReceiveEvent` handling `ON_PAUSE` (suspending rendering/video flip while `SceBgft` keeps downloading natively in PS4 Notifications), `ON_RESUME`, and `APP_STOP`, plus persistent active BGFT task saving/recovery via `/data/sppi_tasks.dat` so reopened sessions immediately resume displaying active PS4 background downloads.
- **GoldHEN PRX background daemon and select() HTTP server**: Added the `STORM_BG_DAEMON_2.2.0.prx` release asset (`[NPXS20001]` `SceShellUI`) to accept PKG requests over `:12813` while another game is running, automatic `:12813` Monitor Mode coordination displaying the `PRX BG :12813` header pill when active, and an event-driven `select()` low-latency HTTP server loop.
- **SFO and C++ reliability hardening**: Fixed binary `sce_sys/param.sfo` `APP_VER`/`VERSION` to `02.20`, serialized all `sceBgftService*` APIs under `s_bgftMutex`, eliminated shutdown UAF by waiting for `s_activeBgJobs == 0` before deleting `Installer`, expanded titles to UTF-8-safe 128 bytes, added `SystemInfo_CheckHasEnoughSpace` before BGFT registration, improved `0x80990088` completion detection, added periodic IP refresh + `ON_RESUME` refresh, DualShock 4 disconnect recovery, safe `-ENOSYS` fallback in `libjbc`, graceful `s_sslCtxId < 0` handling in `HttpHelper`, RTL-aware `Font::DrawTextClipped` + exact alpha rounding, `alignas(16)` `bgftHeap`, and GoldHEN syscall 500 version query.

</details>

<details>
<summary><b>Español</b></summary>

### Cambios clave y mejoras

- **Interfaz nativa PS4 STORM MONOLITH (1080p 60 FPS)**: 13 temas con `STORM DAY` por defecto (`L3`), 13 acentos (`R3` reconstruye el brillo radial de estudio y la trama de puntos 22x22 px), paneles `DrawMonolithPanel` con bisel de 4 lados de 1px, cabecera y pie esmerilados (`a=224`), encabezados y estados en formato oración en los 16 idiomas, celdas centradas, contraste `#000000` en temas claros, velocidad `MB/s` y `ETA` en vivo, barra de progreso de `8px` con marco y píldoras `[NET Online:12813]` y `[BGFT | PC]`.
- **Ciclo de vida PS4 seguro y cola persistente SceBgft**: Manejo dinámico de `sceSystemServiceReceiveEvent` (`ON_PAUSE`, `ON_RESUME`, `APP_STOP`) sin interrumpir descargas en curso y recuperación automática de tareas activas mediante `/data/sppi_tasks.dat`.
- **Demonio PRX GoldHEN, servidor HTTP select() y fiabilidad C++**: Nuevo recurso `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) para recibir PKG en `:12813` mientras se ejecuta otro juego, coordinación automática de Monitor Mode con insignia `PRX BG :12813`, servidor HTTP de baja latencia basado en `select()`, corrección binaria de `param.sfo` (`02.20`), serialización `s_bgftMutex`, drenaje seguro antes de liberar `Installer`, comprobación de espacio y consulta GoldHEN syscall 500.

</details>

<details>
<summary><b>Français</b></summary>

### Changements clés et améliorations

- **Interface native PS4 STORM MONOLITH (1080p 60 FPS)**: 13 thèmes avec `STORM DAY` par défaut (`L3`), 13 accents (`R3` régénère le halo radial studio et la trame optique 22x22 px), panneaux `DrawMonolithPanel` à biseaux 1px sur 4 côtés, en-tête et pied translucides (`a=224`), casse de phrase sur les 16 langues, cellules centrées, contraste `#000000` sur thèmes clairs, débit `MB/s` et `ETA` en direct, barre `8px` encadrée et badges `[NET Online:12813]` + `[BGFT | PC]`.
- **Cycle de vie PS4 sûr et reprise SceBgft**: Gestion dynamique de `sceSystemServiceReceiveEvent` (`ON_PAUSE`, `ON_RESUME`, `APP_STOP`) laissant `SceBgft` poursuivre en arrière-plan et reprise automatique via `/data/sppi_tasks.dat`.
- **Démon PRX GoldHEN, serveur HTTP select() et fiabilité C++**: Ajout de `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) pour recevoir des PKG sur `:12813` en cours de jeu, coordination automatique Monitor Mode avec badge `PRX BG :12813`, boucle HTTP faible latence basée sur `select()`, correction binaire `param.sfo` (`02.20`), mutex `s_bgftMutex`, attente de `s_activeBgJobs == 0` et détection GoldHEN syscall 500.

</details>

<details>
<summary><b>Italiano</b></summary>

### Modifiche principali e miglioramenti

- **Interfaccia nativa PS4 STORM MONOLITH (1080p 60 FPS)**: 13 temi con `STORM DAY` predefinito (`L3`), 13 accenti (`R3` rigenera il bagliore radiale e il campo punti 22x22 px), pannelli `DrawMonolithPanel` con smussi 1px su 4 lati, header/footer satinati (`a=224`), intestazioni con maiuscola iniziale sulle 16 lingue, celle centrate, contrasto `#000000` sui temi chiari, velocità `MB/s` ed `ETA` live, barra `8px` incorniciata e badge `[NET Online:12813]` + `[BGFT | PC]`.
- **Ciclo di vita PS4 sicuro e coda persistente SceBgft**: Gestione dinamica di `sceSystemServiceReceiveEvent` (`ON_PAUSE`, `ON_RESUME`, `APP_STOP`) e ripristino dei download attivi da `/data/sppi_tasks.dat`.
- **Demone PRX GoldHEN, server HTTP select() e affidabilità C++**: Nuovo asset `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) per ricevere PKG su `:12813` mentre giochi, coordinamento Monitor Mode automatico con badge `PRX BG :12813`, server HTTP a bassa latenza basato su `select()`, correzione binaria `param.sfo` (`02.20`), mutex `s_bgftMutex`, chiusura sicura e query GoldHEN syscall 500.

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

### Principais alterações e melhorias

- **Interface nativa PS4 STORM MONOLITH (1080p 60 FPS)**: 13 temas com `STORM DAY` padrão (`L3`), 13 destaques (`R3` reconstrói o brilho radial e grade de pontos 22x22 px), painéis `DrawMonolithPanel` com chanfro 1px em 4 lados, cabeçalho/rodapé translúcidos (`a=224`), cabeçalhos e status com inicial maiúscula nos 16 idiomas, células centralizadas, contraste `#000000` em temas claros, `MB/s` e `ETA` ao vivo, barra `8px` emoldurada e badges `[NET Online:12813]` + `[BGFT | PC]`.
- **Ciclo de vida PS4 seguro e fila persistente SceBgft**: Tratamento dinâmico de `sceSystemServiceReceiveEvent` (`ON_PAUSE`, `ON_RESUME`, `APP_STOP`) e recuperação automática de downloads ativos em `/data/sppi_tasks.dat`.
- **Daemon PRX GoldHEN, servidor HTTP select() e confiabilidade C++**: Novo arquivo `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) para receber PKGs na porta `:12813` durante jogos, coordenação automática de Monitor Mode com selo `PRX BG :12813`, servidor HTTP de baixa latência baseado em `select()`, correção `param.sfo` (`02.20`), mutex `s_bgftMutex`, drenagem segura e consulta GoldHEN syscall 500.

</details>

<details>
<summary><b>Tiếng Việt</b></summary>

### Thay đổi và cải tiến chính

- **Giao diện PS4 gốc STORM MONOLITH (1080p 60 FPS)**: 13 chủ đề với `STORM DAY` mặc định (`L3`), 13 màu nhấn (`R3` tái tạo ánh sáng studio và lưới điểm 22x22 px), bảng `DrawMonolithPanel` viền vát 4 cạnh 1px, đầu/chân trang mờ (`a=224`), tiêu đề viết hoa chữ đầu trên đủ 16 ngôn ngữ, căn giữa các cột dữ liệu, tương phản `#000000` trên nền sáng, hiển thị `MB/s` và `ETA` trực tiếp, thanh tiến trình `8px` có khung và huy hiệu `[NET Online:12813]` + `[BGFT | PC]`.
- **Vòng đời PS4 an toàn và hàng đợi SceBgft bền vững**: Xử lý động `sceSystemServiceReceiveEvent` (`ON_PAUSE`, `ON_RESUME`, `APP_STOP`) và khôi phục tác vụ nền qua `/data/sppi_tasks.dat`.
- **Daemon PRX GoldHEN, máy chủ HTTP select() và độ tin cậy C++**: Bổ sung tệp `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) nhận PKG trên cổng `:12813` khi đang chơi game, tự động điều phối Monitor Mode với huy hiệu `PRX BG :12813`, máy chủ HTTP độ trễ thấp dùng `select()`, sửa `param.sfo` (`02.20`), khóa `s_bgftMutex` và truy vấn GoldHEN syscall 500.

</details>

<details>
<summary><b>Беларуская</b></summary>

### Ключавыя змены і паляпшэнні

- **Натыўны інтэрфейс PS4 STORM MONOLITH (1080p 60 FPS)**: 13 тэм са светлай `STORM DAY` па змаўчанні (`L3`), 13 акцэнтаў (`R3` перабудоўвае радыяльнае свячэнне і поле кропак 22x22 px), панэлі `DrawMonolithPanel` з 1px фаскамі з 4 бакоў, паўпразрыстыя шапка і падвал (`a=224`), загалоўкі ў звычайным рэгістры для ўсіх 16 моў, цэнтраваныя ячэйкі, кантраст `#000000` на светлых тэмах, хуткасць `MB/s` і `ETA`, `8px` прагрэс-бар у рамцы і бейджы `[NET Online:12813]` + `[BGFT | PC]`.
- **Бяспечны жыццёвы цыкл PS4 і чарга SceBgft**: Дынамічная апрацоўка `sceSystemServiceReceiveEvent` (`ON_PAUSE`, `ON_RESUME`, `APP_STOP`) і аднаўленне актыўных загрузак з `/data/sppi_tasks.dat`.
- **Фонавы PRX-дэман GoldHEN, HTTP-сервер select() і надзейнасць C++**: Новы файл рэлізу `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) для прыёму PKG праз `:12813` падчас гульняў, аўтаматычная каардынацыя Monitor Mode з індыкатарам `PRX BG :12813`, падзейны HTTP-сервер на `select()` з нізкай затрымкай, выпраўленне `param.sfo` (`02.20`), `s_bgftMutex`, бяспечнае чаканне `s_activeBgJobs == 0` і запыт GoldHEN syscall 500.

</details>

<details>
<summary><b>Русский</b></summary>

### Ключевые изменения и улучшения

- **Нативный 1080p 60 FPS интерфейс STORM MONOLITH**:
  - Все 13 канонических тем со светлой `STORM DAY` по умолчанию (`L3`) и 13 акцентов (`R3` с пересборкой предрендеренного фона с двойным радиальным студийным свечением и оптическим полем точек `22x22 px`), обновленные токены `--st-*` в `assets/design_tokens_ps4.css`.
  - Панели `DrawMonolithPanel` с 4 направленными 1px фасками и внутренним верхним бликом, матовые полупрозрачные шапка и подвал (`a=224`), устранение лишней линии `gridH` поверх нижней фаски строк, Sentence-case заголовки и статусы во всех 16 языках, центрированные ячейки данных и иконки `72x72`, чисто черный `#000000` контраст текста на светлых темах.
  - Живой расчет скорости (`MB/s`) и `ETA` (EMA в `Installer::GetTaskProgress` и поля `speed_bps`/`eta_sec` в `/api/tasks` и `/api/get_task_progress`), `8px` прогресс-бар в рамке и статусные бейджи `[NET Online:12813]` + `[BGFT: N | PC: <ip>]` в шапке.
- **Безопасный жизненный цикл PS4 и фоновая очередь SceBgft**:
  - Динамическая загрузка `sceSystemServiceReceiveEvent` из `libSceSystemService.sprx` с обработкой `ON_PAUSE` (пауза рендеринга/флипа при нажатии кнопки PS без остановки `SceBgft`), `ON_RESUME` и `APP_STOP`.
  - Сохранение и восстановление активных фоновых загрузок BGFT через `/data/sppi_tasks.dat` при старте приложения и сохранение фоновых уведомлений PS4 при выходе.
- **Фоновый PRX-демон GoldHEN и событийно-управляемый HTTP-сервер (`select()`)**:
  - Выпущен плагин `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`), позволяющий принимать запросы на установку PKG по порту `:12813` прямо во время другой запущенной игры на PlayStation 4.
  - Реализована автоматическая координация порта `:12813` в режиме Monitor Mode с отображением индикатора `PRX BG :12813` в шапке при активном PRX-демоне и событийно-управляемая оптимизация HTTP-сервера на базе `select()` с низкими задержками.
- **SFO и усиление надежности C++**:
  - Бинарное исправление `APP_VER` и `VERSION` в `sce_sys/param.sfo` на `02.20` без смещения таблиц.
  - Полная сериализация вызовов `sceBgftService*` под `s_bgftMutex`, строгое ожидание `s_activeBgJobs == 0` до удаления `Installer`, расширение буфера названий до UTF-8-безопасных 128 байт, проверка свободного места перед регистрацией в BGFT, расширенное распознавание завершения при `0x80990088`, периодическое обновление IP и по `ON_RESUME`, автопереподключение DualShock 4 при потере связи, удаление сырого `asm("syscall")` в `libjbc` с возвратом `-ENOSYS`, безопасная инициализация `sceHttpInit` без SSL, RTL-корректный `Font::DrawTextClipped` и точное округление альфы `(ga * color.a + 127) / 255`, `alignas(16)` для `bgftHeap` и опрос версии GoldHEN через syscall 500.

</details>

<details>
<summary><b>Українська</b></summary>

### Ключові зміни та покращення

- **Нативний інтерфейс PS4 STORM MONOLITH (1080p 60 FPS)**: 13 тем зі світлою `STORM DAY` за замовчуванням (`L3`), 13 акцентів (`R3` перебудовує радіальне світіння і точкову сітку 22x22 px), панелі `DrawMonolithPanel` із 4-сторонніми 1px фасками, матові шапка та підвал (`a=224`), заголовки у звичайному регістрі для всіх 16 мов, центровані клітинки, `#000000` контраст на світлих темах, швидкість `MB/s` і `ETA`, `8px` прогрес-бар у рамці та бейджі `[NET Online:12813]` + `[BGFT | PC]`.
- **Безпечний життєвий цикл PS4 та черга SceBgft**: Динамічна обробка `sceSystemServiceReceiveEvent` (`ON_PAUSE`, `ON_RESUME`, `APP_STOP`) і відновлення активних завантажень із `/data/sppi_tasks.dat`.
- **Фоновий PRX-демон GoldHEN, HTTP-сервер select() і надійність C++**: Додано файл релізу `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) для прийому PKG на порт `:12813` під час ігор, автоматична координація Monitor Mode зі статусом `PRX BG :12813`, подієво-керований HTTP-сервер на `select()` із низькою затримкою, виправлення `param.sfo` (`02.20`), `s_bgftMutex`, безпечне завершення та запит GoldHEN syscall 500.

</details>

<details>
<summary><b>اردو</b></summary>

### اہم تبدیلیاں اور بہتریاں

- **PS4 نیٹو انٹرفیس STORM MONOLITH (1080p 60 FPS)**: `STORM DAY` بطور ڈیفالٹ (`L3`) کے ساتھ 13 تھیمز، 13 رنگ (`R3` کے ساتھ ریڈیئل گلو اور 22x22 px ڈاٹ گرڈ)، 4 اطراف 1px بیول والے `DrawMonolithPanel` پینلز، نیم شفاف ہیڈر/فوٹر (`a=224`)، تمام 16 زبانوں میں سینٹنس کیس عنوانات، وسط میں مرتکز سیلز، روشن تھیمز پر `#000000` کنٹراسٹ، لائیو `MB/s` اور `ETA`، `8px` فریمڈ پروگریس بار اور `[NET Online:12813]` + `[BGFT | PC]` بیجز۔
- **محفوظ PS4 لائف سائیکل اور SceBgft قطار**: `sceSystemServiceReceiveEvent` (`ON_PAUSE`، `ON_RESUME`، `APP_STOP`) کی ڈائنامک ہینڈلنگ اور `/data/sppi_tasks.dat` سے فعال ڈاؤن لوڈز کی بحالی۔
- **GoldHEN PRX ڈیمون، select() HTTP سرور اور C++ مضبوطی**: گیمز کے دوران `:12813` پر PKG وصول کرنے کے لیے `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) ریلیز فائل، `PRX BG :12813` بیج کے ساتھ خودکار Monitor Mode ہم آہنگی، کم تاخیر والا `select()` HTTP سرور، `param.sfo` (`02.20`) کی اصلاح، `s_bgftMutex` اور GoldHEN syscall 500۔

</details>

<details>
<summary><b>العربية</b></summary>

### التغييرات والتحسينات الرئيسية

- **واجهة PS4 الأصلية STORM MONOLITH (1080p 60 FPS)**: 13 سمة مع `STORM DAY` افتراضيا (`L3`) و 13 لونا (`R3` يعيد بناء التوهج الشعاعي وشبكة النقاط 22x22 px)، ولوحات `DrawMonolithPanel` بحواف 1px من 4 جهات، ورأس وتذييل شفافين (`a=224`)، وأحرف الجملة في جميع اللغات الـ 16، ومحاذاة وسطية للخلايا، وتباين `#000000` للسمات الفاتحة، ومؤشر `MB/s` و `ETA` الحي، وشريط تقدم `8px` مؤطر، وشارات `[NET Online:12813]` و `[BGFT | PC]`.
- **دورة حياة PS4 الآمنة واستمرارية SceBgft**: معالجة ديناميكية لأحداث `sceSystemServiceReceiveEvent` (`ON_PAUSE`، `ON_RESUME`، `APP_STOP`) واستعادة التنزيلات النشطة من `/data/sppi_tasks.dat`.
- **الخدمة الخلفية PRX لـ GoldHEN وخادم select() ومتانة C++**: إضافة ملف `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) لاستقبال PKG عبر `:12813` أثناء تشغيل الألعاب، والتنسيق التلقائي لوضع المراقبة مع شارة `PRX BG :12813`، وخادم HTTP منخفض الكمون يعتمد على `select()`، وتصحيح `param.sfo` (`02.20`) ومزامنة `s_bgftMutex` و GoldHEN syscall 500.

</details>

<details>
<summary><b>हिन्दी</b></summary>

### मुख्य बदलाव और सुधार

- **PS4 नेटिव इंटरफ़ेस STORM MONOLITH (1080p 60 FPS)**: डिफ़ॉल्ट `STORM DAY` सहित 13 थीम (`L3`), 13 रंग (`R3` पर रेडियल ग्लो व 22x22 px डॉट फ़ील्ड), 4-दिशा 1px बेवल वाले `DrawMonolithPanel`, फ़्रॉस्टेड हेडर/फ़ुटर (`a=224`), सभी 16 भाषाओं में सेंटेंस-केस शीर्षक, केंद्रित डेटा सेल, हल्की थीम पर `#000000` कंट्रास्ट, लाइव `MB/s` व `ETA`, `8px` फ़्रेमयुक्त प्रोग्रेस बार तथा `[NET Online:12813]` + `[BGFT | PC]` पिल।
- **सुरक्षित PS4 जीवनचक्र और SceBgft कतार**: `sceSystemServiceReceiveEvent` (`ON_PAUSE`, `ON_RESUME`, `APP_STOP`) का डायनामिक संचालन और `/data/sppi_tasks.dat` से सक्रिय डाउनलोड की पुनर्प्राप्ति।
- **GoldHEN PRX डेमन, select() HTTP सर्वर और C++ सुदृढ़ता**: गेम चलते समय `:12813` पर PKG पाने हेतु नया `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`), `PRX BG :12813` पिल के साथ स्वतः Monitor Mode समन्वय, लो-लेटेंसी `select()` HTTP सर्वर, `param.sfo` (`02.20`) सुधार, `s_bgftMutex` लॉकिंग और GoldHEN syscall 500।

</details>

<details>
<summary><b>বাংলা</b></summary>

### প্রধান পরিবর্তন ও উন্নতি

- **PS4 নেটিভ ইন্টারফেস STORM MONOLITH (1080p 60 FPS)**: ডিফল্ট `STORM DAY` সহ 13 থিম (`L3`), 13 রঙ (`R3` তে রেডিয়াল গ্লো ও 22x22 px ডট-ফিল্ড), 4-দিক 1px বেভেলযুক্ত `DrawMonolithPanel`, ফ্রস্টেড হেডার/ফুটার (`a=224`), 16 ভাষায় সেন্টেন্স-কেস শিরোনাম, কেন্দ্রবিন্দুতে ডেটা সেল, হালকা থিমে `#000000` কনট্রাস্ট, লাইভ `MB/s` ও `ETA`, `8px` ফ্রেমযুক্ত প্রোগ্রেস বার এবং `[NET Online:12813]` + `[BGFT | PC]` পিল।
- **নিরাপদ PS4 লাইফসাইকেল ও SceBgft সারি**: `sceSystemServiceReceiveEvent` (`ON_PAUSE`, `ON_RESUME`, `APP_STOP`) হ্যান্ডলিং এবং `/data/sppi_tasks.dat` থেকে সক্রিয় ডাউনলোড পুনরুদ্ধার।
- **GoldHEN PRX ডেমন, select() HTTP সার্ভার ও C++ নির্ভরযোগ্যতা**: গেম চলাকালীন `:12813` পোর্টে PKG গ্রহণ করতে নতুন `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`), `PRX BG :12813` ব্যাজসহ স্বয়ংক্রিয় Monitor Mode সমন্বয়, কম-লেটেন্সি `select()` HTTP সার্ভার, `param.sfo` (`02.20`) সংশোধন, `s_bgftMutex` এবং GoldHEN syscall 500।

</details>

<details>
<summary><b>日本語</b></summary>

### 主な変更点と改善

- **PS4 ネイティブ UI STORM MONOLITH (1080p 60 FPS)**: デフォルトの明るい `STORM DAY` を含む 13 テーマ (`L3`)、13 アクセント (`R3` でデュアル放射スタジオグローと 22x22 px ドット背景を再構築)、4 方向 1px ベベルの `DrawMonolithPanel`、半透明ヘッダー/フッター (`a=224`)、全 16 言語のセンテンスケース見出し、中央揃えデータセル、ライトテーマでの `#000000` コントラスト、リアルタイム `MB/s`・`ETA`、枠付き `8px` プログレスバー、`[NET Online:12813]` + `[BGFT | PC]` バッジを実装。
- **安全な PS4 ライフサイクルと SceBgft 継続**: `sceSystemServiceReceiveEvent` (`ON_PAUSE`/`ON_RESUME`/`APP_STOP`) の動的解決によりバックグラウンドダウンロードを阻害せず、`/data/sppi_tasks.dat` による再起動後の自動復帰に対応。
- **GoldHEN PRX デーモン・select() HTTP サーバー・C++ 信頼性強化**: ゲーム実行中でも `:12813` で PKG を受け取れる `STORM_BG_DAEMON_2.2.0.prx` (`[NPXS20001]` `SceShellUI`) を追加し、`PRX BG :12813` バッジ表示を含む自動 Monitor Mode 連携と低遅延 `select()` HTTP ループ、`param.sfo` (`02.20`) 修正、`s_bgftMutex` 直列化および syscall 500 を実装。

</details>

<details>
<summary><b>简体中文</b></summary>

### 主要更新与改进

- **PS4 原生 STORM MONOLITH 界面 (1080p 60 FPS)**: 升级至全部 13 套主题并默认启用浅色 `STORM DAY` (`L3`)、13 种强调色 (`R3` 同步重建双径向工作室光晕与 22x22 px 点阵背景)、四向 1px 斜面面板 `DrawMonolithPanel`、半透明磨砂页眉页脚 (`a=224`)、全 16 语言句首大写表头与状态、居中数据单元格、浅色主题纯黑 `#000000` 对比度、实时 `MB/s` 与 `ETA`、`8px` 边框进度条以及页眉 `[NET Online:12813]` + `[BGFT | PC]` 状态胶囊。
- **安全的 PS4 生命周期与 SceBgft 后台恢复**: 动态解析 `sceSystemServiceReceiveEvent` 处理 `ON_PAUSE` / `ON_RESUME` / `APP_STOP`，并在 `/data/sppi_tasks.dat` 持久化与恢复仍在运行的后台下载任务。
- **GoldHEN PRX 后台守护进程、select() HTTP 服务器与 C++ 加固**: 新增 `STORM_BG_DAEMON_2.2.0.prx` 发布文件（`[NPXS20001]` `SceShellUI`），可在运行其他游戏时通过 `:12813` 接收 PKG，并在页眉显示 `PRX BG :12813` 自动协同 Monitor Mode；新增基于 `select()` 的低延迟事件驱动 HTTP 循环、`param.sfo` (`02.20`) 修正、`s_bgftMutex` 加锁及 syscall 500 GoldHEN 查询。

</details>

---

<details>
<summary><b>📦 Файлы и вложения к релизу (нажмите, чтобы развернуть)</b></summary>

- 📁 **Прикрепленные файлы**: Пакет `STORM_PS4_PKG_INSTALLER_2.2.0.pkg`, фоновый плагин `STORM_BG_DAEMON_2.2.0.prx` и файл контрольных сумм `SHA256SUMS.txt` доступны в секции **Assets** ниже.
- 🛡️ **Контроль целостности**: Пакет и плагин PRX собраны из официального исходного кода через GitHub Actions с OpenOrbis PS4 Toolchain.
- 💻 **Установка**: Скачайте `STORM_PS4_PKG_INSTALLER_2.2.0.pkg` и установите на PlayStation 4 через GoldHEN Debug Settings или `STORM PS4 PKG SENDER`; для приема PKG во время запущенных игр скопируйте `STORM_BG_DAEMON_2.2.0.prx` в `/data/GoldHEN/plugins/storm_bg_daemon.prx` и включите в `/data/GoldHEN/plugins.ini` под `[NPXS20001]` (или установите в 1 клик через `STORM PS4 PKG SENDER`).

</details>
