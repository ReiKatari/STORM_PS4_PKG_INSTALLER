> **Релиз 2.1.3** - *Укрепление стабильности, потокобезопасности и графического конвейера OpenOrbis C++ по итогам аудита инженерного консилиума: расширение интерфейса с 6 до всех 16 языков экосистемы STORM SOFT, системный Unicode/CJK-фолбэк шрифтов PS4, потокобезопасная инициализация `libjbc`, `ThreadHelper`, `HttpHelper` и сериализация `sceAppInstUtil`, защита JSON-буферов от переполнения, проверка свободного места перед локальной установкой, отключение wildcard CORS и ужесточение HTTP-методов, точный альфа-блендинг и укрепленный CI с кэшем toolchain и `SHA256SUMS.txt`.*

---

<details>
<summary><b>Deutsch</b></summary>

### Wichtige Änderungen und Verbesserungen

- **Thread-Sicherheit und Stabilität**: Mutex-geschützte `libjbc`-Initialisierung mit Rollback bei `sceKernelDlsym`-Fehlern, Mutex-Schutz für `ThreadHelper`-Tabellen und `HttpHelper`-Pool, Serialisierung von `sceAppInstUtil` sowie sauberes Abwarten laufender USB-/Katalog-Jobs vor dem Beenden.
- **Speicher- und API-Härtung**: Sicheres `AppendSnprintf` in allen JSON-Antworten (`Installer.cpp`, `WebServer.cpp`), `SystemInfo_CheckHasEnoughSpace` Fail-Closed-Prüfung ohne falsches `true` bei `statvfs`-Fehlern, 256-MB-Limit für HTTP-Downloads, Entfernung von Wildcard-CORS (`*`) und striktes `POST` für `/api/install` und `/install/jobs`.
- **Grafik, Schriftarten und CI**: Exaktes Integer-Alpha-Blending, verzögerter PS4-System-CJK-Fallback neben `Century Gothic`, behobener `iconCache`-Null-Eintrag sowie Least-Privilege-GitHub-Actions mit OpenOrbis-Cache, `libssl1.1`-SHA-256-Prüfung, Versions-Tag-Abgleich und `SHA256SUMS.txt`.

</details>

<details>
<summary><b>English</b></summary>

### Key changes and improvements

- **Thread safety and clean lifecycle**: Added mutex-guarded `libjbc` initialization with module unload on `sceKernelDlsym` failure, mutex protection for `ThreadHelper` slot tables and `HttpHelper` pool access, serialization of `sceAppInstUtil` calls, removal of duplicate `libjbc.prx` loading, and active background job draining before shutdown in `minimal_main.cpp`.
- **Memory, storage, and HTTP API hardening**: Replaced unsafe `pos += snprintf` chains with bounds-checked `AppendSnprintf` across `Installer.cpp` and `WebServer.cpp`; fixed `SystemInfo_CheckHasEnoughSpace` to fail closed on `statvfs` error and wired pre-flight space checks before local fallback; capped `HttpHelper_DownloadFile` at 256 MB; removed wildcard `Access-Control-Allow-Origin: *` and enforced `POST` on `/api/install` and `/install/jobs`.
- **Graphics, CJK typography, and CI**: Fixed exact integer alpha blending in `Graphics.cpp`, added lazy PS4 system CJK fallback font loading alongside `Century Gothic`, fixed `iconCache` null-insertion in `UiRenderer.cpp`, and hardened `.github/workflows/build.yml` with least-privilege permissions, verified HTTPS `libssl1.1` SHA-256, OpenOrbis toolchain caching, Makefile-to-tag version parity, and `SHA256SUMS.txt`.

</details>

<details>
<summary><b>Español</b></summary>

### Cambios clave y mejoras

