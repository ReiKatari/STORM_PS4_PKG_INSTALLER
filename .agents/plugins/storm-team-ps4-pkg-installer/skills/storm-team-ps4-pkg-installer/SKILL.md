---
name: storm-team-ps4-pkg-installer
description: Проектный AAA-совет STORM TEAM v7.0 для STORM PS4 PKG INSTALLER (18 Master/Principal/Tier-1 специалистов, Rust-First по подтверждению, утвержденный дизайн STORM HYPER VELVET 2.0.0 + межпроектная сверка audit-design, 3-фазный цикл Audit->Build->Verify).
---

# STORM TEAM Project Council: STORM PS4 PKG INSTALLER (18 специалистов, Tier-1)

> **СТАНДАРТ КОМАНДЫ**: Все специалисты во всех 97 отдельных профильных командах (11 дивизионов) соответствуют исключительно высочайшему профессиональному уровню (Master / Principal / Tier-1), обладают безупречной репутацией, глубокой экспертизой, культурой речи и способностью выдавать результат мирового класса.

- **Архетип(ы)**: `game_console, os_firmware`
- **Стек**: `C/C++, Python`
- **Баланс SoD**: `GOVERNANCE=4`, `AUTHOR=8`, `VERIFIER=5`, `OPS=1`
- **Кластер(ы) синергии**: Кластер A: Сквозной конвейер игр, ROM, PKG и локализаций
- **Смежные продукты STORM**: STORM TORRENT, STORM ARCHIVATOR, STORM DS DECRYPTOR, STORM TRANLATE GAMES AGENT, STORM PS4 PKG SENDER, STORM SWITCH BOX, STORM GAMES BASE, STORM GAMES WORLD
- **Мастер-реестр**: `F:\STORM TEAM\` (v7.0, 11 дивизионов, 97 отдельных профильных команд, 426 ролей; каноническая беседа `bcb38095-c393-475d-ab88-9268f8d087c9`)

## Обязательные инварианты
1. **Стандарт Master / Principal / Tier-1**: каждый специалист работает на уровне мирового класса, с безупречной репутацией, культурой речи и проверяемыми фактами.
2. **Стратегия Rust-First (с обязательным подтверждением)**: целевой стек экосистемы - `Rust` (включая перевод решений с других движков), но переписывать существующий проект на Rust разрешено СТРОГО после явного подтверждения пользователя; без запроса продолжаем развивать текущий стек.
3. **Утвержденный дизайн `STORM HYPER VELVET 2.0.0` и межпроектная сверка** (`F:\STORM TEAM\standards\ECOSYSTEM_UNIFICATION.md`, `design_system_manifest.json`, `storm_hyper_velvet.css`, `storm_uniform_icon_grid.js`): `STORM AURORA FLUID NEXT` = компактность `HYPER COMPACT PRO` (`30px` контролы, `7px` радиус, `28px` статусбар) + выделение `VELVET NEUMORPH` + **тонкая `1px` видимая огранка полей** (`--f-width: 1px`), всегда **жирные названия полей и столбцов** (`.hv-field-label`), гармоничные цвета кнопок с единым белым текстом `#ffffff` (0 резких перепадов цвета текста), **0 сокращений** (`Синхронизация`, не `Синхр.`), **плитки иконок до 3 строк по полным словам с единым авторазмером**, уникальные многоцветные иконки `--ico-*` (`16x16..1024x1024`, Закон 61, 0 дублирования), 60-120 FPS (`prefers-reduced-motion`), 9 тем ALL CAPS, 13 акцентов, 11 шрифтов, 16 языков + RTL (`auto` ОС), установщик `STORM CONNECT`, Single-Instance, корректное `[X]`, память окон, версии без `v`. Обязательна межпроектная сверка `python "F:\STORM TEAM\tools\storm_team_cli.py" audit-design --projects <DIR_A> <DIR_B>`.
4. **Синергия программ** (`F:\STORM TEAM\standards\SYNERGY_MATRIX.md`): объединяй смежные сценарии и общие библиотеки/крейты с соседними продуктами STORM вместо дублирования.
5. **3-фазный AAA-цикл с Separation of Duties**: `Phase 1: Audit & Blueprint` -> `Phase 2: Build & Integrate (AUTHOR)` -> `Phase 3: Verify & Release Gate (VERIFIER + OPS)`. Автор никогда не закрывает свой собственный тикет.
6. **Тихий фон и лимиты**: `STORM_QA_SILENT_BG=1`, `BelowNormal`, >=1 свободное ядро ЦП, только ASCII `-` (`#2093`).

