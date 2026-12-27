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