- **Seguridad de hilos y ciclo de vida**: Inicialización protegida por mutex en `libjbc`, tablas de `ThreadHelper`, pool de `HttpHelper` y serialización de `sceAppInstUtil`, con espera limpia de tareas USB/catálogo al cerrar.
- **Endurecimiento de memoria, espacio y API HTTP**: `AppendSnprintf` seguro en respuestas JSON, comprobación estricta de espacio en `SystemInfo_CheckHasEnoughSpace`, límite de 256 MB en descargas HTTP, eliminación de CORS `*` y método `POST` obligatorio en `/api/install` y `/install/jobs`.
- **Gráficos, fuentes CJK y CI**: Mezcla alfa entera exacta, carga bajo demanda de fuente CJK del sistema PS4 junto a `Century Gothic`, corrección de `iconCache` y flujo GitHub Actions con permisos mínimos, SHA-256 de `libssl1.1`, caché OpenOrbis y `SHA256SUMS.txt`.

</details>

<details>
<summary><b>Français</b></summary>

### Changements clés et améliorations

- **Sécurité multithread et arrêt propre**: Initialisation protégée par mutex dans `libjbc`, `ThreadHelper` et `HttpHelper`, sérialisation de `sceAppInstUtil`, suppression du double chargement `libjbc.prx` et attente propre des tâches USB/catalogue avant la sortie.
- **Sécurisation mémoire, stockage et API HTTP**: Remplacement par `AppendSnprintf` borné pour tous les JSON, vérification d'espace sécurisée dans `SystemInfo_CheckHasEnoughSpace`, plafond de 256 Mo pour `HttpHelper_DownloadFile`, suppression du CORS `*` et `POST` strict sur `/api/install` et `/install/jobs`.
- **Graphismes, polices CJK et CI**: Fusion alpha entière exacte, police de secours CJK système PS4 à côté de `Century Gothic`, correction de `iconCache` et CI GitHub Actions durci avec permissions minimales, SHA-256 `libssl1.1`, cache OpenOrbis et `SHA256SUMS.txt`.

</details>

<details>
<summary><b>Italiano</b></summary>

### Modifiche principali e miglioramenti

- **Thread-safety e chiusura pulita**: Inizializzazione protetta da mutex per `libjbc`, `ThreadHelper` e `HttpHelper`, serializzazione di `sceAppInstUtil`, rimozione del doppio caricamento di `libjbc.prx` e attesa dei job USB/catalogo prima dell'uscita.
- **Protezione memoria, spazio e API HTTP**: `AppendSnprintf` sicuro in tutte le risposte JSON, verifica spazio fail-closed in `SystemInfo_CheckHasEnoughSpace`, limite 256 MB per i download HTTP, rimozione CORS `*` e `POST` obbligatorio su `/api/install` e `/install/jobs`.
- **Grafica, font CJK e CI**: Alpha blending intero esatto, caricamento fallback CJK di sistema PS4 accanto a `Century Gothic`, fix `iconCache` e workflow CI con permessi minimi, SHA-256 `libssl1.1`, cache OpenOrbis e `SHA256SUMS.txt`.

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

### Principais alterações e melhorias

- **Segurança de threads e encerramento limpo**: Proteção por mutex em `libjbc`, `ThreadHelper` e `HttpHelper`, serialização de `sceAppInstUtil`, remoção de carga duplicada de `libjbc.prx` e espera de jobs USB/catálogo antes de encerrar.
- **Segurança de memória, espaço e API HTTP**: `AppendSnprintf` seguro em respostas JSON, checagem fail-closed em `SystemInfo_CheckHasEnoughSpace`, limite de 256 MB em downloads HTTP, remoção de CORS `*` e `POST` estrito em `/api/install` e `/install/jobs`.
- **Gráficos, fontes CJK e CI**: Alpha blending inteiro exato, fonte CJK de fallback do sistema PS4 junto a `Century Gothic`, correção de `iconCache` e CI com permissões mínimas, SHA-256 de `libssl1.1`, cache OpenOrbis e `SHA256SUMS.txt`.

</details>

<details>
<summary><b>Tiếng Việt</b></summary>

### Thay đổi và cải tiến chính