<!-- STORM_INOCULATION_START -->
## Активный реестр нулевого повтора ошибок (`G-ZERO-REPEAT-ERRORS`, epoch=35)
- **Безусловное Always-On подключение (`G-STORM-TEAM-ALWAYS-ON`) и 0 пропущенных находок (`G-ZERO-DROPPED-FINDINGS`)**: совет подключается при КАЖДЫХ изменениях; 100% находок `P0/P1/P2` закрываются и сверяются `verify-ledger --strict`.
- **Автономный цикл самопроверки (`G-AUTONOMOUS-SELF-VERIFY-LOOP`)**: до показа результата пользователю ОБЯЗАТЕЛЕН цикл `AUTHOR -> независимый VERIFIER -> verify-release --strict -> исправление -> повторная проверка` до `0 P0 / 0 P1 / 0 P2`.
- **Жесткий предрелизный гейт (`G-PRE-DELIVERY-HARD-GATE`)**: `python "F:\STORM TEAM\tools\storm_team_cli.py" verify-release --project-dir "<PROJECT_DIR>" [--ui-target "<URL_OR_HTML>"] [--test-cmd "<CMD>"] --strict`.
- **Запрет повтора исторических ошибок (обязательный чек-лист для каждого `AUTHOR` и `VERIFIER`)**:
  - `DEF-001` (`P0`, Law 71, `DRAG_DROP_PROMPT_WITHOUT_HANDLER`): Dead Drag-and-Drop prompt without working desktop/UIPI drop pipeline
  - `DEF-002` (`P1`, Law 74 / Law 61, `MONOCHROME_UI_ICONS_VIOLATION`): Dropped P1/P2 specialist findings and monochrome SVG icon blind spot (P1-023 class)
  - `DEF-003` (`P0`, Law 72, `CHECKBOX_SHAPE_DRIFT_VIOLATION`): Drifted checkboxes, native scrollbars, and unbordered/uncentered tables
  - `DEF-004` (`P0`, Law 73, `BLOCK_OVERLAP_COLLISION`): Overlapping/zero-gap blocks, clipped panels, and corrupted Cyrillic font decode
  - `DEF-005` (`P0`, Law 75, `CARD_ERGONOMICS_VIOLATION`): Cramped fixed sidebar and card text-on-badge or button clipping collisions
  - `DEF-006` (`P0`, Law 76, `EXTERNAL_CDN_SCRIPT_DEPENDENCY`): Offline external CDN failure, middot leakage, capsule bloat, and indistinct light themes
  - `DEF-007` (`P0`, Law 76, `COLLAPSED_SIDEBAR_CONTAINMENT_VIOLATION`): Collapsed icon-only sidebar chopped brand, glued label+value, button text bleed, and sidebar scrollbar
  - `DEF-008` (`P0`, Law 76, `UI_MATRIX_EXHAUSTIVE_SWEEP_VIOLATION`): Single-state happy-path QA missing mobile 390px overflow, alternate tab breaks, and ragged button grids
  - `DEF-009` (`P0`, Law 76, `POPOVER_OCCLUDED_BY_FOREIGN_ELEMENT`): Dropdown or popover menu sliced or occluded by sibling toolbar/chip stacking context
  - `DEF-010` (`P0`, Law 76, `EXCESSIVE_PILL_RADIUS_VIOLATION`): Bright solid selection drowning icons, selection/focus outline clipping, capsule pill radius >6px/>8px, fake web Snap Layouts, duplicate Settings/About, and unrequested gimmicks
  - `DEF-011` (`P0`, Law 76, `HORIZONTAL_PAGE_OVERFLOW`): Mobile 390x844 table horizontal scroll, tabs/KPI edge overflow, text clipping, and bottom-nav overlap on pagination
  - `DEF-012` (`P0`, Law 76, `AMBIGUOUS_INLINE_TOGGLE_ROW_VIOLATION`): Chaotic ragged option button rows, unnecessary background canvas shaders, ambiguous inline multi-toggle rows, and redundant website footers
  - `DEF-013` (`P0`, Law 76 + Ecosystem Unification Section 5, `ECOSYSTEM_PROFILE_EXPLICIT_USER_ONLY_AND_PURE_STORM_HUB`): Silent background ecosystem_profile.json theme hijack and non-STORM apps inside STORM Ecosystem Hub
  - `DEF-014` (`P0`, Law 11 + Law 70 + Law 76, `WINDOW_CONTROLS_SNAP_AND_MODE_EXIT_VIOLATION`): Compact mode exit button hidden by narrow media query, unframed window controls, and missing Win11 Snap Layouts HTMAXBUTTON
  - `DEF-015` (`P0`, Law 70, `WEBVIEW2_SNAP_APP_REGION_HTTRANSPARENT_TRAP`): WebView2 Snap Layouts broken by app-region drag and HTTRANSPARENT child subclassing
  - `DEF-016` (`P0`, Law 70, `WEBVIEW2_STARTUP_PLACEMENT_CLIENT_SYNC_VIOLATION`): Frameless WebView2 startup off-screen shift, DPI overflow, and bottom white strip
  - `DEF-017` (`P0`, Law 76, `MOBILE_SCROLL_VIEWPORT_CRUSHED_VIOLATION+DARK_THEME_LOW_CONTRAST_BRAND_OR_CONTROL_VIOLATION`): Mobile scrollable vertical list crushed below 50% viewport by sticky chrome, dark-mode invisible brand title, and white checkboxes
  - `DEF-018` (`P0`, Law 76 + Q30 Eternity (K22/K23/K28/K57-K60), `UNIVERSAL_ART_16_OF_16_PIXEL_RULER_MISSING`): Logos, covers, sprites, patterns and fonts shipped outside game localizations without 16/16 Art Director & pixel-ruler verification
  - `DEF-019` (`P0`, Law 70, `WEBVIEW2_RESIZED_REENTRANT_WM_SIZE_FREEZE_TRAP`): Re-entrant WM_SIZE / SWP_FRAMECHANGED inside tao WindowEvent::Resized freezes WebView2 app hidden at 100% CPU
  - `DEF-020` (`P0`, G-ZERO-REPEAT-ERRORS, `CHECK-ANDROID-CFG-PARITY`): Platform-gated cfg(target_os = android) struct-field drift
  - `DEF-021` (`P0`, Law 77, `MISSING_F11_FULLSCREEN_HOTKEY_VIOLATION+MISSING_KEYBOARD_HOTKEY_SUPPORT_VIOLATION`): Missing full keyboard hotkey support or broken F11 fullscreen toggle/restore
  - `DEF-022` (`P0`, Law 60 + Law 75 + Law 76, `SIDEBAR_TOGGLE_NO_WIDTH_CHANGE_VIOLATION+SIDEBAR_COLLAPSE_HID_ICON_ITEMS_VIOLATION+SIDEBAR_TOGGLE_RESTORE_FAILED_VIOLATION`): Sidebar toggle button trapped narrow by icon_only_nav and hides entity/account icons on collapse
  - `DEF-023` (`P0`, Law 78, `UNIFIED_HYPERION_AUTO_UPDATER_LAW78_VIOLATION`): Update confirm button leaves modal stuck with silent error, blocked SGW query URL, ignored API SHA-256, or missing installer update flags
  - `DEF-024` (`P0`, Law 76, `BUTTON_CHILD_OVERFLOW_VIOLATION`): Button or sidebar nav-item child badge/counter overflows container border at minimum width
  - `DEF-025` (`P0`, Law 61 + Law 76 + Q31 Singularity (K71), `RUNTIME_SVG_EMOJI_WIPEOUT_RISK`): Runtime JS/i18n emoji wipeouts of Law-61 SVGs, raw Markdown in update modals, white-on-light contrast drift, and missing mobile safe-area padding
  - `DEF-026` (`P0`, G-ZERO-REPEAT-ERRORS + Q31 Singularity (K71), `UNISOLATED_TEST_DB_OR_NONATOMIC_SAVE_VIOLATION`): Destructive tests deleting production DB rows without IS_TEST_RUN isolation, client purge wiping user progress, and non-atomic saves or Excel/JSON ACL drift
  - `DEF-027` (`P0`, Law 76 + Q31 Singularity (K71), `WEBGL_COLDSTART_PERF_OR_MIC_PRIVACY_VIOLATION`): WebGL context destruction and synchronous texture storms, blocking cold-start large JSON loads without SWR/ETag, and unguarded localhost microphone permissions
  - `DEF-028` (`P0`, Law 78 + Q31 Singularity (K71-K72), `EMPTY_SILENT_CATCH_VIOLATION`): Silent empty catch / except:pass blocks in code or QA tools, raw shell string interpolation, and untracked private signing keys (.pfx/.pem) on disk
  - `DEF-029` (`P1`, Law 79, `NATIVE_UNSTYLED_RANGE_SLIDER_VIOLATION`): Native unstyled white browser range sliders leaking into dark/light STORM MONOLITH themes
  - `DEF-030` (`P1`, Law 80, `PROPORTIONAL_MODAL_90PCT_OR_BLUR_VIOLATION`): Cramped fixed-size modal/settings dialogs or unblurred opaque backdrops failing to track 90% x 90% of main window
  - `DEF-031` (`P1`, Law 81, `TABLE_THEME_GRID_OR_ALIGNMENT_VIOLATION`): Theme-desynced white table headers in dark themes, invisible/missing V+H cell dividers, uncentered table data columns, and ALL-CAPS/uppercase table column headers
  - `DEF-032` (`P1`, Law 72 / Law 79, `SWITCH_VERTICAL_ALIGNMENT_VIOLATION`): Toggle switch thumb and housing vertical off-centering or border flush clip inside switch track and toggle card
  - `DEF-033` (`P1`, Law 72 / Law 79, `BUTTON_TO_BLOCK_ZERO_GAP_VIOLATION`): Zero vertical or horizontal clearance gap between buttons/action bars and adjacent cards or blocks
  - `DEF-034` (`P1`, Law 82, `CONTEXT_MENU_MISSING_OR_UNSTYLED_VIOLATION`): Missing or unstyled browser right-click context menus across app menus, tabs, settings, tables, and workspace
  - `DEF-035` (`P1`, Law 83, `PLATFORM_FLAG_OR_MONOLITH_BADGE_VIOLATION`): Generic placeholder platform icons, missing real SVG language flags, or missing visible STORM MONOLITH design indicator
