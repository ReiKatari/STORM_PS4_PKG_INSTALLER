#include "../include/Localization.h"
#include "../include/Common.h"
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dlfcn.h>

static AppLanguage s_currentLanguage = AppLanguage::English;

static const char* s_translations[6][STR_COUNT] = {
    // 0: Russian
    {
        "STORM PS4 PKG INSTALLER 2.1.1",
        "В СЕТИ",
        "ОФФЛАЙН",
        "ЗАВЕРШЕНО",
        "СКАЧИВАНИЕ",
        "УСТАНОВКА",
        "В ОЧЕРЕДИ",
        "ПОДГОТОВКА",
        "ОШИБКА",
        "ID",
        "ТИП",
        "ИКОНКА",
        "НАЗВАНИЕ",
        "TITLE ID",
        "РАЗМЕР",
        "СТАТУС",
        "ПРОГРЕСС",
        "ИГРА",
        "ПАТЧ",
        "DLC",
        "ТЕМА",
        "Управление задачей",
        "Удалить / отменить задачу",
        "Назад (Круг)",
        "X - выбор",
        "Нажмите любую кнопку для закрытия",
        "△ Сменить язык",
        "Иконка отсутствует",
        "Задача остановлена",
        "Задача удалена из списка",
        "Нет фона",
        "Система готова",
        "Ожидание пакетов...",
        "Русский",
        "Хранилище",
        "свободно из",
        "Недостаточно свободного места на диске!",
        "Мало места",
        "Модель",
        "UDP поиск: 12814",
        "L2/R2 - вкладки  |  L1/R1 - страница  |  X - действие  |  □ - обложка/обновить  |  △ - язык",
        "Очередь",
        "USB PKG",
        "Каталог ПК",
        "Пауза / Продолжить",
        "Остановить",
        "Удалить",
        "Очистить завершенные",
        "Установить",
        "Темп. APU",
        "USB PKG не найдены",
        "Подключите SENDER на ПК",
        "ПАУЗА",
        "ОСТАНОВЛЕНО",
        "X - УСТАНОВИТЬ",
        "X - В ОЧЕРЕДЬ",
        "НА USB",
        "НА ПК",
        "Загрузка каталога ПК...",
        "Загрузка...",
        "Сканирование USB...",
        "ПО",
        "КБ",
        "МБ",
        "ГБ",
        "ошибка"
    },
    // 1: English
    {
        "STORM PS4 PKG INSTALLER 2.1.1",
        "ONLINE",
        "OFFLINE",
        "COMPLETED",
        "DOWNLOADING",
        "INSTALLING",
        "PENDING",
        "PREPARING",
        "ERROR",
        "ID",
        "CAT",
        "ICON",
        "TITLE",
        "TITLE ID",
        "SIZE",
        "STATUS",
        "PROGRESS",
        "GAME",
        "UPDATE",
        "DLC",
        "THEME",
        "Manage task",
        "Delete / cancel task",
        "Back (Circle)",
        "X - select",
        "Press any button to close",
        "△ Change language",
        "No icon available",
        "Task stopped",
        "Task removed from list",
        "No BG",
        "System ready",
        "Waiting for packages...",
        "English",
        "Storage",
        "free of",
        "Not enough free disk space!",
        "Low space",
        "Model",
        "UDP beacon: 12814",
        "L2/R2 - tabs  |  L1/R1 - page  |  X - action  |  □ - cover/refresh  |  △ - language",
        "Queue",
        "USB PKGs",
        "PC Catalog",
        "Pause / Resume",
        "Stop",
        "Remove",
        "Clear finished",
        "Install",
        "APU Temp",
        "No USB PKGs found",
        "Connect SENDER on PC",
        "PAUSED",
        "STOPPED",
        "X - INSTALL",
        "X - QUEUE",
        "ON USB",
        "ON PC",
        "Loading PC catalog...",
        "Loading...",
        "Scanning USB...",
        "FW",
        "KB",
        "MB",
        "GB",
        "err"
    },
    // 2: Deutsch
    {
        "STORM PS4 PKG INSTALLER 2.1.1",
        "ONLINE",
        "OFFLINE",
        "ABGESCHLOSSEN",
        "HERUNTERLADEN",
        "INSTALLATION",
        "WARTESCHLANGE",
        "VORBEREITUNG",
        "FEHLER",
        "ID",
        "KAT",
        "SYMBOL",
        "TITEL",
        "TITLE ID",
        "GRÖSSE",
        "STATUS",
        "FORTSCHRITT",
        "SPIEL",
        "UPDATE",
        "DLC",
        "DESIGN",
        "Aufgabe verwalten",
        "Aufgabe löschen / abbrechen",
        "Zurück (Kreis)",
        "X - auswählen",
        "Beliebige Taste zum Schließen",
        "△ Sprache ändern",
        "Kein Symbol verfügbar",
        "Aufgabe angehalten",
        "Aufgabe aus Liste entfernt",
        "Kein Hintergrund",
        "System bereit",
        "Warte auf Pakete...",
        "Deutsch",
        "Speicher",
        "frei von",
        "Nicht genügend freier Speicherplatz!",
        "Wenig Speicher",
        "Modell",
        "UDP Suche: 12814",
        "L2/R2 - Tabs  |  L1/R1 - Seite  |  X - Aktion  |  □ - Cover/Aktualisieren  |  △ - Sprache",
        "Warteschlange",
        "USB PKGs",
        "PC-Katalog",
        "Pause / Fortsetzen",
        "Stoppen",
        "Entfernen",
        "Fertige leeren",
        "Installieren",
        "APU Temp",
        "Keine USB PKGs gefunden",
        "SENDER am PC verbinden",
        "PAUSIERT",
        "GESTOPPT",
        "X - INSTALLIEREN",
        "X - WARTESCHLANGE",
        "AUF USB",
        "AUF PC",
        "Lade PC-Katalog...",
        "Wird geladen...",
        "Durchsuche USB...",
        "FW",
        "KB",
        "MB",
        "GB",
        "Fehler"
    },
    // 3: Français
    {
        "STORM PS4 PKG INSTALLER 2.1.1",
        "EN LIGNE",
        "HORS LIGNE",
        "TERMINÉ",
        "TÉLÉCHARGEMENT",
        "INSTALLATION",
        "EN ATTENTE",
        "PRÉPARATION",
        "ERREUR",
        "ID",
        "CAT",
        "ICÔNE",
        "TITRE",
        "TITLE ID",
        "TAILLE",
        "STATUT",
        "PROGRESSION",
        "JEU",
        "MAJ",
        "DLC",
        "THÈME",
        "Gérer la tâche",
        "Supprimer / annuler la tâche",
        "Retour (Cercle)",
        "X - choisir",
        "Appuyez sur une touche pour fermer",
        "△ Changer de langue",
        "Aucune icône disponible",
        "Tâche arrêtée",
        "Tâche supprimée de la liste",
        "Pas d'arrière-plan",
        "Système prêt",
        "En attente de paquets...",
        "Français",
        "Stockage",
        "libre sur",
        "Espace disque libre insuffisant !",
        "Espace faible",
        "Modèle",
        "UDP balise: 12814",
        "L2/R2 - onglets  |  L1/R1 - page  |  X - action  |  □ - jaquette/actualiser  |  △ - langue",
        "File",
        "PKG USB",
        "Catalogue PC",
        "Pause / Reprendre",
        "Arrêter",
        "Supprimer",
        "Effacer terminés",
        "Installer",
        "Temp APU",
        "Aucun PKG USB trouvé",
        "Connectez SENDER sur PC",
        "EN PAUSE",
        "ARRÊTÉ",
        "X - INSTALLER",
        "X - FILE",
        "SUR USB",
        "SUR PC",
        "Chargement du catalogue PC...",
        "Chargement...",
        "Analyse USB...",
        "FW",
        "Ko",
        "Mo",
        "Go",
        "err"
    },
    // 4: 简体中文
    {
        "STORM PS4 PKG INSTALLER 2.1.1",
        "在线",
        "离线",
        "已完成",
        "下载中",
        "安装中",
        "排队中",
        "准备中",
        "错误",
        "序号",
        "类别",
        "图标",
        "标题",
        "TITLE ID",
        "大小",
        "状态",
        "进度",
        "游戏",
        "更新",
        "DLC",
        "主题",
        "管理任务",
        "删除 / 取消任务",
        "返回 (圆形键)",
        "X - 确认",
        "按任意键关闭",
        "△ 切换语言",
        "无可用图标",
        "任务已停止",
        "任务已从列表移除",
        "无背景",
        "系统就绪",
        "等待安装包...",
        "简体中文",
        "存储空间",
        "可用 / 共",
        "主机磁盘剩余空间不足！",
        "空间不足",
        "型号",
        "UDP 发现: 12814",
        "L2/R2 - 标签页  |  L1/R1 - 翻页  |  X - 操作  |  □ - 封面/刷新  |  △ - 语言",
        "队列",
        "USB PKG",
        "PC 目录",
        "暂停 / 继续",
        "停止",
        "移除",
        "清除已完成",
        "安装",
        "APU 温度",
        "未找到 USB PKG",
        "请在 PC 上连接 SENDER",
        "已暂停",
        "已停止",
        "X - 安装",
        "X - 加入队列",
        "USB 本地",
        "PC 远程",
        "正在加载 PC 目录...",
        "加载中...",
        "正在扫描 USB...",
        "系统",
        "KB",
        "MB",
        "GB",
        "错误"
    },
    // 5: 日本語
    {
        "STORM PS4 PKG INSTALLER 2.1.1",
        "オンライン",
        "オフライン",
        "完了",
        "ダウンロード中",
        "インストール中",
        "待機中",
        "準備中",
        "エラー",
        "ID",
        "種別",
        "アイコン",
        "タイトル",
        "TITLE ID",
        "サイズ",
        "状態",
        "進行度",
        "ゲーム",
        "更新",
        "DLC",
        "テーマ",
        "タスク管理",
        "タスク削除 / 中止",
        "戻る (丸ボタン)",
        "X - 選択",
        "ボタンを押して閉じる",
        "△ 言語変更",
        "アイコンなし",
        "タスク停止",
        "タスクをリストから削除",
        "背景なし",
        "準備完了",
        "パッケージ待機中...",
        "日本語",
        "ストレージ",
        "空き / 合計",
        "本体ストレージの空き容量が不足しています！",
        "容量低下",
        "モデル",
        "UDP 検出: 12814",
        "L2/R2 - タブ  |  L1/R1 - ページ  |  X - 操作  |  □ - カバー/更新  |  △ - 言語",
        "キュー",
        "USB PKG",
        "PC カタログ",
        "一時停止 / 再開",
        "停止",
        "削除",
        "完了を削除",
        "インストール",
        "APU 温度",
        "USB PKG が見つかりません",
        "PC で SENDER を接続してください",
        "一時停止",
        "停止",
        "X - インストール",
        "X - キュー追加",
        "USB 内",
        "PC 上",
        "PC カタログ読込中...",
        "読込中...",
        "USB スキャン中...",
        "FW",
        "KB",
        "MB",
        "GB",
        "エラー"
    }
};