- **An toàn đa luồng và thoát sạch**: Bảo vệ mutex cho `libjbc`, `ThreadHelper`, `HttpHelper`, tuần tự hóa `sceAppInstUtil`, bỏ nạp trùng `libjbc.prx` và chờ tác vụ USB/danh mục hoàn tất trước khi thoát.
- **Tăng cường bộ nhớ, dung lượng và API HTTP**: Dùng `AppendSnprintf` an toàn cho JSON, kiểm tra dung lượng chặt chẽ trong `SystemInfo_CheckHasEnoughSpace`, giới hạn 256 MB tải HTTP, bỏ CORS `*` và bắt buộc `POST` cho `/api/install` và `/install/jobs`.
- **Đồ họa, phông CJK và CI**: Pha trộn alpha số nguyên chính xác, tự nạp phông CJK hệ thống PS4 cạnh `Century Gothic`, sửa `iconCache` và siết chặt CI GitHub Actions kèm cache OpenOrbis, SHA-256 `libssl1.1` và `SHA256SUMS.txt`.

</details>

<details>
<summary><b>Беларуская</b></summary>

### Ключавыя змены і паляпшэнні

- **Патокабяспека і карэктнае завяршэнне**: М'ютэкс-абарона `libjbc`, `ThreadHelper` і `HttpHelper`, серыялізацыя `sceAppInstUtil`, выдаленне паўторнай загрузкі `libjbc.prx` і чаканне фонавых задач USB/каталога перад выхадам.
- **Абарона памяці, сховішча і HTTP API**: Бяспечны `AppendSnprintf` для JSON-адказаў, строгая праверка вольнага месца ў `SystemInfo_CheckHasEnoughSpace`, ліміт 256 МБ для HTTP-спампоўкі, выдаленне CORS `*` і строгі `POST` на `/api/install` і `/install/jobs`.
- **Графіка, CJK-шрыфты і CI**: Дакладны альфа-блэндынг, сістэмны CJK-фолбэк шрыфтоў PS4 побач з `Century Gothic`, выпраўленне `iconCache` і ўзмоцнены CI з кэшам OpenOrbis, праверкай SHA-256 `libssl1.1` і `SHA256SUMS.txt`.

</details>

<details>
<summary><b>Русский</b></summary>

### Ключевые изменения и улучшения

- **Потокобезопасность и корректный выход**: Добавлена защита мьютексами для `libjbc` (с выгрузкой модуля при сбое `sceKernelDlsym`), таблиц `ThreadHelper` и пула `HttpHelper`, сериализация вызовов `sceAppInstUtil`, проверка возврата `jbc_jailbreak_cred`/`jbc_set_cred` с откатом `orig_cred`, удаление повторной загрузки `libjbc.prx` и ожидание завершения фоновых задач USB и каталога перед освобождением памяти в `minimal_main.cpp`.
- **Защита памяти, диска и HTTP API**: Все цепочки `pos += snprintf` в `Installer.cpp` и `WebServer.cpp` заменены на безопасный `AppendSnprintf`; исправлен `SystemInfo_CheckHasEnoughSpace` (больше не возвращает `true` при ошибке `statvfs`) и добавлена проверка места перед локальной установкой; введен лимит 256 МБ для `HttpHelper_DownloadFile`; убран wildcard `Access-Control-Allow-Origin: *` и введен строгий `POST` на `/api/install` и `/install/jobs`.
- **16 языков, графика, типографика и CI**: Интерфейс расширен с 6 до всех 16 языков экосистемы STORM SOFT (`DE/EN/ES/FR/IT/PT/VI/BE/RU/UK/UR/AR/HI/BN/JA/ZH`) с миграцией старого `sppi_lang.ini`, добавлен системный Unicode/CJK-фолбэк шрифтов PS4 рядом с `Century Gothic`, исправлен точный целочисленный альфа-блендинг в `Graphics.cpp`, исправлена вставка пустых записей в `iconCache` (`UiRenderer.cpp`), а `.github/workflows/build.yml` переведен на минимальные права (`contents: read`/`write`), HTTPS `libssl1.1` с проверкой SHA-256, кэш OpenOrbis, проверку совпадения тега с `Makefile` и генерацию `SHA256SUMS.txt`.

</details>

<details>
<summary><b>Українська</b></summary>

### Ключові зміни та покращення

