> **Релиз 2.1.1** - *Комплексное исправление интерфейса, локализации, сетевого стека HTTP, прогресса BGFT, стабильности и производительности 60 FPS для PlayStation 4: синтез векторных глифов △/□/○, перевод всех статусов (ПАУЗА, ОСТАНОВЛЕНО, НА USB, НА ПК, X - УСТАНОВИТЬ, X - В ОЧЕРЕДЬ, ПО, КБ/МБ/ГБ), переименование колонки в СТАТУС, корректный netPoolId в sceHttpInit, таймауты и проверка HTTP-кодов, фикс перепутанных полей прогресса BGFT, защита от зависаний, фоновый поток телеметрии и USB-сканирования, чистый выход по OPTIONS и автоочистка временных файлов.*

---

<details>
<summary><b>Deutsch</b></summary>

### Wichtige Änderungen und Verbesserungen

- **Gestochen scharfe DS4-Symbole und 100% Lokalisierung**: 4x4-supersampelte Vektorglyphen für `△`, `□` und `○` in `Century Gothic`, vollständige Übersetzung aller Status (`PAUSIERT`, `GESTOPPT`, `AUF USB`, `AUF PC`, `X - INSTALLIEREN`, `X - WARTESCHLANGE`), Spaltenkopf `STATUS` und `DrawTextClipped` gegen Überläufe.
- **Stabiler HTTP-Stack und BGFT-Fortschritt**: Gültiger `netPoolId` für `sceHttpInit`, Zeitlimits (5s/15s) und Statuscode-Prüfung für alle Anfragen, Korrektur der vertauschten Felder `transferredTotal` / `lengthTotal` sowie Auflösung von `reservedTaskId` (`80000+`).
- **60-FPS-Performance und Stabilität**: Hintergrund-Threads für Telemetrie, BGFT-Status und USB-Scans, `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, strenges JSON-Key-Parsing, Cache-Bereinigung für Icons und sauberes Beenden über `OPTIONS`.

### Vollständige Liste der Änderungen

- Synthese von `△` (`U+25B3`), `□` (`U+25A1`) und `○` (`U+25CB`) im Glyphen-Cache (`Graphics.cpp`).
- 14 neue lokalisierte Strings für alle 6 Sprachen (`Localization.cpp`).
- Begrenzung des lokalen HTTP-Install-Fallbacks auf 256 MB, Schutz vor ungültigen `sceBgftServiceDownload*`-Aufrufen auf reservierte IDs und Behandlung von `0x80990088`.
- Automatische Bereinigung verwaister `sppi_pkg_*`- und `icon_*`-Dateien in `/user/app/sppi_temp`.
- Fallback auf Port `8899` für den PC-Katalog nach UDP-Erkennung und erweiterter `libkernel.sprx`-Fallback in `SystemInfo.cpp`.

</details>

<details>
<summary><b>English</b></summary>

### Key changes and improvements

- **Crisp DS4 glyphs and full localization**: Synthesized 4x4-supersampled `△`, `□`, and `○` glyphs matching `Century Gothic`, localized every status (`PAUSED`, `STOPPED`, `ON USB`, `ON PC`, `X - INSTALL`, `X - QUEUE`, `FW`, `KB/MB/GB`), renamed the action column header to `STATUS`, and added UTF-8 safe `DrawTextClipped`.
- **Reliable HTTP stack and BGFT progress**: Passed a valid `netPoolId` to `sceHttpInit` (fixing `-1`), added 5s/15s timeouts and HTTP status validation across all requests, fixed swapped `transferredTotal` / `lengthTotal` progress fields, and preserved `reservedTaskId` (`80000+`) across task registration and API calls.
- **Zero-hitch 60 FPS UI and stability**: Offloaded BGFT polling, `statvfs`, temperature reads, IP retry, and USB scanning to background threads, added `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`/`SO_SNDTIMEO`, hardened JSON key matching, pruned stale icon cache entries, and enabled clean exit via `OPTIONS`.

### Full changelog

- Added cached anti-aliased geometric DualShock 4 button glyphs (`0x25B3`, `0x25A1`, `0x25CB`) and `Font::DrawTextClipped` in `Graphics.cpp`.
- Added 14 new `StringId` entries translated across all 6 languages (`Localization.h/.cpp`).
- Fixed `HttpHelper_Init` startup order (`sceNetInit` -> `sceNetPoolCreate` -> `sceNetCtlInit` -> `HttpHelper_Init`), skipped redundant `HEAD` requests when `senderSize > 0`, and checked `write()` return values in `PkgUtils.cpp`.
- Capped local download fallback at 256 MB, cleaned orphaned `/user/app/sppi_temp` files on startup, handled BGFT `0x80990088` completion, and added `sceSystemServiceRequestEnterStandby` fallback for `/api/power`.
- Defaulted PC catalog port to `8899` after UDP discovery and resolved all `SystemInfo.cpp` symbols via `libkernel.sprx` fallback.

</details>

<details>
<summary><b>Español</b></summary>

### Cambios clave y mejoras

- **Glifos DS4 nítidos y localización completa**: Glifos vectoriales `△`, `□` y `○` con supersampling 4x4 en `Century Gothic`, traducción de todos los estados, cabecera `STATUS` y recorte seguro UTF-8 con `DrawTextClipped`.
- **Red HTTP estable y progreso BGFT corregido**: `netPoolId` válido para `sceHttpInit`, tiempos de espera 5s/15s, validación de códigos HTTP, corrección de `transferredTotal` / `lengthTotal` y soporte de `reservedTaskId`.
- **60 FPS fluidos y mayor estabilidad**: Hilos en segundo plano para telemetría y escaneo USB, `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, parseo JSON estricto, limpieza de iconos y salida limpia con `OPTIONS`.