static AppLanguage DetectOrbisSystemLanguage() {
    typedef int (*PfnSceSystemServiceParamGetInt)(int, int*);
    PfnSceSystemServiceParamGetInt pfn =
        (PfnSceSystemServiceParamGetInt)dlsym(RTLD_DEFAULT, "sceSystemServiceParamGetInt");
    if (!pfn) {
        pfn = (PfnSceSystemServiceParamGetInt)dlsym(RTLD_DEFAULT, "sceSystemServiceGetParamInt");
    }
    if (!pfn) {
        // Explicit fallback: load SystemService SPRX dynamically (fixes FW 9.00 / GoldHEN where RTLD_DEFAULT misses symbol)
        int mod = sceKernelLoadStartModule("/system/common/lib/libSceSystemService.sprx", 0, NULL, 0, NULL, NULL);
        if (mod >= 0) {
            void* sym = NULL;
            if (sceKernelDlsym(mod, "sceSystemServiceParamGetInt", &sym) == 0 && sym) {
                pfn = (PfnSceSystemServiceParamGetInt)sym;
            }
            Log("Localization: loaded libSceSystemService.sprx mod=%d sym=%p", mod, sym);
        }
    }

    int langCode = -1;
    if (pfn) {
        int res = pfn(1, &langCode); // 1 = ORBIS_SYSTEM_SERVICE_PARAM_ID_LANG
        Log("Localization: sceSystemServiceParamGetInt(1) ret=0x%08X langCode=%d", res, langCode);
        if (res != 0) langCode = -1;
    } else {
        Log("Localization: sceSystemServiceParamGetInt not available");
    }

    // Orbis OS language IDs:
    // 0: Japanese, 1: English (US), 2: French, 3: Spanish, 4: German, 5: Italian,
    // 6: Dutch, 7: Portuguese (PT), 8: Russian, 9: Korean, 10: Chinese (Trad),
    // 11: Chinese (Simp), 17: Portuguese (BR), 18: English (UK), 22: French (CA)
    switch (langCode) {
        case 8:
            return AppLanguage::Russian;
        case 0:
            return AppLanguage::Japanese;
        case 4:
            return AppLanguage::German;
        case 2:
        case 22:
            return AppLanguage::French;
        case 10:
        case 11:
            return AppLanguage::Chinese;
        case 1:
        case 18:
        default:
            return AppLanguage::English;
    }
}

