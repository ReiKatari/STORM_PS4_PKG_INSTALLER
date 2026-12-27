#include "../include/UiRenderer.h"
#include "../include/Localization.h"
#include "../include/WebServer.h"
#include "../include/Common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void SanitizeTitleCopy(const char* src, char* dst, size_t dstSize) {
    if (!dst || dstSize == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    for (; src[i] != '\0' && i + 1 < dstSize; i++) {
        unsigned char c = (unsigned char)src[i];
        dst[i] = (c < 32) ? ' ' : (char)c;
    }
    dst[i] = '\0';
}

UiTheme UiRenderer_GetDefaultTheme() {
    UiTheme t;
    // STORM HYPER VELVET 2.0.0 (MIDNIGHT canonical tokens)
    t.header = {20, 16, 38, 255};     // --bg-2 #141026
    t.accent = {139, 92, 246, 255};   // Violet #8B5CF6
    t.cyan = {34, 211, 238, 255};     // --ico-cyan #22D3EE
    t.text = {248, 250, 252, 255};    // --text #F8FAFC
    t.muted = {194, 184, 226, 255};   // WCAG AA TV-tuned muted
    t.success = {52, 211, 153, 255};  // --ico-emerald #34D399
    t.amber = {251, 191, 36, 255};    // --ico-amber #FBBF24
    t.error = {251, 113, 133, 255};   // --ico-rose #FB7185
    t.rowBg = {25, 19, 48, 230};      // --surface-solid #191330
    t.rowSel = {46, 38, 82, 248};     // --hover #2E2652
    t.track = {13, 11, 24, 255};      // --bg #0D0B18
    return t;
}

// STORM HYPER VELVET 2.0.0: Thin 1px directional faceted bevel (--f-top/--f-left/--f-bot/--f-right)
static void DrawFacetedBox(Scene2D* scene, int x, int y, int w, int h, Color fill, bool active, Color accent) {
    if (!scene || w <= 2 || h <= 2) return;
    scene->DrawRectangle(x, y, w, h, fill);
    Color fTop(218, 206, 255, active ? 130 : 77);
    Color fLeft(218, 206, 255, active ? 105 : 56);
    Color fBot(4, 2, 12, 214);
    Color fRight(4, 2, 12, 180);
    scene->DrawRectangle(x, y, w, 1, fTop);
    scene->DrawRectangle(x, y, 1, h, fLeft);
    scene->DrawRectangle(x, y + h - 1, w, 1, fBot);
    scene->DrawRectangle(x + w - 1, y, 1, h, fRight);
    if (active) {
        // Velvet Neumorph focus highlight rail
        scene->DrawRectangle(x, y, 4, h, accent);
        scene->DrawRectangle(x, y, w, 2, accent);
    }
}

// STORM HYPER VELVET 2.0.0: Harmonized jewel status/action pill strictly with #FFFFFF text (>=4.5:1)
static void DrawJewelPill(Scene2D* scene, Font* font, int x, int y, int w, int h, Color topFill, const char* label) {
    if (!scene || !font || !label || w <= 8 || h <= 8) return;
    Color botFill(
        (uint8_t)((topFill.r * 210u) >> 8),
        (uint8_t)((topFill.g * 210u) >> 8),
        (uint8_t)((topFill.b * 210u) >> 8),
        255);
    int half = h / 2;
    scene->DrawRectangle(x, y, w, half, topFill);
    scene->DrawRectangle(x, y + half, w, h - half, botFill);
    scene->DrawRectangle(x, y, w, 1, Color(255, 255, 255, 72));
    scene->DrawRectangle(x, y + h - 1, w, 1, Color(0, 0, 0, 145));
    font->DrawTextClipped(scene, x + 12, y + (h - font->pixelHeight) / 2 - 1, w - 24, label, Color(255, 255, 255, 255));
}