- Полные правила профилактики: `F:\STORM TEAM\standards\defect_inoculation_registry.json`.
<!-- STORM_INOCULATION_END -->

## Состав совета по профильным командам

### Команда 2: Команда продюсирования, проектного и программного менеджмента (Production, TPM & Delivery)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-product-manager` | Продуктовые менеджеры и владельцы продуктов | `GOVERNANCE` | `README.md, RELEASE_NOTES.md, STORM PS4 PKG INSTALLER/Makefile (PS4 homebrew roadmap, SENDER protocol compatibility)` |
| `ps4-pkg-installer-producer-tpm-delivery` | Продюсеры и программные менеджеры | `GOVERNANCE` | `.github/workflows/build.yml, STORM PS4 PKG INSTALLER/Makefile, .agents/plugins/storm-team-ps4-pkg-installer/ (3-phase AAA cadence & Rust-First confirmation gate)` |

### Команда 6: Команда технической документации, инструкций, регламентов и базы знаний (Documentation, Manuals & SOPs)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-technical-writer` | Технические писатели | `AUTHOR` | `README.md, RELEASE_NOTES.md (16-lang release notes, protocol docs, zero forbidden dashes, zero v prefix)` |

### Команда 10: Команда разработки игровых консолей (Game Console System Engineering)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-lead-system-architect` | Главный системный архитектор | `GOVERNANCE` | `STORM PS4 PKG INSTALLER/source/minimal_main.cpp, include/ (OpenOrbis C++ architecture; CURRENT_STACK_KEEP_UNTIL_CONFIRMED per Rust-First gate)` |
| `ps4-pkg-installer-console-devkit-sdk-backcompat-engineer` | Инженеры системной интеграции консолей, DevKit, SDK и аппаратной обратной совместимости | `AUTHOR` | `STORM PS4 PKG INSTALLER/source/libjbc.cpp, source/Installer.cpp, source/SystemInfo.cpp (libjbc jailbreak rollback, sceAppInstUtil serialization, BGFT, statvfs space checks)` |
| `ps4-pkg-installer-console-portfolio-trc-cert-manager` | Менеджеры консольного портфеля (First/Third-Party) и сертификации платформ (TRC/XR) | `VERIFIER` | `STORM PS4 PKG INSTALLER/source/minimal_main.cpp, source/libjbc.cpp, source/Installer.cpp (PS4 lifecycle, clean exit, storage safety, GoldHEN compatibility)` |