### Lista completa de cambios

- Síntesis de `△`, `□` y `○` y función `DrawTextClipped` en `Graphics.cpp`.
- 14 nuevas claves de traducción en los 6 idiomas (`Localization.cpp`).
- Límite de 256 MB en el respaldo de descarga local, limpieza de `/user/app/sppi_temp`, manejo de `0x80990088` y respaldo `sceSystemServiceRequestEnterStandby`.
- Puerto `8899` por defecto para el catálogo PC y resolución de símbolos mediante `libkernel.sprx`.

</details>

<details>
<summary><b>Français</b></summary>

### Changements clés et améliorations

- **Glyphes DS4 nets et localisation complète**: Glyphes vectoriels `△`, `□` et `○` (4x4) harmonisés avec `Century Gothic`, traduction de tous les statuts (`EN PAUSE`, `ARRÊTÉ`, `SUR USB`, `SUR PC`), en-tête `STATUS` et troncature UTF-8 (`DrawTextClipped`).
- **Pile HTTP fiable et progression BGFT corrigée**: `netPoolId` valide dans `sceHttpInit`, délais 5s/15s, contrôle des codes HTTP, inversion `transferredTotal` / `lengthTotal` corrigée et suivi de `reservedTaskId`.
- **Fluidité 60 FPS et stabilité**: Threads de fond pour télémétrie et scan USB, `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, parsing JSON strict, purge du cache d'icônes et sortie propre avec `OPTIONS`.

### Liste complète des changements

- Synthèse de `△`, `□` et `○` et `DrawTextClipped` dans `Graphics.cpp`.
- 14 nouvelles chaînes localisées dans les 6 langues (`Localization.cpp`).
- Plafond 256 Mo sur le fallback local, nettoyage de `/user/app/sppi_temp`, gestion de `0x80990088` et fallback veille.
- Port catalogue PC `8899` par défaut après découverte UDP et fallback `libkernel.sprx` dans `SystemInfo.cpp`.

</details>

<details>
<summary><b>Italiano</b></summary>

### Modifiche principali e miglioramenti

- **Glifi DS4 nitidi e localizzazione completa**: Glifi `△`, `□` e `○` con supersampling 4x4 in `Century Gothic`, traduzione di tutti gli stati, intestazione `STATUS` e taglio sicuro UTF-8 (`DrawTextClipped`).
- **Stack HTTP affidabile e progresso BGFT corretto**: `netPoolId` valido in `sceHttpInit`, timeout 5s/15s, controllo codici HTTP, correzione campi `transferredTotal` / `lengthTotal` e gestione `reservedTaskId`.
- **60 FPS fluidi e stabilità**: Thread in background per telemetria e scansione USB, `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, parsing JSON rigoroso, pulizia cache icone e uscita pulita con `OPTIONS`.

