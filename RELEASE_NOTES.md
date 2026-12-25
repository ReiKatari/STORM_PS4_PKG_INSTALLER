> **Релиз 2.1.2** - *Модульный рефакторинг рендеринга таблиц и вкладок (вынесено в `include/UiRenderer.h` и `source/UiRenderer.cpp`), обновление системы сборки `Makefile` и актуализация идентификаторов версии `2.1.2` во всех сетевых заголовках, JSON-ответах и локализации интерфейса.*

---

<details>
<summary><b>Deutsch</b></summary>

### Wichtige Änderungen und Verbesserungen

- **Modulares UI-Refactoring**: Tabellen- und Tab-Rendering wurden aus `minimal_main.cpp` in `include/UiRenderer.h` und `source/UiRenderer.cpp` ausgelagert (60 FPS unverändert).
- **Build und Version 2.1.2**: `Makefile`, `HttpHelper.cpp`, `Installer.cpp`, `WebServer.cpp`, `Localization.cpp` und `minimal_main.cpp` wurden auf `2.1.2` aktualisiert.

</details>

<details>
<summary><b>English</b></summary>

### Key changes and improvements

- **Modular UI renderer refactor**: Extracted table and tab rendering out of `source/minimal_main.cpp` into `include/UiRenderer.h` and `source/UiRenderer.cpp` while keeping the 60 FPS zero-hitch pipeline intact.
- **Build and version parity**: Updated `Makefile` and bumped all HTTP User-Agent, JSON API revision, log, and localization version strings to `2.1.2`.

</details>

<details>
<summary><b>Español</b></summary>

### Cambios clave y mejoras

- **Refactorización modular de la interfaz**: El renderizado de tablas y pestañas se extrajo de `minimal_main.cpp` a `include/UiRenderer.h` y `source/UiRenderer.cpp`.
- **Actualización de compilación y versión 2.1.2**: Actualizados `Makefile`, `HttpHelper.cpp`, `Installer.cpp`, `WebServer.cpp`, `Localization.cpp` y `minimal_main.cpp`.

</details>

<details>
<summary><b>Français</b></summary>

### Changements clés et améliorations

- **Refactorisation modulaire de l'interface**: Le rendu des tableaux et onglets a été extrait de `minimal_main.cpp` vers `include/UiRenderer.h` et `source/UiRenderer.cpp`.
- **Mise à jour build et version 2.1.2**: `Makefile`, `HttpHelper.cpp`, `Installer.cpp`, `WebServer.cpp`, `Localization.cpp` et `minimal_main.cpp` passent en `2.1.2`.

</details>

<details>
<summary><b>Italiano</b></summary>

### Modifiche principali e miglioramenti

- **Refactoring modulare dell'interfaccia**: Il rendering di tabelle e schede è stato estratto da `minimal_main.cpp` in `include/UiRenderer.h` e `source/UiRenderer.cpp`.
- **Aggiornamento build e versione 2.1.2**: Aggiornati `Makefile`, `HttpHelper.cpp`, `Installer.cpp`, `WebServer.cpp`, `Localization.cpp` e `minimal_main.cpp`.

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

### Principais alterações e melhorias

- **Refatoração modular da interface**: A renderização de tabelas e abas foi extraída de `minimal_main.cpp` para `include/UiRenderer.h` e `source/UiRenderer.cpp`.
- **Atualização de build e versão 2.1.2**: `Makefile`, `HttpHelper.cpp`, `Installer.cpp`, `WebServer.cpp`, `Localization.cpp` e `minimal_main.cpp` atualizados para `2.1.2`.

</details>

<details>
<summary><b>Tiếng Việt</b></summary>

### Thay đổi và cải tiến chính

- **Tách mô-đun giao diện**: Tách phần vẽ bảng và tab từ `minimal_main.cpp` sang `include/UiRenderer.h` và `source/UiRenderer.cpp`, giữ nguyên 60 FPS.
- **Cập nhật build và phiên bản 2.1.2**: Cập nhật `Makefile` và phiên bản `2.1.2` trong `HttpHelper.cpp`, `Installer.cpp`, `WebServer.cpp`, `Localization.cpp` và `minimal_main.cpp`.

</details>

<details>
<summary><b>Беларуская</b></summary>

### Ключавыя змены і паляпшэнні

- **Модульны рэфактарынг інтэрфейсу**: Вынесены рэндэрынг табліц і ўкладак з `minimal_main.cpp` у `include/UiRenderer.h` і `source/UiRenderer.cpp` з захаваннем 60 FPS.
- **Абнаўленне версіі і зборкі**: Абноўлены `Makefile` і версія `2.1.2` у `HttpHelper.cpp`, `Installer.cpp`, `WebServer.cpp`, `Localization.cpp` і `minimal_main.cpp`.

</details>

<details>
<summary><b>Русский</b></summary>

### Ключевые изменения и улучшения