- **Потокобезпека та коректний вихід**: Захист м'ютексами для `libjbc`, `ThreadHelper` та `HttpHelper`, серіалізація `sceAppInstUtil`, прибирання дубльованого завантаження `libjbc.prx` та очікування фонових задач USB/каталогу перед завершенням.
- **Захист пам'яті, сховища та HTTP API**: Безпечний `AppendSnprintf` для JSON-відповідей, сувора перевірка вільного місця в `SystemInfo_CheckHasEnoughSpace`, ліміт 256 МБ для HTTP-завантажень, видалення CORS `*` та обов'язковий `POST` для `/api/install` і `/install/jobs`.
- **Графіка, CJK-шрифти та CI**: Точний альфа-блендинг, системний CJK-фолбек шрифтів PS4 поруч із `Century Gothic`, виправлення `iconCache` та посилений CI з кешем OpenOrbis, перевіркою SHA-256 `libssl1.1` і `SHA256SUMS.txt`.

</details>

<details>
<summary><b>اردو</b></summary>

### اہم تبدیلیاں اور بہتریاں

- **تھریڈ سیفٹی اور محفوظ بندش**: `libjbc`، `ThreadHelper` اور `HttpHelper` کے لیے میوٹیکس تحفظ، `sceAppInstUtil` کی ترتیب، اور بندش سے پہلے بیک گراؤنڈ جابز کا انتظار۔
- **میموری، اسٹوریج اور HTTP API تحفظ**: محفوظ `AppendSnprintf`، درست `SystemInfo_CheckHasEnoughSpace`، 256 MB ڈاؤن لوڈ حد، CORS `*` کا خاتمہ اور `/api/install` پر سخت `POST`۔
- **گرافکس، CJK فونٹس اور CI**: درست الفا بلینڈنگ، `Century Gothic` کے ساتھ PS4 سسٹم CJK فال بیک، `iconCache` اصلاح، اور OpenOrbis کیش و `SHA256SUMS.txt` کے ساتھ محفوظ CI۔

</details>

<details>
<summary><b>العربية</b></summary>

### التغييرات والتحسينات الرئيسية

- **أمان الخيوط والإغلاق النظيف**: حماية `libjbc` و`ThreadHelper` و`HttpHelper` عبر mutex، وتسلسل استدعاءات `sceAppInstUtil`، وانتظار انتهاء مهام الخلفية قبل الإغلاق.
- **تأمين الذاكرة والتخزين وواجهة HTTP**: استبدال `snprintf` بـ `AppendSnprintf` الآمن في ردود JSON، وفحص مساحة آمن في `SystemInfo_CheckHasEnoughSpace`، وحد 256 ميجابايت للتحميل، وإزالة CORS `*` وفرض `POST` على `/api/install` و`/install/jobs`.
- **الرسوميات وخطوط CJK وCI**: مزج ألفا صحيح، وتحميل خط CJK احتياطي من نظام PS4 بجانب `Century Gothic`، وإصلاح `iconCache`، وتحصين GitHub Actions مع ذاكرة OpenOrbis وSHA-256 لـ `libssl1.1` وملف `SHA256SUMS.txt`.

</details>

<details>
<summary><b>हिन्दी</b></summary>

### मुख्य बदलाव और सुधार

- **थ्रेड सुरक्षा और सुरक्षित शटडाउन**: `libjbc`, `ThreadHelper` और `HttpHelper` के लिए म्यूटेक्स सुरक्षा, `sceAppInstUtil` सीरियलाइजेशन और बंद होने से पहले बैकग्राउंड कार्यों की प्रतीक्षा।
- **मेमोरी, स्टोरेज और HTTP API सुरक्षा**: सुरक्षित `AppendSnprintf`, सख्त `SystemInfo_CheckHasEnoughSpace`, 256 MB डाउनलोड सीमा, वाइल्डकार्ड CORS हटाना और `/api/install` पर अनिवार्य `POST`।
- **ग्राफिक्स, CJK फ़ॉन्ट और CI**: सटीक अल्फा ब्लेंडिंग, `Century Gothic` के साथ PS4 सिस्टम CJK फ़ॉलबैक, `iconCache` सुधार तथा OpenOrbis कैश व `SHA256SUMS.txt` के साथ सुरक्षित CI।

</details>

<details>
<summary><b>বাংলা</b></summary>

### মূল পরিবর্তন ও উন্নতি