### Elenco completo delle modifiche

- Sintesi di `△`, `□` e `○` e `DrawTextClipped` in `Graphics.cpp`.
- 14 nuove stringhe tradotte nelle 6 lingue (`Localization.cpp`).
- Limite 256 MB per fallback locale, pulizia `/user/app/sppi_temp`, gestione `0x80990088` e fallback standby.
- Porta catalogo PC `8899` predefinita e fallback `libkernel.sprx` in `SystemInfo.cpp`.

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

### Principais mudanças e melhorias

- **Glifos DS4 nítidos e localização completa**: Glifos `△`, `□` e `○` com supersampling 4x4 em `Century Gothic`, tradução de todos os status, cabeçalho `STATUS` e corte seguro UTF-8 (`DrawTextClipped`).
- **HTTP estável e progresso BGFT corrigido**: `netPoolId` válido em `sceHttpInit`, timeouts 5s/15s, validação de status HTTP, correção de `transferredTotal` / `lengthTotal` e suporte a `reservedTaskId`.
- **60 FPS suaves e estabilidade**: Threads em segundo plano para telemetria e USB, `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, JSON estrito, limpeza do cache de ícones e saída limpa por `OPTIONS`.

### Lista completa de mudanças

- Síntese de `△`, `□` e `○` e `DrawTextClipped` em `Graphics.cpp`.
- 14 novas strings nos 6 idiomas (`Localization.cpp`).
- Limite de 256 MB no fallback local, limpeza de `/user/app/sppi_temp`, tratamento de `0x80990088` e fallback de modo de espera.
- Porta padrão `8899` para catálogo PC e fallback `libkernel.sprx` em `SystemInfo.cpp`.

</details>

<details>
<summary><b>Tiếng Việt</b></summary>

### Thay đổi chính và cải tiến

- **Ký hiệu DS4 sắc nét và Việt hóa/bản địa hóa đầy đủ**: Vẽ vector `△`, `□`, `○` chống răng cưa 4x4 khớp `Century Gothic`, dịch toàn bộ trạng thái, đổi tiêu đề cột thành `STATUS` và cắt chữ an toàn UTF-8 (`DrawTextClipped`).
- **HTTP ổn định và sửa lỗi tiến trình BGFT**: Truyền `netPoolId` hợp lệ vào `sceHttpInit`, thêm timeout 5s/15s, kiểm tra mã HTTP, sửa đảo trường `transferredTotal` / `lengthTotal` và giữ `reservedTaskId`.
- **60 FPS mượt mà và ổn định**: Đẩy tác vụ telemetri và quét USB sang luồng nền, thêm `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, khớp khóa JSON chặt chẽ, dọn cache icon và thoát sạch bằng `OPTIONS`.

### Danh sách thay đổi đầy đủ

- Bổ sung glyph `△`, `□`, `○` và `DrawTextClipped` trong `Graphics.cpp`.
- Thêm 14 chuỗi mới cho cả 6 ngôn ngữ (`Localization.cpp`).
- Giới hạn fallback tải nội bộ 256 MB, dọn `/user/app/sppi_temp`, xử lý `0x80990088` và fallback chế độ nghỉ.
- Mặc định cổng `8899` cho danh mục PC và fallback `libkernel.sprx` trong `SystemInfo.cpp`.

</details>

<details>
<summary><b>Беларуская</b></summary>

### Ключавыя змены і паляпшэнні