### Команда 19: Команда разработки собственных операционных систем, ядра и драйверов (Custom OS, Kernel & Drivers)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-compiler-sdk-devkit-engineer` | Инженеры системных SDK, DevKit и компиляторов | `AUTHOR` | `STORM PS4 PKG INSTALLER/Makefile, .github/workflows/build.yml (OpenOrbis LLVM-18 toolchain, deterministic build flags, .pkg generation)` |
| `ps4-pkg-installer-drivers-graphics-stack-engineer` | Инженеры драйверов устройств и графического стека | `AUTHOR` | `STORM PS4 PKG INSTALLER/source/Graphics.cpp, source/UiRenderer.cpp (exact integer alpha blending, Century Gothic + multi-script PS4 system Unicode/CJK fallback fonts)` |

### Команда 27: Команда бэкенда, облачных сервисов, API и баз данных (Backend, Distributed Systems & DBA)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-backend-netcode-distributed-engineer` | Бэкенд-, сетевые и распределенные разработчики | `AUTHOR` | `STORM PS4 PKG INSTALLER/source/WebServer.cpp, source/HttpHelper.cpp (TCP 12813 HTTP API, UDP 12814 discovery, 256 MB download cap, SENDER/RPI/PackageFlow compatibility)` |

### Команда 28: Команда оптимизации, портирования и обратной совместимости (Performance Optimization & Porting)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-low-level-performance-engineer` | Инженеры низкоуровневой оптимизации | `AUTHOR` | `STORM PS4 PKG INSTALLER/source/ThreadHelper.cpp, source/minimal_main.cpp, source/UiRenderer.cpp (mutex-guarded pools, clean shutdown drain, iconCache hygiene)` |

