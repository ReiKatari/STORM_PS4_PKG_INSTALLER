> **Релиз 2.1.4** - *Переход нативного 1080p 60 FPS интерфейса PlayStation 4 на утвержденный дизайн STORM HYPER VELVET 2.0.0 и устранение критических дефектов по итогам полного аудита совета STORM TEAM v7.0: мьютекс-сериализация `InstallLocalPkg`, полная очистка видеопамяти и проверка `sceVideoOutRegisterBuffers`, резервирование закрывающих скобок JSON, удаление wildcard CORS и строгий JSON-парсер, тонкая 1px огранка панелей, гармоничные плашки статусов с белым текстом `#ffffff`, жирные заголовки и удаление сокращений во всех 16 локализациях.*

---

<details>
<summary><b>Deutsch</b></summary>

### Wichtige Änderungen und Verbesserungen

- **STORM HYPER VELVET 2.0.0 auf PS4 (1080p 60 FPS)**: Native MIDNIGHT-Farbpalette mit feinen 1px-Facettenrahmen (`DrawFacetedBox`), harmonisierten Status-Pills mit weißem Text (`#ffffff`, Kontrast >= 4.5:1), fetter Typografie für Kopfzeilen und Spalten sowie vergrößerter 18px-TV-Schrift und sauberem Text-Clipping.
- **Stabilität und Thread-Sicherheit**: Mutex-Schutz (`s_appInstUtilMutex`) in `InstallLocalPkg`, geprüfte Dateigrößen/Lesevorgänge in `Font::Font`, Fehlerprüfung bei `sceVideoOutRegisterBuffers` und vollständige Freigabe von Direct-Memory/Equeue in `~Scene2D`.
- **HTTP- und JSON-Härtung**: Entfernung von Wildcard-CORS (`*`), Hinzufügen von `X-Content-Type-Options: nosniff`, sicheres Reservieren schließender JSON-Klammern, striktes `ExtractJsonBool` sowie `\uXXXX`-Dekodierung in `ExtractJsonString`.
- **16-Sprachen-Qualität**: Entfernung hartkodierter Versionsnummern und Abkürzungen (`KAT`, `CAT`, `DIM.`, `FW`, `err`, `No BG`) in allen 16 Sprachen sowie Bounds-Guard in der Vollbild-Icon-Ansicht.

</details>

<details>
<summary><b>English</b></summary>

### Key changes and improvements

- **STORM HYPER VELVET 2.0.0 native PS4 UI (1080p 60 FPS)**: Updated MIDNIGHT palette tokens, added thin 1px directional faceted bevels (`DrawFacetedBox`) on tabs, rows, cards, and modals, harmonized jewel status/action pills strictly using `#ffffff` text (`>= 4.5:1`), added crisp faux-bold synthesis for header and column labels, bumped small TV typography to 18px, and clipped header telemetry lines to prevent overlap.
- **C++ runtime and graphics reliability**: Serialized `sceAppInstUtilAppInstallPkg` in `InstallLocalPkg` under `s_appInstUtilMutex` to prevent USB vs HTTP fallback races; added `ftell`/`fread` validation in `Font::Font(path, ...)`; checked `sceVideoOutRegisterBuffers` return status and added full resource cleanup (`sceKernelDeleteEqueue`, `sceVideoOutClose`, `sceKernelMunmap`, `sceKernelReleaseDirectMemory`) in `~Scene2D`.
- **HTTP API and JSON hardening**: Removed wildcard `Access-Control-Allow-Origin: *` and added `X-Content-Type-Options: nosniff`; reserved closing-brace headroom across all JSON array builders (`BuildAppDetailsJson`, `BuildSavesListJson`, `BuildVolumesJsonArray`, `HandleListTasks`, `/apps/list`); tightened `ExtractJsonBool` to require quoted keys and added `\uXXXX` escape decoding to `ExtractJsonString`.
- **16-language localization and safety**: Removed hardcoded version strings from `STR_APP_TITLE`, expanded remaining abbreviations across all 16 locales, localized the APU temperature header label, and fixed the fullscreen icon bounds check (`selectedRows[0] >= 0`) without null-inserting into `iconCache`.

</details>

<details>
<summary><b>Español</b></summary>

### Cambios clave y mejoras