- **Выразныя сімвалы DS4 і поўная лакалізацыя**: Вектарныя гліфы `△`, `□`, `○` (4x4) у стылі `Century Gothic`, пераклад усіх статусаў, загаловак слупка `СТАТУС` і бяспечнае абрэзванне UTF-8 (`DrawTextClipped`).
- **Надзейны HTTP і выпраўленне прагрэсу BGFT**: Валідны `netPoolId` у `sceHttpInit`, таймаўты 5с/15с, праверка HTTP-кодаў, выпраўленне палёў `transferredTotal` / `lengthTotal` і захаванне `reservedTaskId`.
- **Плыўныя 60 FPS і стабільнасць**: Фонавыя патокі для тэлеметрыі і USB, `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, строгі парсінг JSON, ачыстка кэша іконак і карэктны выхад праз `OPTIONS`.

### Поўны спіс зменаў

- Сінтэз `△`, `□`, `○` і `DrawTextClipped` у `Graphics.cpp`.
- 14 новых радкоў лакалізацыі для ўсіх 6 моў (`Localization.cpp`).
- Ліміт 256 МБ для лакальнай загрузкі, ачыстка `/user/app/sppi_temp`, апрацоўка `0x80990088` і рэзервовы выклік рэжыму спакою.
- Порт каталога ПК `8899` па змаўчанні і рэзервовая загрузка `libkernel.sprx`.

</details>

<details>
<summary><b>Русский</b></summary>

### Ключевые изменения и улучшения

- **Четкие символы DualShock 4 и 100% локализация**: Синтез векторных антиалиасинговых глифов `△`, `□` и `○` (4x4) под высоту и толщину `Century Gothic`, перевод всех статусов (`ПАУЗА`, `ОСТАНОВЛЕНО`, `НА USB`, `НА ПК`, `X - УСТАНОВИТЬ`, `X - В ОЧЕРЕДЬ`, `ПО`, `КБ`/`МБ`/`ГБ`), переименование колонки `Установить` в `СТАТУС` на вкладках USB и каталога ПК, а также безопасное усечение длинных строк `DrawTextClipped`.
- **Исправление сетевого стека HTTP и прогресса BGFT**: Инициализация `sceNetPoolCreate` до `HttpHelper_Init` с передачей валидного `netPoolId` в `sceHttpInit` (вместо `-1`), единые таймауты 5с/15с и проверка HTTP-статусов во всех функциях, исправление перепутанных полей `transferredTotal` / `lengthTotal` в `GetTaskProgress` и сохранение `reservedTaskId` (`80000+`) при привязке к BGFT.
- **Плавность 60 FPS и устранение падений**: Вынос опроса BGFT, `statvfs`, температур, повторной проверки IP и сканирования USB в фоновые потоки (убраны микрофризы UI), защита сокетов (`MSG_NOSIGNAL`, `SO_NOSIGPIPE`, `TCP_NODELAY`, `SO_SNDTIMEO`), строгий поиск ключей JSON, очистка кэша иконок и корректный выход по кнопке `OPTIONS`.

### Полный список изменений

- Добавлен синтез геометрических глифов `0x25B3` (`△`), `0x25A1` (`□`) и `0x25CB` (`○`) с кэшированием и метод `Font::DrawTextClipped` в `Graphics.h/.cpp`.
- Добавлены 14 новых строк локализации для всех 6 встроенных языков (`Localization.h/.cpp`).
- Убран лишний `HEAD`-запрос в `ProcessReservedInstall` при известном `senderSize`, ограничена локальная загрузка-резерв лимитом 256 МБ, добавлена защита от вызовов BGFT для виртуальных ID (`>= 10000`) и обработка завершения `0x80990088`.
- Добавлена проверка `write()` в `PkgUtils.cpp` и очистка устаревших файлов `sppi_pkg_*` / `icon_*` в `/user/app/sppi_temp` при старте.
- Добавлен порт `8899` по умолчанию для каталога ПК после UDP-поиска, резервный символ `sceSystemServiceRequestEnterStandby` в `/api/power` и общий fallback-поиск символов через `libkernel.sprx` в `SystemInfo.cpp`.

</details>

<details>
<summary><b>Українська</b></summary>

### Ключові зміни та покращення

- **Чіткі символи DS4 і повна локалізація**: Векторні гліфи `△`, `□`, `○` (4x4) у стилі `Century Gothic`, переклад усіх статусів, заголовок колонки `СТАТУС` та безпечне обрізання UTF-8 (`DrawTextClipped`).
- **Надійний HTTP і виправлення прогресу BGFT**: Валідний `netPoolId` у `sceHttpInit`, таймаути 5с/15с, перевірка HTTP-кодів, виправлення полів `transferredTotal` / `lengthTotal` і збереження `reservedTaskId`.
- **Плавні 60 FPS і стабільність**: Фонові потоки для телеметрії та USB, `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, суворий парсинг JSON, очищення кешу іконок та вихід через `OPTIONS`.