- **থ্রেড নিরাপত্তা ও পরিচ্ছন্ন প্রস্থান**: `libjbc`, `ThreadHelper` ও `HttpHelper`-এ মিউটেক্স সুরক্ষা, `sceAppInstUtil` সিরিয়ালাইজেশন এবং বন্ধের আগে ব্যাকগ্রাউন্ড কাজের অপেক্ষা।
- **মেমোরি, স্টোরেজ ও HTTP API সুরক্ষা**: নিরাপদ `AppendSnprintf`, কঠোর `SystemInfo_CheckHasEnoughSpace`, 256 MB ডাউনলোড সীমা, CORS `*` অপসারণ এবং `/api/install`-এ বাধ্যতামূলক `POST`।
- **গ্রাফিক্স, CJK ফন্ট ও CI**: নির্ভুল আলফা ব্লেন্ডিং, `Century Gothic`-এর পাশাপাশি PS4 সিস্টেম CJK ফলব্যাক, `iconCache` সমাধান এবং OpenOrbis ক্যাশ ও `SHA256SUMS.txt`-সহ নিরাপদ CI।

</details>

<details>
<summary><b>日本語</b></summary>

### 主な変更と改善点

- **スレッド安全性と安全な終了処理**: `libjbc`、`ThreadHelper`、`HttpHelper` のミューテックス保護、`sceAppInstUtil` の直列化、`libjbc.prx` 重複ロードの削除、終了前のバックグラウンドジョブ完了待機を追加。
- **メモリ・ストレージ・HTTP API の堅牢化**: JSON 生成を境界チェック付き `AppendSnprintf` へ統一、`SystemInfo_CheckHasEnoughSpace` の安全側判定と事前容量確認、ダウンロード上限 256 MB、ワイルドカード CORS 削除と `/api/install`・`/install/jobs` の `POST` 強制を実装。
- **描画・CJK フォント・CI**: 整数アルファブレンドの精度修正、`Century Gothic` と併用する PS4 システム CJK フォールバック読み込み、`iconCache` の NULL 登録修正、および最小権限・OpenOrbis キャッシュ・`libssl1.1` SHA-256 検証・`SHA256SUMS.txt` を備えた CI へ刷新。

</details>

<details>
<summary><b>简体中文</b></summary>

### 主要更新与改进

- **线程安全与干净退出**: 为 `libjbc`、`ThreadHelper` 和 `HttpHelper` 增加互斥锁保护，串行化 `sceAppInstUtil` 调用，移除重复加载 `libjbc.prx`，并在退出前等待 USB 与目录后台任务安全结束。
- **内存、存储与 HTTP API 加固**: 在 `Installer.cpp` 与 `WebServer.cpp` 中使用带边界检查的 `AppendSnprintf` 生成 JSON；修复 `SystemInfo_CheckHasEnoughSpace` 在 `statvfs` 失败时误返 `true` 的问题并增加本地安装前空间校验；限制 HTTP 下载上限为 256 MB；移除通配符 CORS `*` 并强制 `/api/install` 与 `/install/jobs` 使用 `POST`。
- **图形、CJK 字体与 CI 流水线**: 修复整数 Alpha 混合精度，在保留 `Century Gothic` 的同时惰性加载 PS4 系统 CJK 回退字体以清晰显示中文与日文，修复 `iconCache` 空指针写入，并加固 GitHub Actions（最小权限、`libssl1.1` SHA-256 校验、OpenOrbis 缓存、标签版本一致性校验与 `SHA256SUMS.txt`）。

</details>

<details>
<summary><b>Файлы и вложения к релизу (нажмите, чтобы развернуть)</b></summary>

- **Прикрепленные файлы**: Пакет `STORM_PS4_PKG_INSTALLER_2.1.3.pkg` и файл контрольных сумм `SHA256SUMS.txt` доступны в секции **Assets** ниже.
- **Контроль целостности**: Пакет собран из официального исходного кода через GitHub Actions с OpenOrbis PS4 Toolchain.
- **Установка**: Скачайте `STORM_PS4_PKG_INSTALLER_2.1.3.pkg` и установите на PlayStation 4 через GoldHEN Debug Settings или `STORM PS4 PKG SENDER`.

</details>