void Localization_Init() {
    // 1. Check saved user override first
    int saved = -1;
    FILE* f = fopen("/data/sppi_lang.ini", "r");
    if (f) {
        if (fscanf(f, "%d", &saved) == 1 && saved >= 0 && saved < 6) {
            s_currentLanguage = (AppLanguage)saved;
            fclose(f);
            Log("Localization: Restored saved language: %d", saved);
            return;
        }
        fclose(f);
    }

    // 2. Auto-detect Orbis OS language (called AFTER ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE is loaded!)
    s_currentLanguage = DetectOrbisSystemLanguage();
    Log("Localization: Auto-detected system language: %d (%s)",
        (int)s_currentLanguage, Localization_GetLanguageCode());
}

AppLanguage Localization_GetLanguage() {
    return s_currentLanguage;
}

void Localization_SetLanguage(AppLanguage lang) {
    if ((int)lang >= 0 && (int)lang < 6) {
        s_currentLanguage = lang;
        FILE* f = fopen("/data/sppi_lang.ini", "w");
        if (f) {
            fprintf(f, "%d\n", (int)lang);
            fclose(f);
            Log("Localization: Saved language preference: %d", (int)lang);
        }
    }
}

AppLanguage Localization_CycleLanguage() {
    int next = ((int)s_currentLanguage + 1) % 6;
    Localization_SetLanguage((AppLanguage)next);
    return s_currentLanguage;
}

