#pragma once

#include <stdint.h>
#include <stddef.h>

// Canonical 16 STORM SOFT languages in strict alphabetical endonym order
enum class AppLanguage {
    German = 0,
    English = 1,
    Spanish = 2,
    French = 3,
    Italian = 4,
    PortugueseBR = 5,
    Vietnamese = 6,
    Belarusian = 7,
    Russian = 8,
    Ukrainian = 9,
    Urdu = 10,
    Arabic = 11,
    Hindi = 12,
    Bengali = 13,
    Japanese = 14,
    Chinese = 15,
    COUNT = 16
};

enum StringId {
    STR_APP_TITLE = 0,
    STR_ONLINE,
    STR_OFFLINE,
    STR_COMPLETED,
    STR_DOWNLOADING,
    STR_INSTALLING,
    STR_PENDING,
    STR_PREPARING,
    STR_ERROR,
    STR_COL_ID,
    STR_COL_CAT,
    STR_COL_ICON,
    STR_COL_TITLE,
    STR_COL_TITLE_ID,
    STR_COL_SIZE,
    STR_COL_STATUS,
    STR_COL_PROGRESS,
    STR_CAT_GAME,
    STR_CAT_UPDATE,
    STR_CAT_DLC,
    STR_CAT_THEME,
    STR_MENU_MANAGE,
    STR_MENU_DELETE,
    STR_MENU_BACK,
    STR_HELP_SELECT,
    STR_HELP_CLOSE,
    STR_HELP_LANG,
    STR_NO_ICON,
    STR_TASK_STOPPED,
    STR_TASK_REMOVED,
    STR_NO_BG,
    STR_APP_READY,
    STR_WAITING_PACKAGES,
    STR_LANG_NAME,
    STR_STORAGE,
    STR_FREE_OF,
    STR_ERR_NO_SPACE,
    STR_STORAGE_LOW,
    STR_CONSOLE_MODEL,
    STR_DISCOVERY,
    STR_CONTROLS_HINT,
    STR_TAB_QUEUE,
    STR_TAB_USB,
    STR_TAB_CATALOG,
    STR_MENU_PAUSE_RESUME,
    STR_MENU_STOP,
    STR_MENU_REMOVE,
    STR_MENU_CLEAR_FINISHED,
    STR_MENU_INSTALL,
    STR_APU_TEMP,
    STR_NO_USB_PKGS,
    STR_CONNECT_SENDER,
    STR_PAUSED,
    STR_STOPPED,
    STR_ACTION_INSTALL,
    STR_ACTION_QUEUE,
    STR_STATUS_LOCAL_PKG,
    STR_STATUS_REMOTE,
    STR_LOADING_CATALOG,
    STR_LOADING,
    STR_SCANNING_USB,
    STR_FW_SHORT,
    STR_UNIT_KB,
    STR_UNIT_MB,
    STR_UNIT_GB,
    STR_CATALOG_ERR,
    STR_VOL_INT,
    STR_VOL_EXT,
    STR_THEME,
    STR_ACCENT,
    STR_COUNT
};

// Initialize localization and persisted STORM MONOLITH appearance settings (call AFTER SystemService is loaded)
void Localization_Init();

AppLanguage Localization_GetLanguage();
void Localization_SetLanguage(AppLanguage lang);
AppLanguage Localization_CycleLanguage();

void Localization_GetSavedAppearance(int* outThemeIdx, int* outAccentIdx);
void Localization_SaveAppearance(int themeIdx, int accentIdx);

const char* Loc(StringId id);
const char* LocCategory(const char* rawCategory);
const char* Localization_GetLanguageCode();
