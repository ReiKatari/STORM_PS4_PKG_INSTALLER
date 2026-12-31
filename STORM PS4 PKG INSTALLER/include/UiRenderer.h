#pragma once

#include "Graphics.h"
#include "Installer.h"
#include "SystemInfo.h"
#include <stdint.h>
#include <stddef.h>
#include <map>

struct UsbPkgEntry {
    char path[512];
    char name[128];
    uint64_t size;
};

struct CatalogEntry {
    char id[64];
    char title[128];
    char titleId[24];
    char category[16];
    uint64_t size;
    char url[2048];
};

struct UiFonts {
    Font* header;
    Font* bold;
    Font* regular;
    Font* small;
};

#define STORM_THEME_COUNT 13
#define STORM_ACCENT_COUNT 13

struct UiTheme {
    int themeIndex;
    int accentIndex;
    bool isLight;
    const char* name;
    const char* accentName;
    Color bg;
    Color header;
    Color accent;
    Color accentBtnTop;
    Color accentBtnBot;
    Color cyan;
    Color text;
    Color muted;
    Color success;
    Color amber;
    Color error;
    Color rowBg;
    Color rowSel;
    Color track;
    Color border;
    Color gridV;
    Color gridH;
    // 11 Law-61 semantic icon colors
    Color icoViolet;
    Color icoIndigo;
    Color icoSky;
    Color icoCyan;
    Color icoTeal;
    Color icoEmerald;
    Color icoLime;
    Color icoAmber;
    Color icoOrange;
    Color icoRose;
    Color icoPink;
};

struct UiRenderState {
    const uint32_t* bgCache;
    const InstallTask* tasks;
    int taskCount;
    const UsbPkgEntry* usbPkgs;
    int usbCount;
    bool usbScanning;
    const CatalogEntry* catalogItems;
    int catalogCount;
    bool catFetching;
    bool catConnected;
    const char* catStatus;
    const StorageInfo* userStorage;
    const StorageInfo* volumes;
    int volumeCount;
    int cpuTempC;
    int socTempC;
    const char* ipAddr;
    int primaryPort;
    bool serverRunning;
    bool daemonAttached;
    int activeBgftCount;
    const char* lastSenderIp;
    int activeTab;
    const int* selectedRows;
    const int* scrollOffsets;
    int rowsPerPage;
    bool showMenu;
    int menuOption;
    int menuCount;
    bool showFullscreenIcon;
};

UiTheme UiRenderer_GetTheme(int themeIndex, int accentIndex);
UiTheme UiRenderer_GetDefaultTheme();
const char* UiRenderer_GetThemeId(int themeIndex);
int UiRenderer_FindThemeIndex(const char* idOrName);
uint32_t* UiRenderer_BuildPrebakedBackground(PNG* bgPng, const UiTheme* theme);
void UiRenderer_FormatSizeCompact(uint64_t bytes, char* out, size_t outSize);
void UiRenderer_PruneIconFailCache(const InstallTask* tasks, int taskCount);
void UiRenderer_RenderFrame(
    Scene2D* scene,
    const UiFonts* fonts,
    const UiTheme* theme,
    const UiRenderState* st,
    std::map<int, PNG*>& iconCache);