- **Модульный рефакторинг интерфейса**: Рендеринг таблиц и вкладок выделен из `source/minimal_main.cpp` в отдельные модули `include/UiRenderer.h` и `source/UiRenderer.cpp` с сохранением плавности 60 FPS.
- **Сборка и версия 2.1.2**: Обновлен `Makefile` и актуализированы строки версии `2.1.2` в `HttpHelper.cpp`, `Installer.cpp`, `WebServer.cpp`, `Localization.cpp` и `minimal_main.cpp`.

</details>

<details>
<summary><b>Українська</b></summary>

### Ключові зміни та покращення

- **Модульний рефакторинг інтерфейсу**: Рендеринг таблиць і вкладок винесено з `minimal_main.cpp` у `include/UiRenderer.h` та `source/UiRenderer.cpp` зі збереженням 60 FPS.
- **Оновлення збірки та версії 2.1.2**: Оновлено `Makefile` та версію `2.1.2` у `HttpHelper.cpp`, `Installer.cpp`, `WebServer.cpp`, `Localization.cpp` і `minimal_main.cpp`.

</details>

<details>
<summary><b>اردو</b></summary>

### اہم تبدیلیاں اور بہتریاں

- **ماڈیولر UI ریفیکٹر**: ٹیبل اور ٹیب رینڈرنگ کو `minimal_main.cpp` سے `include/UiRenderer.h` اور `source/UiRenderer.cpp` میں منتقل کیا گیا۔
- **بلڈ اور ورژن 2.1.2**: `Makefile` اور تمام نیٹ ورک و لوکلائزیشن فائلوں کو `2.1.2` پر اپ ڈیٹ کیا گیا۔

</details>

<details>
<summary><b>العربية</b></summary>

### التغييرات والتحسينات الرئيسية

- **تنظيم معماري للواجهة**: فصل رسم الجداول والتبويبات في `include/UiRenderer.h` و`source/UiRenderer.cpp` مع الحفاظ على أداء 60 FPS.
- **تحديث نظام البناء والإصدار**: تحديث `Makefile` ومعرفات الإصدار `2.1.2` في `HttpHelper.cpp` و`Installer.cpp` و`WebServer.cpp` و`Localization.cpp`.

</details>

<details>
<summary><b>हिन्दी</b></summary>

### मुख्य बदलाव और सुधार

- **मॉड्यूलर UI रीफैक्टर**: टेबल और टैब रेंडरिंग को `minimal_main.cpp` से `include/UiRenderer.h` और `source/UiRenderer.cpp` में अलग किया गया।
- **बिल्ड और संस्करण 2.1.2**: `Makefile` और सभी नेटवर्क/लोकलाइजेशन फाइलों में संस्करण `2.1.2` अपडेट किया गया।

</details>

<details>
<summary><b>বাংলা</b></summary>

### মূল পরিবর্তন ও উন্নতি

- **মডুলার UI রিফ্যাক্টর**: টেবিল ও ট্যাব রেন্ডারিং `minimal_main.cpp` থেকে `include/UiRenderer.h` এবং `source/UiRenderer.cpp` ফাইলে আলাদা করা হয়েছে।
- **বিল্ড ও সংস্করণ আপডেট**: `Makefile` এবং সব HTTP/JSON/Localization ফাইলে সংস্করণ `2.1.2` আপডেট করা হয়েছে।

</details>

<details>
<summary><b>日本語</b></summary>

### 主な変更と改善点

- **UIレンダラーのモジュール化**: テーブルとタブの描画処理を `minimal_main.cpp` から `include/UiRenderer.h` および `source/UiRenderer.cpp` に分離しました。
- **ビルドとバージョン 2.1.2 更新**: `Makefile`、`HttpHelper.cpp`、`Installer.cpp`、`WebServer.cpp`、`Localization.cpp`、`minimal_main.cpp` のバージョンを `2.1.2` に更新しました。

</details>

<details>
<summary><b>简体中文</b></summary>

### 主要更新与改进

- **界面渲染模块化重构**: 将表格与标签页渲染从 `minimal_main.cpp` 拆分为 `include/UiRenderer.h` 与 `source/UiRenderer.cpp`，保持 60 FPS 流畅度。
- **构建与版本 2.1.2 同步**: 更新 `Makefile` 及 `HttpHelper.cpp`、`Installer.cpp`、`WebServer.cpp`、`Localization.cpp`、`minimal_main.cpp` 中的版本号为 `2.1.2`。

</details>

<details>
<summary><b>Файлы и вложения к релизу (нажмите, чтобы развернуть)</b></summary>

- **Прикрепленные файлы**: Пакет `STORM_PS4_PKG_INSTALLER_2.1.2.pkg` доступен в секции **Assets** ниже.
- **Контроль целостности**: Пакет собран из официального исходного кода через GitHub Actions с OpenOrbis PS4 Toolchain.
- **Установка**: Скачайте `STORM_PS4_PKG_INSTALLER_2.1.2.pkg` и установите на PlayStation 4 через GoldHEN Debug Settings или `STORM PS4 PKG SENDER`.

</details>