- **Interfaz nativa PS4 STORM HYPER VELVET 2.0.0**: Paleta MIDNIGHT actualizada, biseles finos de 1px (`DrawFacetedBox`), insignias de estado con texto `#ffffff`, encabezados en negrita y fuente TV ampliada a 18px con recorte seguro.
- **Estabilidad y memoria C++**: Protección mutex en `InstallLocalPkg`, validación de `ftell`/`fread` en `Font::Font`, comprobación de `sceVideoOutRegisterBuffers` y liberación completa de memoria directa en `~Scene2D`.
- **API HTTP y JSON**: Eliminación de CORS `*`, reserva de cierre JSON en listas largas, `ExtractJsonBool` estricto y decodificación `\uXXXX`.
- **16 idiomas**: Eliminación de versiones fijas y abreviaturas en los 16 idiomas y verificación segura de `iconCache`.

</details>

<details>
<summary><b>Français</b></summary>

### Changements clés et améliorations

- **Interface PS4 STORM HYPER VELVET 2.0.0**: Palette MIDNIGHT canonique, biseaux fins de 1px (`DrawFacetedBox`), pastilles de statut harmonisées avec texte `#ffffff`, en-têtes en gras et police TV 18px avec découpe propre.
- **Stabilité C++ et vidéo**: Sérialisation mutex dans `InstallLocalPkg`, validation `ftell`/`fread` dans `Font::Font`, contrôle de `sceVideoOutRegisterBuffers` et libération complète dans `~Scene2D`.
- **Durcissement HTTP et JSON**: Suppression du CORS `*`, marge réservée pour les accolades fermantes JSON, `ExtractJsonBool` strict et décodage `\uXXXX`.
- **16 langues**: Suppression des versions codées en dur et des abréviations sur les 16 langues, plus contrôle de bornes sur l'aperçu d'icône.

</details>

<details>
<summary><b>Italiano</b></summary>

### Modifiche principali e miglioramenti

- **UI nativa PS4 STORM HYPER VELVET 2.0.0**: Palette MIDNIGHT aggiornata, bordi sfaccettati sottili da 1px (`DrawFacetedBox`), badge di stato con testo `#ffffff`, intestazioni in grassetto e testo TV portato a 18px.
- **Stabilità C++ e grafica**: Mutex su `InstallLocalPkg`, controlli `ftell`/`fread` in `Font::Font`, verifica `sceVideoOutRegisterBuffers` e rilascio completo in `~Scene2D`.
- **Sicurezza HTTP e JSON**: Rimozione CORS `*`, riserva chiusura JSON per liste grandi, `ExtractJsonBool` rigoroso e decodifica `\uXXXX`.
- **16 lingue**: Rimozione di versioni fisse e abbreviazioni (`CAT`, `DIM.`, `AVANZAM.`) in tutte le 16 lingue e fix di sicurezza `iconCache`.

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

### Principais alterações e melhorias

- **Interface nativa PS4 STORM HYPER VELVET 2.0.0**: Paleta MIDNIGHT atualizada, bordas finas de 1px (`DrawFacetedBox`), selos de status com texto `#ffffff`, cabeçalhos em negrito e fonte TV de 18px.
- **Estabilidade C++ e vídeo**: Proteção mutex em `InstallLocalPkg`, validação `ftell`/`fread` em `Font::Font`, verificação de `sceVideoOutRegisterBuffers` e limpeza completa em `~Scene2D`.
- **Segurança HTTP e JSON**: Remoção de CORS `*`, reserva de fechamento JSON, `ExtractJsonBool` estrito e decodificação `\uXXXX`.
- **16 idiomas**: Remoção de versões fixas e abreviações (`CAT`, `ATUALIZ.`) em todos os 16 idiomas e proteção de índice em `iconCache`.

</details>

<details>
<summary><b>Tiếng Việt</b></summary>

### Thay đổi và cải tiến chính

- **Giao diện PS4 STORM HYPER VELVET 2.0.0**: Cập nhật bảng màu MIDNIGHT, viền 1px (`DrawFacetedBox`), nhãn trạng thái chữ trắng `#ffffff`, tiêu đề in đậm và cỡ chữ TV 18px.
- **Ổn định C++ và đồ họa**: Khóa mutex trong `InstallLocalPkg`, kiểm tra `ftell`/`fread` trong `Font::Font`, kiểm tra `sceVideoOutRegisterBuffers` và giải phóng đầy đủ trong `~Scene2D`.
- **Bảo mật HTTP và JSON**: Gỡ CORS `*`, dự phòng đóng ngoặc JSON, siết chặt `ExtractJsonBool` và giải mã `\uXXXX`.
- **16 ngôn ngữ**: Gỡ chuỗi phiên bản cứng và từ viết tắt trên cả 16 ngôn ngữ, sửa kiểm tra chỉ mục `iconCache`.