void UiRenderer_FormatSizeCompact(uint64_t bytes, char* out, size_t outSize) {
    if (bytes == 0) snprintf(out, outSize, "-");
    else if (bytes < 1024ULL * 1024) snprintf(out, outSize, "%.1f %s", (float)bytes / 1024.0f, Loc(STR_UNIT_KB));
    else if (bytes < 1024ULL * 1024 * 1024) snprintf(out, outSize, "%.1f %s", (float)bytes / (1024.0f * 1024.0f), Loc(STR_UNIT_MB));
    else snprintf(out, outSize, "%.2f %s", (float)bytes / (1024.0f * 1024.0f * 1024.0f), Loc(STR_UNIT_GB));
}

// Pre-bake 1920x1080 background ONCE so each frame is a ~1.5ms memcpy (60 FPS on Jaguar CPU!)
uint32_t* UiRenderer_BuildPrebakedBackground(PNG* bgPng) {
    const int total = FRAME_WIDTH * FRAME_HEIGHT;
    uint32_t* buf = (uint32_t*)malloc((size_t)total * sizeof(uint32_t));
    if (!buf) return NULL;

    if (bgPng && bgPng->data && bgPng->width > 0 && bgPng->height > 0) {
        for (int y = 0; y < FRAME_HEIGHT; y++) {
            int sy = (y * bgPng->height) / FRAME_HEIGHT;
            for (int x = 0; x < FRAME_WIDTH; x++) {
                int sx = (x * bgPng->width) / FRAME_WIDTH;
                uint32_t p = bgPng->data[sy * bgPng->width + sx];
                uint32_t r = p & 0xFFu;
                uint32_t g = (p >> 8) & 0xFFu;
                uint32_t b = (p >> 16) & 0xFFu;
                // Blend dark Midnight veil (opacity ~175/255) ONCE at startup
                r = (r * 80u + 13u * 175u) >> 8;
                g = (g * 80u + 11u * 175u) >> 8;
                b = (b * 80u + 24u * 175u) >> 8;
                buf[y * FRAME_WIDTH + x] = 0x80000000u | (r << 16) | (g << 8) | b;
            }
        }
    } else {
        for (int y = 0; y < FRAME_HEIGHT; y++) {
            uint32_t r = 13u + (uint32_t)((y * 12) / FRAME_HEIGHT);
            uint32_t g = 11u + (uint32_t)((y * 10) / FRAME_HEIGHT);
            uint32_t b = 24u + (uint32_t)((y * 28) / FRAME_HEIGHT);
            uint32_t col = 0x80000000u | (r << 16) | (g << 8) | b;
            uint32_t* row = buf + y * FRAME_WIDTH;
            for (int x = 0; x < FRAME_WIDTH; x++) row[x] = col;
        }
    }
    return buf;
}

struct TableLayout {
    int tableX;
    int tableY;
    int tableW;
    int rowH;
    int rowGap;
    int xID;
    int xCAT;
    int xICON;
    int xTITLE;
    int xTITLEID;
    int xSIZE;
    int xSTATUS;
    int xPROG;
};

static TableLayout MakeTableLayout() {
    TableLayout l;
    l.tableX = 48;
    l.tableY = 224;
    l.tableW = 1824;
    l.rowH = 88;
    l.rowGap = 8;
    l.xID = l.tableX + 16;
    l.xCAT = l.tableX + 120;
    l.xICON = l.tableX + 218;
    l.xTITLE = l.tableX + 328;
    l.xTITLEID = l.tableX + 1110;
    l.xSIZE = l.tableX + 1310;
    l.xSTATUS = l.tableX + 1480;
    l.xPROG = l.tableX + 1690;
    return l;
}

