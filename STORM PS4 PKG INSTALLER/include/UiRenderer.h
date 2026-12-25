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
    char url[512];
};

struct UiFonts {
    Font* header;
    Font* bold;
    Font* regular;
    Font* small;
};

struct UiTheme {
    Color header;
    Color accent;
    Color cyan;
    Color text;
    Color muted;
    Color success;
    Color amber;
    Color error;
    Color rowBg;
    Color rowSel;
    Color track;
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
    int activeTab;
    const int* selectedRows;
    const int* scrollOffsets;
    int rowsPerPage;
    bool showMenu;
    int menuOption;
    int menuCount;
    bool showFullscreenIcon;
};

UiTheme UiRenderer_GetDefaultTheme();
uint32_t* UiRenderer_BuildPrebakedBackground(PNG* bgPng);
void UiRenderer_FormatSizeCompact(uint64_t bytes, char* out, size_t outSize);
void UiRenderer_RenderFrame(
    Scene2D* scene,
    const UiFonts* fonts,
    const UiTheme* theme,
    const UiRenderState* st,
    std::map<int, PNG*>& iconCache);