</details>

<details>
<summary><b>Беларуская</b></summary>

### Ключавыя змены і паляпшэнні

- **Натыўны інтэрфейс PS4 STORM HYPER VELVET 2.0.0**: Палітра MIDNIGHT, тонкая 1px агранка (`DrawFacetedBox`), гарманічныя плашкі статусаў з белым тэкстам `#ffffff`, паўтлустыя загалоўкі і тэлевізійны шрыфт 18px.
- **Стабільнасць C++ і відэа**: М'ютэкс у `InstallLocalPkg`, праверка `ftell`/`fread` у `Font::Font`, кантроль `sceVideoOutRegisterBuffers` і поўнае вызваленне памяці ў `~Scene2D`.
- **Абарона HTTP і JSON**: Выдаленне wildcard CORS `*`, рэзерваванне закрываючых дужак JSON, строгі `ExtractJsonBool` і дэкадаванне `\uXXXX`.
- **16 моў**: Выдаленне жорсткіх нумароў версій і скарачэнняў ва ўсіх 16 мовах і праверка межаў у `iconCache`.

</details>

<details>
<summary><b>Русский</b></summary>

### Ключевые изменения и улучшения

- **Нативный дизайн STORM HYPER VELVET 2.0.0 на PS4 (1080p 60 FPS)**: Обновлена палитра MIDNIGHT, внедрена тонкая 1px направленная огранка панелей, вкладок, строк и модальных окон (`DrawFacetedBox`), добавлены гармоничные плашки статусов и действий с белым текстом `#ffffff` (контраст >= 4.5:1), реализован полужирный синтез для заголовков и столбцов, увеличен мелкий шрифт для ТВ с 16px до 18px и добавлено безопасное обрезание длинных строк телеметрии в шапке.
- **Надежность C++ и графического стека**: Вызов `sceAppInstUtilAppInstallPkg` в `InstallLocalPkg` защищен мьютексом `s_appInstUtilMutex` от гонок между USB и HTTP-установкой; добавлена проверка `ftell` и `fread` в `Font::Font(path, ...)`; включена проверка результата `sceVideoOutRegisterBuffers` и полное освобождение видеопамяти и очереди событий (`sceKernelDeleteEqueue`, `sceVideoOutClose`, `sceKernelMunmap`, `sceKernelReleaseDirectMemory`) в `~Scene2D`.
- **Укрепление HTTP API и JSON**: Полностью удален wildcard-заголовок `Access-Control-Allow-Origin: *` и добавлен `X-Content-Type-Options: nosniff`; зарезервирован запас под закрывающие скобки во всех генераторах JSON-массивов (`BuildAppDetailsJson`, `BuildSavesListJson`, `BuildVolumesJsonArray`, `HandleListTasks`, `/apps/list`); ужесточен разбор `ExtractJsonBool` и добавлено декодирование `\uXXXX` в `ExtractJsonString`.
- **16 языков и исправления UI**: Убран жесткий номер версии из `STR_APP_TITLE`, устранены сокращения (`KAT`, `CAT`, `DIM.`, `AVANZAM.`, `ATUALIZ.`, `FW`, `err`, `No BG`) во всех 16 локализациях, локализована подпись температуры APU и исправлена проверка границ в полноэкранном просмотре обложки без вставки пустых ключей в `iconCache`.

</details>

<details>
<summary><b>Українська</b></summary>

### Ключові зміни та покращення

- **Нативний інтерфейс PS4 STORM HYPER VELVET 2.0.0**: Оновлена палітра MIDNIGHT, тонка 1px огранка (`DrawFacetedBox`), гармонійні плашки статусів з білим текстом `#ffffff`, жирні заголовки та шрифт 18px для ТБ.
- **Стабільність C++ і графіки**: М'ютекс у `InstallLocalPkg`, перевірка `ftell`/`fread` у `Font::Font`, контроль `sceVideoOutRegisterBuffers` та повне звільнення відеопам'яті в `~Scene2D`.
- **Безпека HTTP та JSON**: Видалення wildcard CORS `*`, резервування закриваючих дужок JSON, суворий `ExtractJsonBool` і декодування `\uXXXX`.
- **16 мов**: Прибрано жорстку версію та скорочення у всіх 16 локалізаціях і виправлено перевірку `iconCache`.