static void DrawHeader(Scene2D* scene, const UiFonts* fonts, const UiTheme* th, const UiRenderState* st) {
    // Header bar (116px) with subtle HYPER VELVET 1px bottom bevel
    scene->DrawRectangle(0, 0, FRAME_WIDTH, 116, th->header);
    scene->DrawRectangle(0, 114, FRAME_WIDTH, 1, Color(218, 206, 255, 77));
    scene->DrawRectangle(0, 115, FRAME_WIDTH, 1, th->cyan);

    fonts->header->DrawTextClipped(scene, 48, 22, 590, Loc(STR_APP_TITLE), th->text);

    // Live localized APU / SoC Temperature Readout
    char cpuBuf[16], socBuf[16], tempLine[96];
    if (st->cpuTempC >= 0) snprintf(cpuBuf, sizeof(cpuBuf), "%dC", st->cpuTempC);
    else strcpy(cpuBuf, "-");
    if (st->socTempC >= 0) snprintf(socBuf, sizeof(socBuf), "%dC", st->socTempC);
    else strcpy(socBuf, "-");
    snprintf(tempLine, sizeof(tempLine), "%s: %s / SoC: %s", Loc(STR_APU_TEMP), cpuBuf, socBuf);
    int maxTemp = (st->cpuTempC > st->socTempC) ? st->cpuTempC : st->socTempC;
    Color tempCol = (maxTemp < 0) ? th->muted : ((maxTemp < 75) ? th->success : ((maxTemp <= 80) ? th->amber : th->error));
    fonts->bold->DrawTextClipped(scene, 650, 30, 430, tempLine, tempCol);

    const SystemModelInfo* sysInfo = SystemInfo_Get();
    char sysLine[192];
    snprintf(sysLine, sizeof(sysLine), "%s  |  %s %s  |  %s %s  |  %s",
             sysInfo->modelName, Loc(STR_FW_SHORT), sysInfo->firmwareStr,
             sysInfo->henName, sysInfo->henVersion, Loc(STR_DISCOVERY));
    fonts->small->DrawTextClipped(scene, 48, 76, 590, sysLine, th->muted);

    char langHint[80];
    snprintf(langHint, sizeof(langHint), "\xE2\x96\xB3 [%s] %s", Localization_GetLanguageCode(), Loc(STR_LANG_NAME));
    fonts->small->DrawTextClipped(scene, 650, 76, 430, langHint, th->cyan);

    char statusLine[192];
    snprintf(statusLine, sizeof(statusLine), "%s : %d / %d / %d  |  %s",
             st->ipAddr ? st->ipAddr : "0.0.0.0", st->primaryPort, WebServer_GetRpiPort(), WebServer_GetPkgFlowPort(),
             st->serverRunning ? Loc(STR_ONLINE) : Loc(STR_OFFLINE));
    fonts->bold->DrawTextClipped(scene, 1100, 30, 772, statusLine, st->serverRunning ? th->success : th->error);

    // Multi-volume storage badge (INT + EXT0 + USB0)
    char volBadge[160] = {0};
    int vbPos = 0;
    for (int v = 0; v < st->volumeCount && vbPos + 40 < (int)sizeof(volBadge); v++) {
        const char* label = "VOL";
        if (strcmp(st->volumes[v].id, "user") == 0) label = "INT";
        else if (strcmp(st->volumes[v].id, "ext0") == 0) label = "EXT0";
        else if (strcmp(st->volumes[v].id, "usb0") == 0) label = "USB0";
        else if (strcmp(st->volumes[v].id, "usb1") == 0) label = "USB1";
        else continue;
        vbPos += snprintf(volBadge + vbPos, sizeof(volBadge) - (size_t)vbPos,
                          "%s%s %.0fG", vbPos > 0 ? "  |  " : "", label, st->volumes[v].freeGB);
    }
    if (volBadge[0] == '\0') snprintf(volBadge, sizeof(volBadge), "%s: -", Loc(STR_STORAGE));
    fonts->small->DrawTextClipped(scene, 1100, 76, 495, volBadge, (st->userStorage && st->userStorage->isLowSpace) ? th->error : th->text);

    // Faceted gauge bar for internal /user free ratio
    int barX = 1610, barY = 78, barW = 200, barH = 14;
    DrawFacetedBox(scene, barX, barY, barW, barH, th->track, false, th->accent);
    bool userAvail = (st->userStorage && st->userStorage->available);
    int fillW = userAvail ? ((barW - 2) * (100 - st->userStorage->percentUsed)) / 100 : 0;
    if (fillW < 0) fillW = 0;
    if (fillW > barW - 2) fillW = barW - 2;
    if (fillW > 0) {
        scene->DrawRectangle(barX + 1, barY + 1, fillW, barH - 2,
                             (st->userStorage && st->userStorage->isLowSpace) ? th->error : th->success);
    }

    char pctStr[16];
    snprintf(pctStr, sizeof(pctStr), "%d%%", userAvail ? (100 - st->userStorage->percentUsed) : 0);
    fonts->bold->DrawText(scene, barX + barW + 10, 72, pctStr, th->muted);
}