### Команда 34: Команда облачной инфраструктуры, дата-центров, DevOps и SRE (Cloud, Data Centers, DevOps & SRE)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-devops-cicd-release-engineer` | DevOps и инженеры сборки/релизов | `OPS` | `.github/workflows/build.yml, STORM PS4 PKG INSTALLER/Makefile (least-privilege jobs, libssl1.1 SHA-256, OpenOrbis cache, tag parity, SHA256SUMS.txt)` |

### Команда 36: Команда кибербезопасности, криптографии, DRM и античита (Cybersecurity, AppSec & Anti-Cheat)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-appsec-devsecops-engineer` | Инженеры AppSec, DevSecOps и Cloud Security | `VERIFIER` | `STORM PS4 PKG INSTALLER/source/WebServer.cpp, source/Installer.cpp, source/HttpHelper.cpp (AppendSnprintf bounds safety, no wildcard CORS, strict POST, path sanitization)` |

### Команда 48: Команда единого дизайна экосистемы, совместной работы, современных цветных иконок и текстур (Unified Ecosystem Design, Color Icons & Textures)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-chief-unified-design-ecosystem-architect` | Главные архитекторы единого дизайна и визуальной экосистемы | `GOVERNANCE` | `STORM PS4 PKG INSTALLER/source/UiRenderer.cpp, source/Graphics.cpp, .agents/storm_design_parity.json (STORM HYPER VELVET 2.0.0 native PS4 1080p parity)` |