</details>

<details>
<summary><b>اردو</b></summary>

### اہم تبدیلیاں اور بہتریاں

- **STORM HYPER VELVET 2.0.0 PS4 انٹرفیس**: MIDNIGHT پیلیٹ، باریک 1px بارڈرز (`DrawFacetedBox`)، سفید متن `#ffffff` کے ساتھ اسٹیٹس بیجز، بولڈ ہیڈرز اور 18px ٹی وی فونٹ۔
- **C++ اور گرافکس استحکام**: `InstallLocalPkg` میں میوٹیکس تحفظ، `Font::Font` میں محفوظ ریڈنگ، اور `~Scene2D` میں مکمل میموری صفائی۔
- **HTTP اور JSON تحفظ**: وائلڈ کارڈ CORS `*` کا خاتمہ، محفوظ JSON کلوزنگ مارجن، سخت `ExtractJsonBool` اور `\uXXXX` ڈیکوڈنگ۔
- **16 زبانیں**: تمام 16 زبانوں سے مخففات اور ہارڈ کوڈ ورژن کا خاتمہ اور `iconCache` باؤنڈز فکس۔

</details>

<details>
<summary><b>العربية</b></summary>

### التغييرات والتحسينات الرئيسية

- **واجهة PS4 بتصميم STORM HYPER VELVET 2.0.0**: ألوان MIDNIGHT المحدثة، حواف دقيقة 1px (`DrawFacetedBox`)، شارات حالة بنص أبيض `#ffffff`، عناوين عريضة وخط 18px للتلفاز.
- **استقرار C++ والرسوميات**: حماية `InstallLocalPkg` بـ mutex، والتحقق من `ftell`/`fread` في `Font::Font`، والتحقق من `sceVideoOutRegisterBuffers` وتنظيف كامل للذاكرة في `~Scene2D`.
- **تحصين HTTP وJSON**: إزالة CORS `*`، وحجز مساحة لإغلاق JSON في القوائم الطويلة، وتشديد `ExtractJsonBool` وفك ترميز `\uXXXX`.
- **16 لغة**: إزالة رقم الإصدار الثابت والاختصارات في جميع اللغات الـ 16 وإصلاح فحص الحدود في `iconCache`.

</details>

<details>
<summary><b>हिन्दी</b></summary>

### मुख्य बदलाव और सुधार

- **PS4 पर STORM HYPER VELVET 2.0.0 UI**: MIDNIGHT पैलेट, पतले 1px बॉर्डर (`DrawFacetedBox`), `#ffffff` टेक्स्ट वाले स्टेटस बैज, बोल्ड हेडर और 18px टीवी फ़ॉन्ट।
- **C++ और ग्राफिक्स स्थिरता**: `InstallLocalPkg` में म्यूटेक्स सुरक्षा, `Font::Font` में सुरक्षित फ़ाइल जांच और `~Scene2D` में पूर्ण वीडियो मेमोरी क्लीनअप।
- **HTTP और JSON सुरक्षा**: वाइल्डकार्ड CORS `*` हटाना, सुरक्षित JSON क्लोज़िंग मार्जिन, सख्त `ExtractJsonBool` और `\uXXXX` डिकोडिंग।
- **16 भाषाएं**: सभी 16 भाषाओं से हार्डकोड वर्ज़न व संक्षिप्त शब्द हटाना और `iconCache` बाउंड्स सुधार।

</details>

<details>
<summary><b>বাংলা</b></summary>

### মূল পরিবর্তন ও উন্নতি