static void DrawTabBar(Scene2D* scene, const UiFonts* fonts, const UiTheme* th, const UiRenderState* st) {
    int tabY = 128, tabH = 44, tabW = 280, tabGap = 16;
    const char* tabLabels[3] = { Loc(STR_TAB_QUEUE), Loc(STR_TAB_USB), Loc(STR_TAB_CATALOG) };
    int tabCounts[3] = { st->taskCount, st->usbCount, st->catalogCount };
    for (int t = 0; t < 3; t++) {
        int tx = 48 + t * (tabW + tabGap);
        bool active = (t == st->activeTab);
        DrawFacetedBox(scene, tx, tabY, tabW, tabH, active ? th->rowSel : th->rowBg, active, th->cyan);
        char tl[96];
        snprintf(tl, sizeof(tl), "%s (%d)", tabLabels[t], tabCounts[t]);
        fonts->bold->DrawTextClipped(scene, tx + 20, tabY + 10, tabW - 32, tl, active ? th->text : th->muted);
    }
    fonts->small->DrawText(scene, 48 + 3 * (tabW + tabGap) + 12, tabY + 13, "L2 / R2", th->muted);
}

static void DrawQueueTab(
    Scene2D* scene,
    const UiFonts* fonts,
    const UiTheme* th,
    const UiRenderState* st,
    const TableLayout& l,
    std::map<int, PNG*>& iconCache)
{
    uint64_t totalDoneBytes = 0, totalQueueBytes = 0;
    int doneCount = 0, queueCount = 0;
    for (int i = 0; i < st->taskCount; i++) {
        if (strstr(st->tasks[i].status, "Completed") || strstr(st->tasks[i].status, "Installed")) {
            doneCount++;
            totalDoneBytes += st->tasks[i].totalSize;
        } else {
            queueCount++;
            totalQueueBytes += st->tasks[i].totalSize;
        }
    }
    char qLine[96];
    snprintf(qLine, sizeof(qLine), "%s: %d  |  %.2f %s",
             Loc(STR_PENDING), queueCount,
             (float)totalQueueBytes / (1024.0f * 1024.0f * 1024.0f), Loc(STR_UNIT_GB));
    fonts->bold->DrawText(scene, l.xID, l.tableY - 36, qLine, th->cyan);

    char dLine[96];
    snprintf(dLine, sizeof(dLine), "%s: %d  |  %.2f %s",
             Loc(STR_COMPLETED), doneCount,
             (float)totalDoneBytes / (1024.0f * 1024.0f * 1024.0f), Loc(STR_UNIT_GB));
    fonts->bold->DrawText(scene, l.xSIZE, l.tableY - 36, dLine, th->success);

    fonts->bold->DrawText(scene, l.xID, l.tableY, Loc(STR_COL_ID), th->muted);
    fonts->bold->DrawText(scene, l.xCAT, l.tableY, Loc(STR_COL_CAT), th->muted);
    fonts->bold->DrawText(scene, l.xICON, l.tableY, Loc(STR_COL_ICON), th->muted);
    fonts->bold->DrawText(scene, l.xTITLE, l.tableY, Loc(STR_COL_TITLE), th->muted);
    fonts->bold->DrawText(scene, l.xTITLEID, l.tableY, Loc(STR_COL_TITLE_ID), th->muted);
    fonts->bold->DrawText(scene, l.xSIZE, l.tableY, Loc(STR_COL_SIZE), th->muted);
    fonts->bold->DrawText(scene, l.xSTATUS, l.tableY, Loc(STR_COL_STATUS), th->muted);
    fonts->bold->DrawText(scene, l.xPROG, l.tableY, Loc(STR_COL_PROGRESS), th->muted);

    if (st->taskCount == 0) {
        DrawFacetedBox(scene, l.tableX, l.tableY + 42, l.tableW, 120, th->rowBg, false, th->accent);
        fonts->bold->DrawText(scene, l.tableX + 60, l.tableY + 88, Loc(STR_WAITING_PACKAGES), th->muted);
    }

    for (int i = st->scrollOffsets[0]; i < st->taskCount && i < st->scrollOffsets[0] + st->rowsPerPage; i++) {
        int vis = i - st->scrollOffsets[0];
        int rowY = l.tableY + 38 + vis * (l.rowH + l.rowGap);
        bool sel = (i == st->selectedRows[0]);
        DrawFacetedBox(scene, l.tableX, rowY, l.tableW, l.rowH, sel ? th->rowSel : th->rowBg, sel, th->accent);

        int tid = st->tasks[i].taskId;
        auto icIt = iconCache.find(tid);
        if (icIt == iconCache.end() && strlen(st->tasks[i].iconPath) > 0) {
            PNG* loaded = new PNG(st->tasks[i].iconPath);
            if (loaded && loaded->data) {
                iconCache[tid] = loaded;
                icIt = iconCache.find(tid);
            } else {
                if (loaded) delete loaded;
                iconCache[tid] = NULL;
                icIt = iconCache.find(tid);
            }
        }
        PNG* ic = (icIt != iconCache.end()) ? icIt->second : NULL;
        if (ic) ic->Draw(scene, l.xICON, rowY + 6, 76, 76);
        else DrawFacetedBox(scene, l.xICON, rowY + 6, 76, 76, th->track, false, th->accent);

        char idStr[16];
        snprintf(idStr, sizeof(idStr), "#%d", tid);
        char szStr[32];
        UiRenderer_FormatSizeCompact(st->tasks[i].totalSize, szStr, sizeof(szStr));
        char progStr[16];
        snprintf(progStr, sizeof(progStr), "%d%%", (int)(st->tasks[i].progress * 100.0f));

        const char* stTxt = st->tasks[i].status;
        Color stCol = th->text;
        Color pillCol(71, 85, 105, 255); // Platinum neutral jewel
        if (strstr(st->tasks[i].status, "Downloading")) { stTxt = Loc(STR_DOWNLOADING); stCol = th->cyan; pillCol = Color(14, 116, 144, 255); }
        else if (strstr(st->tasks[i].status, "Installing")) { stTxt = Loc(STR_INSTALLING); stCol = th->accent; pillCol = Color(124, 58, 237, 255); }
        else if (strstr(st->tasks[i].status, "Paused")) { stTxt = Loc(STR_PAUSED); stCol = th->amber; pillCol = Color(180, 83, 9, 255); }
        else if (strstr(st->tasks[i].status, "Stopped")) { stTxt = Loc(STR_STOPPED); stCol = th->error; pillCol = Color(220, 38, 38, 255); }
        else if (strstr(st->tasks[i].status, "Completed") || strstr(st->tasks[i].status, "Installed")) { stTxt = Loc(STR_COMPLETED); stCol = th->success; pillCol = Color(4, 120, 87, 255); }
        else if (strstr(st->tasks[i].status, "Err") || strstr(st->tasks[i].status, "Error")) { stTxt = Loc(STR_ERROR); stCol = th->error; pillCol = Color(220, 38, 38, 255); }
        else if (strstr(st->tasks[i].status, "Preparing")) { stTxt = Loc(STR_PREPARING); stCol = th->muted; pillCol = Color(79, 70, 229, 255); }
        else if (strstr(st->tasks[i].status, "Pending")) { stTxt = Loc(STR_PENDING); stCol = th->muted; pillCol = Color(71, 85, 105, 255); }

        char cleanTitle[128];
        SanitizeTitleCopy(st->tasks[i].title, cleanTitle, sizeof(cleanTitle));
        fonts->regular->DrawText(scene, l.xID, rowY + 32, idStr, th->text);
        fonts->regular->DrawTextClipped(scene, l.xCAT, rowY + 32, l.xICON - l.xCAT - 10, LocCategory(st->tasks[i].category), th->cyan);
        fonts->regular->DrawTextClipped(scene, l.xTITLE, rowY + 32, l.xTITLEID - l.xTITLE - 20, cleanTitle, th->text);
        fonts->regular->DrawText(scene, l.xTITLEID, rowY + 32, st->tasks[i].titleId, th->muted);
        fonts->regular->DrawText(scene, l.xSIZE, rowY + 32, szStr, th->text);
        DrawJewelPill(scene, fonts->small, l.xSTATUS, rowY + 24, l.xPROG - l.xSTATUS - 16, 36, pillCol, stTxt);
        fonts->bold->DrawText(scene, l.xPROG, rowY + 32, progStr, stCol);

        int pBarW = l.tableW - 24;
        int pFill = (int)(pBarW * st->tasks[i].progress);
        scene->DrawRectangle(l.tableX + 12, rowY + l.rowH - 8, pBarW, 4, th->track);
        if (pFill > 0) scene->DrawRectangle(l.tableX + 12, rowY + l.rowH - 8, pFill, 4, stCol);
    }
}