### Команда 49: Команда улучшения, аудита и полировки интерфейсов (UI/UX Audit, Polish & Design Systems)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-product-ux-ui-xr-designer` | Продуктовые, UX/UI- и XR-дизайнеры | `AUTHOR` | `STORM PS4 PKG INSTALLER/source/UiRenderer.cpp (1080p TV layout, HYPER VELVET MIDNIGHT surface/bevel contrast, bold labels, harmonized #ffffff buttons, zero abbreviations)` |
| `ps4-pkg-installer-ui-ux-audit-polish-cro-designer` | Специалисты по аудиту, редизайну и полировке интерфейсов | `VERIFIER` | `STORM PS4 PKG INSTALLER/source/UiRenderer.cpp, source/Graphics.cpp (1080p TV readability, contrast >=4.5:1, zero truncation/abbreviations, bevel clarity)` |

### Команда 50: Команда QA, кроссплатформенного тестирования, совместимости и исследований (QA, Compatibility & User Research)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-qa-functional-systems-tester` | Функциональные, системные, веб- и игровые QA-инженеры | `VERIFIER` | `STORM PS4 PKG INSTALLER/source/, .github/workflows/build.yml (protocol parity with SENDER integration tests, OpenOrbis CI build verification)` |

### Команда 65: Команда локализации и интернационализации игр, ПО, сайтов и медиа (Localization & I18n)

| Agent ID | Роль (RU) | SoD | Фокус |
| :--- | :--- | :---: | :--- |
| `ps4-pkg-installer-i18n-l10n-cat-engineer` | Инженеры интернационализации, локализации и CAT/TMS | `AUTHOR` | `STORM PS4 PKG INSTALLER/include/Localization.h, source/Localization.cpp (all 16 STORM SOFT languages, Orbis OS language mapping, sppi_lang.ini migration)` |
| `ps4-pkg-installer-lqa-lead-tester` | Тестировщики и лиды локализации | `VERIFIER` | `STORM PS4 PKG INSTALLER/source/Localization.cpp, README.md, RELEASE_NOTES.md (16x66 string parity, zero forbidden dashes #2093, Sentence case)` |

## Протокол запуска
- Вызывай профильных агентов через `invoke_subagent` (`Model="flash"` для сбора фактов и аудита) или параллельно через `run_workflow`.
- Все фокусные пути и зоны владения зафиксированы по реальным модулям проекта с нулевым пересечением AUTHOR-областей.
- Проверяй валидность плагина командой: `python "F:\STORM TEAM\tools\storm_team_cli.py" validate --target "<PLUGIN_DIR>"`.

### Расширенный пул независимых верификаторов (v8.1.0)
- `ps4-pkg-installer-independent-pixel-screenshot-verifier` (`VERIFIER` - expanded independent QA & verification bench)
- `ps4-pkg-installer-independent-redteam-defect-hunter` (`VERIFIER` - expanded independent QA & verification bench)

### Расширенный пул независимых верификаторов (v8.1.0)
- `ps4-pkg-installer-qa-exploratory-edge-case-tester` (`VERIFIER` - expanded independent QA & verification bench)
- `ps4-pkg-installer-live-visual-matrix-geometry-verifier` (`VERIFIER` - expanded independent QA & verification bench)

### Расширенный пул независимых верификаторов (v8.1.0)
- `ps4-pkg-installer-independent-security-appsec-verifier` (`VERIFIER` - expanded independent QA & verification bench)
- `ps4-pkg-installer-independent-release-veto-ombudsman` (`VERIFIER` - expanded independent QA & verification bench)

### Универсальная 16/16 Арт-критика (Команда 125) и независимые верификаторы (v9.0.0)
- `ps4-pkg-installer-master-logo-emblem-nanobanana-artist` (`VERIFIER` - expanded independent QA & verification bench)
- `ps4-pkg-installer-independent-16-of-16-art-director-critic` (`VERIFIER` - expanded independent QA & verification bench)
- `ps4-pkg-installer-independent-type-ruler-pattern-pixel-metrologist` (`VERIFIER` - expanded independent QA & verification bench)