- **PS4-এ STORM HYPER VELVET 2.0.0 UI**: MIDNIGHT প্যালেট, 1px সূক্ষ্ম বর্ডার (`DrawFacetedBox`), `#ffffff` টেক্সটসহ স্ট্যাটাস ব্যাজ, বোল্ড হেডার এবং 18px টিভি ফন্ট।
- **C++ ও গ্রাফিক্স স্থিতিশীলতা**: `InstallLocalPkg`-এ মিউটেক্স সুরক্ষা, `Font::Font`-এ ফাইল যাচাই এবং `~Scene2D`-এ সম্পূর্ণ ভিডিও মেমোরি ক্লিনআপ।
- **HTTP ও JSON সুরক্ষা**: ওয়াইল্ডকার্ড CORS `*` অপসারণ, নিরাপদ JSON ক্লোজিং মার্জিন, কঠোর `ExtractJsonBool` এবং `\uXXXX` ডিকোডিং।
- **১৬টি ভাষা**: সব ১৬টি ভাষা থেকে হার্ডকোড ভার্সন ও সংক্ষিপ্ত রূপ অপসারণ এবং `iconCache` বাউন্ডস ফিক্স।

</details>

<details>
<summary><b>日本語</b></summary>

### 主な変更と改善点

- **PS4 ネイティブ STORM HYPER VELVET 2.0.0 UI (1080p 60 FPS)**: MIDNIGHT パレット刷新、1px の繊細なファセット枠 (`DrawFacetedBox`)、白文字 `#ffffff` 統一のステータスバッジ、見出しの疑似ボールド描画、TV 向け 18px 小フォントおよびヘッダークリッピングを実装。
- **C++ ランタイムと描画の堅牢化**: `InstallLocalPkg` への `s_appInstUtilMutex` 追加、`Font::Font` の `ftell`/`fread` 検証、`sceVideoOutRegisterBuffers` のエラーチェックと `~Scene2D` での完全なリソース解放を実装。
- **HTTP API と JSON 強化**: ワイルドカード CORS `*` の削除と `X-Content-Type-Options: nosniff` 追加、全 JSON 配列ビルダーの閉じ括弧マージン確保、`ExtractJsonBool` 厳格化および `\uXXXX` デコードを追加。
- **16 言語品質**: `STR_APP_TITLE` からの固定バージョン削除、全 16 言語の略語解消、APU 温度ラベルの多言語化および `iconCache` 境界チェック修正を実施。

</details>

<details>
<summary><b>简体中文</b></summary>

### 主要更新与改进

- **PS4 原生 STORM HYPER VELVET 2.0.0 界面 (1080p 60 FPS)**: 更新 MIDNIGHT 配色，为标签、行、卡片和弹窗加入 1px 精致切面边框 (`DrawFacetedBox`)，统一采用 `#ffffff` 白色文字的状态徽章，新增标题与列名的加粗渲染，小字号提升至 18px 适配电视观看并增加头部裁剪防止重叠。
- **C++ 运行时与图形稳定性**: 为 `InstallLocalPkg` 中的 `sceAppInstUtilAppInstallPkg` 增加 `s_appInstUtilMutex` 互斥锁防止 USB 与 HTTP 并发竞争；在 `Font::Font` 中增加 `ftell`/`fread` 校验；校验 `sceVideoOutRegisterBuffers` 返回值并在 `~Scene2D` 中完整释放显存与事件队列。
- **HTTP API 与 JSON 加固**: 移除通配符 CORS `*` 并添加 `X-Content-Type-Options: nosniff`；为所有 JSON 数组构建器预留闭合括号余量；收紧 `ExtractJsonBool` 仅匹配带引号键名并在 `ExtractJsonString` 中支持 `\uXXXX` 解码。
- **16 种语言与界面修复**: 移除 `STR_APP_TITLE` 中的硬编码版本号，消除全部 16 种语言中的缩写，本地化 APU 温度标题并修复全屏图标预览的边界与 `iconCache` 空项插入问题。

</details>

<details>
<summary><b>Файлы и вложения к релизу (нажмите, чтобы развернуть)</b></summary>

- **Прикрепленные файлы**: Пакет `STORM_PS4_PKG_INSTALLER_2.1.4.pkg` и файл контрольных сумм `SHA256SUMS.txt` доступны в секции **Assets** ниже.
- **Контроль целостности**: Пакет собран из официального исходного кода через GitHub Actions с OpenOrbis PS4 Toolchain.
- **Установка**: Скачайте `STORM_PS4_PKG_INSTALLER_2.1.4.pkg` и установите на PlayStation 4 через GoldHEN Debug Settings или `STORM PS4 PKG SENDER`.

</details>