static void DrawUsbTab(Scene2D* scene, const UiFonts* fonts, const UiTheme* th, const UiRenderState* st, const TableLayout& l) {
    fonts->bold->DrawText(scene, l.xID, l.tableY - 36, st->usbScanning ? Loc(STR_SCANNING_USB) : "/mnt/usb0  |  /mnt/usb1", th->cyan);
    fonts->bold->DrawText(scene, l.xID, l.tableY, Loc(STR_COL_ID), th->muted);
    fonts->bold->DrawText(scene, l.xCAT, l.tableY, Loc(STR_COL_CAT), th->muted);
    fonts->bold->DrawText(scene, l.xTITLE, l.tableY, Loc(STR_COL_TITLE), th->muted);
    fonts->bold->DrawText(scene, l.xSIZE, l.tableY, Loc(STR_COL_SIZE), th->muted);
    fonts->bold->DrawText(scene, l.xSTATUS, l.tableY, Loc(STR_COL_STATUS), th->muted);

    if (st->usbCount == 0) {
        DrawFacetedBox(scene, l.tableX, l.tableY + 42, l.tableW, 120, th->rowBg, false, th->accent);
        fonts->bold->DrawText(scene, l.tableX + 60, l.tableY + 88, st->usbScanning ? Loc(STR_SCANNING_USB) : Loc(STR_NO_USB_PKGS), th->muted);
    }

    for (int i = st->scrollOffsets[1]; i < st->usbCount && i < st->scrollOffsets[1] + st->rowsPerPage; i++) {
        int vis = i - st->scrollOffsets[1];
        int rowY = l.tableY + 38 + vis * (l.rowH + l.rowGap);
        bool sel = (i == st->selectedRows[1]);
        DrawFacetedBox(scene, l.tableX, rowY, l.tableW, l.rowH, sel ? th->rowSel : th->rowBg, sel, th->accent);

        char idStr[16];
        snprintf(idStr, sizeof(idStr), "#%d", i + 1);
        char szStr[32];
        UiRenderer_FormatSizeCompact(st->usbPkgs[i].size, szStr, sizeof(szStr));
        const char* drive = strstr(st->usbPkgs[i].path, "usb1") ? "USB1" : "USB0";

        fonts->regular->DrawText(scene, l.xID, rowY + 32, idStr, th->text);
        fonts->regular->DrawText(scene, l.xCAT, rowY + 32, drive, th->cyan);
        fonts->regular->DrawTextClipped(scene, l.xTITLE, rowY + 32, l.xSIZE - l.xTITLE - 20, st->usbPkgs[i].name, th->text);
        fonts->regular->DrawText(scene, l.xSIZE, rowY + 32, szStr, th->text);
        int pillW = (l.tableX + l.tableW - 20) - l.xSTATUS;
        if (sel) {
            DrawJewelPill(scene, fonts->small, l.xSTATUS, rowY + 24, pillW, 38, Color(4, 120, 87, 255), Loc(STR_ACTION_INSTALL));
        } else {
            fonts->bold->DrawTextClipped(scene, l.xSTATUS, rowY + 32, pillW, Loc(STR_STATUS_LOCAL_PKG), th->muted);
        }
    }
}