const char* Loc(StringId id) {
    int langIdx = (int)s_currentLanguage;
    if (langIdx < 0 || langIdx >= 6) langIdx = 1;
    if (id < 0 || id >= STR_COUNT) return "";
    return s_translations[langIdx][id];
}

const char* LocCategory(const char* rawCategory) {
    if (!rawCategory) return Loc(STR_CAT_GAME);
    if (strcasecmp(rawCategory, "gd") == 0) return Loc(STR_CAT_GAME);
    if (strcasecmp(rawCategory, "gp") == 0) return Loc(STR_CAT_UPDATE);
    if (strcasecmp(rawCategory, "ac") == 0) return Loc(STR_CAT_DLC);
    if (strcasecmp(rawCategory, "th") == 0 || strcasecmp(rawCategory, "theme") == 0) return Loc(STR_CAT_THEME);
    return rawCategory;
}

const char* Localization_GetLanguageCode() {
    switch (s_currentLanguage) {
        case AppLanguage::Russian:  return "RU";
        case AppLanguage::English:  return "EN";
        case AppLanguage::German:   return "DE";
        case AppLanguage::French:   return "FR";
        case AppLanguage::Chinese:  return "ZH";
        case AppLanguage::Japanese: return "JA";
        default:                    return "EN";
    }
}