### Повний список змін

- Синтез `△`, `□`, `○` і `DrawTextClipped` у `Graphics.cpp`.
- 14 нових рядків локалізації для всіх 6 мов (`Localization.cpp`).
- Ліміт 256 МБ для локального завантаження, очищення `/user/app/sppi_temp`, обробка `0x80990088` і резервний режим сну.
- Порт каталогу ПК `8899` за замовчуванням і резервний пошук символів через `libkernel.sprx`.

</details>

<details>
<summary><b>اردو</b></summary>

### اہم تبدیلیاں اور بہتری

- **واضح DS4 علامات اور مکمل لوکلائزیشن**: `Century Gothic` کے مطابق 4x4 ویکٹر گلفس `△`, `□`, `○`، تمام اسٹیٹس کا ترجمہ، کالم کا عنوان `STATUS` اور محفوظ UTF-8 تراش (`DrawTextClipped`)۔
- **مستحکم HTTP اور درست BGFT پیش رفت**: `sceHttpInit` میں درست `netPoolId`، 5s/15s ٹائم آؤٹ، HTTP کوڈ کی جانچ، `transferredTotal` / `lengthTotal` کی اصلاح اور `reservedTaskId` سپورٹ۔
- **60 FPS روانی اور استحکام**: ٹیلی میٹری اور USB اسکین پس منظر تھریڈز میں، `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`، سخت JSON پارسنگ، آئیکن کیش صفائی اور `OPTIONS` سے صاف بند ہونا۔

### تبدیلیوں کی مکمل فہرست

- `Graphics.cpp` میں `△`, `□`, `○` گلفس اور `DrawTextClipped` کا اضافہ۔
- تمام 6 زبانوں کے لیے 14 نئی لوکلائزیشن سطرین (`Localization.cpp`)۔
- مقامی فال بیک کی 256 MB حد، `/user/app/sppi_temp` کی صفائی، `0x80990088` ہینڈلنگ اور اسٹینڈ بائی فال بیک۔
- UDP دریافت کے بعد PC کیٹلاگ کا ڈیفالٹ پورٹ `8899` اور `libkernel.sprx` فال بیک۔

</details>

<details>
<summary><b>العربية</b></summary>

### التغييرات الرئيسية والتحسينات

- **رموز DS4 واضحة وتعريب شامل**: توليد رموز `△` و `□` و `○` بدقة 4x4 متوافقة مع `Century Gothic` وترجمة جميع الحالات وتغيير عنوان العمود إلى `STATUS` وقص النص بأمان (`DrawTextClipped`).
- **استقرار HTTP وإصلاح تقدم BGFT**: تمرير `netPoolId` صالح إلى `sceHttpInit` ومهلات 5s/15s والتحقق من رموز HTTP وإصلاح تبديل `transferredTotal` / `lengthTotal` والحفاظ على `reservedTaskId`.
- **سلاسة 60 FPS واستقرار أعلى**: نقل القياسات وفحص USB إلى خيوط خلفية وإضافة `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY` ومطابقة مفاتيح JSON بصرامة وتنظيف ذاكرة الأيقونات والخروج النظيف عبر `OPTIONS`.

### القائمة الكاملة للتغييرات