static void DrawCatalogTab(Scene2D* scene, const UiFonts* fonts, const UiTheme* th, const UiRenderState* st, const TableLayout& l) {
    char headInfo[192];
    if (st->catFetching) snprintf(headInfo, sizeof(headInfo), "%s", Loc(STR_LOADING_CATALOG));
    else if (st->catStatus && st->catStatus[0]) snprintf(headInfo, sizeof(headInfo), "SENDER: %s", st->catStatus);
    else snprintf(headInfo, sizeof(headInfo), "%s", Loc(STR_CONNECT_SENDER));
    fonts->bold->DrawTextClipped(scene, l.xID, l.tableY - 36, l.tableW - 32, headInfo, st->catConnected ? th->cyan : th->amber);

    fonts->bold->DrawText(scene, l.xID, l.tableY, Loc(STR_COL_ID), th->muted);
    fonts->bold->DrawText(scene, l.xCAT, l.tableY, Loc(STR_COL_CAT), th->muted);
    fonts->bold->DrawText(scene, l.xTITLE, l.tableY, Loc(STR_COL_TITLE), th->muted);
    fonts->bold->DrawText(scene, l.xTITLEID, l.tableY, Loc(STR_COL_TITLE_ID), th->muted);
    fonts->bold->DrawText(scene, l.xSIZE, l.tableY, Loc(STR_COL_SIZE), th->muted);
    fonts->bold->DrawText(scene, l.xSTATUS, l.tableY, Loc(STR_COL_STATUS), th->muted);

    if (st->catalogCount == 0) {
        DrawFacetedBox(scene, l.tableX, l.tableY + 42, l.tableW, 120, th->rowBg, false, th->accent);
        fonts->bold->DrawText(scene, l.tableX + 60, l.tableY + 88,
                              st->catConnected ? (st->catFetching ? Loc(STR_LOADING) : Loc(STR_WAITING_PACKAGES)) : Loc(STR_CONNECT_SENDER),
                              th->muted);
    }

    for (int i = st->scrollOffsets[2]; i < st->catalogCount && i < st->scrollOffsets[2] + st->rowsPerPage; i++) {
        int vis = i - st->scrollOffsets[2];
        int rowY = l.tableY + 38 + vis * (l.rowH + l.rowGap);
        bool sel = (i == st->selectedRows[2]);
        DrawFacetedBox(scene, l.tableX, rowY, l.tableW, l.rowH, sel ? th->rowSel : th->rowBg, sel, th->accent);

        char idStr[16];
        snprintf(idStr, sizeof(idStr), "#%d", i + 1);
        char szStr[32];
        UiRenderer_FormatSizeCompact(st->catalogItems[i].size, szStr, sizeof(szStr));

        fonts->regular->DrawText(scene, l.xID, rowY + 32, idStr, th->text);
        fonts->regular->DrawTextClipped(scene, l.xCAT, rowY + 32, l.xTITLE - l.xCAT - 12, LocCategory(st->catalogItems[i].category), th->cyan);
        fonts->regular->DrawTextClipped(scene, l.xTITLE, rowY + 32, l.xTITLEID - l.xTITLE - 20, st->catalogItems[i].title, th->text);
        fonts->regular->DrawText(scene, l.xTITLEID, rowY + 32, st->catalogItems[i].titleId, th->muted);
        fonts->regular->DrawText(scene, l.xSIZE, rowY + 32, szStr, th->text);
        int pillW = (l.tableX + l.tableW - 20) - l.xSTATUS;
        if (sel) {
            DrawJewelPill(scene, fonts->small, l.xSTATUS, rowY + 24, pillW, 38, Color(124, 58, 237, 255), Loc(STR_ACTION_QUEUE));
        } else {
            fonts->bold->DrawTextClipped(scene, l.xSTATUS, rowY + 32, pillW, Loc(STR_STATUS_REMOTE), th->muted);
        }
    }
}

static void DrawOverlaysAndFooter(
    Scene2D* scene,
    const UiFonts* fonts,
    const UiTheme* th,
    const UiRenderState* st,
    std::map<int, PNG*>& iconCache)
{
    // Bottom control hint bar with subtle top bevel
    scene->DrawRectangle(0, FRAME_HEIGHT - 56, FRAME_WIDTH, 56, th->header);
    scene->DrawRectangle(0, FRAME_HEIGHT - 56, FRAME_WIDTH, 1, Color(218, 206, 255, 77));
    fonts->small->DrawTextClipped(scene, 48, FRAME_HEIGHT - 38, FRAME_WIDTH - 96, Loc(STR_CONTROLS_HINT), th->muted);

    if (st->showMenu) {
        scene->DrawRectangle(0, 0, FRAME_WIDTH, FRAME_HEIGHT, Color(0, 0, 0, 175));
        int mx = 640, my = 290, mw = 640, mh = 448;
        DrawFacetedBox(scene, mx, my, mw, mh, th->header, true, th->accent);
        fonts->bold->DrawTextClipped(scene, mx + 36, my + 24, mw - 72, Loc(STR_MENU_MANAGE), th->cyan);

        const char* opts[5] = {
            Loc(STR_MENU_PAUSE_RESUME),
            Loc(STR_MENU_STOP),
            Loc(STR_MENU_REMOVE),
            Loc(STR_MENU_CLEAR_FINISHED),
            Loc(STR_MENU_BACK)
        };
        for (int m = 0; m < st->menuCount && m < 5; m++) {
            int oy = my + 78 + m * 68;
            bool isSel = (st->menuOption == m);
            if (isSel) {
                DrawJewelPill(scene, fonts->bold, mx + 32, oy, mw - 64, 56, Color(124, 58, 237, 255), opts[m]);
            } else {
                DrawFacetedBox(scene, mx + 32, oy, mw - 64, 56, th->rowBg, false, th->accent);
                fonts->regular->DrawTextClipped(scene, mx + 52, oy + 16, mw - 104, opts[m], th->text);
            }
        }
    }

    if (st->showFullscreenIcon && st->activeTab == 0 && st->selectedRows[0] >= 0 && st->selectedRows[0] < st->taskCount) {
        scene->DrawRectangle(0, 0, FRAME_WIDTH, FRAME_HEIGHT, Color(0, 0, 0, 215));
        int selTid = st->tasks[st->selectedRows[0]].taskId;
        auto icIt = iconCache.find(selTid);
        PNG* ic = (icIt != iconCache.end()) ? icIt->second : NULL;
        if (ic) ic->Draw(scene, (FRAME_WIDTH - 512) / 2, (FRAME_HEIGHT - 512) / 2 - 20, 512, 512);
        else fonts->bold->DrawText(scene, 820, 520, Loc(STR_NO_ICON), th->muted);
        fonts->small->DrawText(scene, 740, 820, Loc(STR_HELP_CLOSE), th->muted);
    }
}

void UiRenderer_RenderFrame(
    Scene2D* scene,
    const UiFonts* fonts,
    const UiTheme* theme,
    const UiRenderState* st,
    std::map<int, PNG*>& iconCache)
{
    if (!scene || !fonts || !theme || !st) return;

    if (st->bgCache) scene->BlitBuffer((uint32_t*)st->bgCache, FRAME_WIDTH, FRAME_HEIGHT);
    else scene->FrameBufferFill(Color(13, 11, 24, 255));

    DrawHeader(scene, fonts, theme, st);
    DrawTabBar(scene, fonts, theme, st);

    TableLayout layout = MakeTableLayout();
    if (st->activeTab == 0) {
        DrawQueueTab(scene, fonts, theme, st, layout, iconCache);
    } else if (st->activeTab == 1) {
        DrawUsbTab(scene, fonts, theme, st, layout);
    } else {
        DrawCatalogTab(scene, fonts, theme, st, layout);
    }

    DrawOverlaysAndFooter(scene, fonts, theme, st, iconCache);
}