- إضافة توليد رموز `△` و `□` و `○` ودالة `DrawTextClipped` في `Graphics.cpp`.
- إضافة 14 نصا جديدا للغات الست (`Localization.cpp`).
- حد 256 ميجابايت للتنزيل المحلي البديل وتنظيف `/user/app/sppi_temp` ومعالجة `0x80990088` ووضع السكون البديل.
- اعتماد المنفذ `8899` لكتالوج الحاسوب بعد الاكتشاف التلقائي والبحث البديل عبر `libkernel.sprx`.

</details>

<details>
<summary><b>हिन्दी</b></summary>

### मुख्य बदलाव और सुधार

- **स्पष्ट DS4 प्रतीक और पूर्ण स्थानीयकरण**: `Century Gothic` के अनुरूप 4x4 एंटी-अलियास्ड `△`, `□`, `○` ग्लीफ, सभी स्थितियों का अनुवाद, कॉलम शीर्षक `STATUS` और सुरक्षित UTF-8 क्लिपिंग (`DrawTextClipped`)।
- **स्थिर HTTP और सही BGFT प्रगति**: `sceHttpInit` में मान्य `netPoolId`, 5s/15s टाइमआउट, HTTP कोड जांच, `transferredTotal` / `lengthTotal` सुधार और `reservedTaskId` समर्थन।
- **60 FPS स्मूथनेस और स्थिरता**: टेलीमेट्री और USB स्कैन बैकग्राउंड थ्रेड में, `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, सख्त JSON की-मिलान, आइकन कैश सफाई और `OPTIONS` से साफ बाहर निकलना।

### परिवर्तनों की पूरी सूची

- `Graphics.cpp` में `△`, `□`, `○` ग्लीफ और `DrawTextClipped` जोड़ा गया।
- सभी 6 भाषाओं के लिए 14 नई लोकेलाइजेशन प्रविष्टियां (`Localization.cpp`)।
- लोकल डाउनलोड फॉलबैक पर 256 MB सीमा, `/user/app/sppi_temp` की सफाई, `0x80990088` हैंडलिंग और स्टैंडबाय फॉलबैक।
- UDP खोज के बाद PC कैटलॉग पोर्ट `8899` और `libkernel.sprx` फॉलबैक।

</details>

<details>
<summary><b>বাংলা</b></summary>

### প্রধান পরিবর্তন ও উন্নতি

- **স্পষ্ট DS4 চিহ্ন ও সম্পূর্ণ লোকালাইজেশন**: `Century Gothic` এর সাথে মানানসই 4x4 ভেক্টর `△`, `□`, `○` গ্লিফ, সব স্ট্যাটাসের অনুবাদ, কলাম হেডার `STATUS` এবং নিরাপদ UTF-8 ক্লিপিং (`DrawTextClipped`)।
- **স্থিতিশীল HTTP ও সঠিক BGFT অগ্রগতি**: `sceHttpInit`-এ বৈধ `netPoolId`, 5s/15s টাইমআউট, HTTP স্ট্যাটাস যাচাই, `transferredTotal` / `lengthTotal` সংশোধন ও `reservedTaskId` সমর্থন।
- **60 FPS মসৃণতা ও স্থিতিশীলতা**: ব্যাকগ্রাউন্ড থ্রেডে টেলিমেট্রি ও USB স্ক্যান, `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`, কঠোর JSON পার্সিং, আইকন ক্যাশ পরিষ্কার ও `OPTIONS`-এ পরিষ্কার প্রস্থান।

### পরিবর্তনের সম্পূর্ণ তালিকা

- `Graphics.cpp`-এ `△`, `□`, `○` গ্লিফ ও `DrawTextClipped` যুক্ত করা হয়েছে।
- 6টি ভাষায় 14টি নতুন স্ট্রিং (`Localization.cpp`)।
- লোকাল ফলোব্যাকে 256 MB সীমা, `/user/app/sppi_temp` পরিষ্কার, `0x80990088` হ্যান্ডলিং ও স্ট্যান্ডবাই ফলোব্যাক।
- UDP আবিষ্কারের পর PC ক্যাটালগ পোর্ট `8899` ও `libkernel.sprx` ফলোব্যাক।

</details>

<details>
<summary><b>日本語</b></summary>

### 主な変更点と改善

- **鮮明な DS4 記号と完全ローカライズ**: `Century Gothic` に合わせた 4x4 スーパーサンプリングの `△`・`□`・`○` グリフを生成し、全ステータス（`一時停止`、`停止`、`USB 内`、`PC 上` 等）を翻訳、列見出しを `STATUS` に統一し、`DrawTextClipped` を追加。
- **安定した HTTP と BGFT 進捗修正**: `sceHttpInit` に有効な `netPoolId` を渡し、全通信へ 5s/15s タイムアウトと HTTP ステータス検証を追加。`transferredTotal` / `lengthTotal` の入れ違いを修正し、`reservedTaskId` (`80000+`) を保持。
- **60 FPS の快適動作と安定性**: テレメトリ・BGFT 取得・USB スキャンをバックグラウンドスレッドへ移行。`MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`、厳密な JSON キー一致、アイコンキャッシュ整理、`OPTIONS` での安全終了を実装。

### 全変更一覧

- `Graphics.cpp` に `△`・`□`・`○` 記号合成と `DrawTextClipped` を追加。
- 全 6 言語向けに 14 件の翻訳キーを追加 (`Localization.cpp`)。
- ローカル保存フォールバックを 256 MB 上限に制限、起動時の `/user/app/sppi_temp` 掃除、`0x80990088` 完了判定、スタンバイ API フォールバックを追加。
- UDP 検出後の PC カタログ標準ポート `8899` と `libkernel.sprx` フォールバックを追加。

</details>

<details>
<summary><b>简体中文</b></summary>

### 核心更新与优化

- **清晰 DS4 符号与完整本地化**: 合成与 `Century Gothic` 匹配的 4x4 抗锯齿 `△`、`□`、`○` 图标字形，翻译全部状态（`已暂停`、`已停止`、`USB 本地`、`PC 远程`、`X - 安装`、`X - 加入队列` 等），列标题统一为 `STATUS`，并增加 UTF-8 安全的 `DrawTextClipped`。
- **修复 HTTP 网络栈与 BGFT 进度**: 在 `sceHttpInit` 前创建并传入有效 `netPoolId`（修复 `-1`），为所有请求增加 5s/15s 超时与状态码校验，修复 `transferredTotal` / `lengthTotal` 字段混淆，并在任务注册后保留 `reservedTaskId` (`80000+`)。
- **60 FPS 流畅度与稳定性**: 将 BGFT 轮询、`statvfs`、温度读取与 USB 扫描移至后台线程，增加 `MSG_NOSIGNAL`/`SO_NOSIGPIPE`/`TCP_NODELAY`，严格匹配 JSON 键名，清理过期图标缓存，并支持按 `OPTIONS` 干净退出。

### 完整变更列表

- 在 `Graphics.cpp` 中新增 `△`、`□`、`○` 矢量合成与 `DrawTextClipped`。
- 在全部 6 种语言中新增 14 条翻译词条 (`Localization.cpp`)。
- 本地下载回退限制为 256 MB，启动时清理 `/user/app/sppi_temp` 残留文件，处理 `0x80990088` 完成状态并增加待机 API 回退。
- UDP 发现后 PC 目录默认端口设为 `8899`，并在 `SystemInfo.cpp` 中统一通过 `libkernel.sprx` 回退解析符号。

</details>

<details>
<summary><b>📦 Файлы и вложения к релизу (нажмите, чтобы развернуть)</b></summary>

- 📁 **Прикрепленные файлы**: `STORM_PS4_PKG_INSTALLER_2.1.1.pkg` доступен в секции **Assets** ниже.
- 🛡️ **Контроль целостности**: `SHA-256`: `e512ca192b73644d28d45a11c0778b99d284b8f8a0e0302bacc6b18ea34408ee` (7 667 712 байт, 7.31 МБ).
- 💻 **Установка**: Скопируйте PKG в корень USB-накопителя (`exFAT` / `FAT32`) и установите через `Debug Settings` -> `Game` -> `Package Installer`.

</details>
