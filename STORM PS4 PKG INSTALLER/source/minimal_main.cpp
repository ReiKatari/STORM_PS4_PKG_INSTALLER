// STORM PS4 PKG INSTALLER 2.0.0 - 60 FPS UI, Exact FW 3.55-14.05, UDP Beacon, Async Install Worker
#include "../include/Graphics.h"
#include "../include/Installer.h"
#include "../include/WebServer.h"
#include "../include/ThreadHelper.h"
#include "../include/HttpHelper.h"
#include "../include/Localization.h"
#include "../include/SystemInfo.h"
#include "../include/font_data.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdarg.h>
#include <orbis/libkernel.h>
#include <orbis/Sysmodule.h>
#include <orbis/Net.h>
#include <orbis/NetCtl.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/_types/sysmodule.h>
#include <unistd.h>
#include <fcntl.h>
#include <map>

#define PORT 12813
#define APP_VER "2.0.0"

static int logFd = -1;

void LogInit() {
    if (logFd < 0) {
        logFd = open("/data/sppi_main.log", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    }
}

extern "C" void Log(const char* fmt, ...) {
    if (logFd < 0) return;
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    write(logFd, buf, strlen(buf));
    write(logFd, "\n", 1);
}

struct SppiNotifyReq {
    int type;
    int unk0;
    int targetId;
    char message[1024];
    char uri[1024];
    char unk1[1024];
};

static void ShowNotification(const char* text) {
    SppiNotifyReq req;
    memset(&req, 0, sizeof(req));
    req.type = 0;
    req.targetId = -1;
    strncpy(req.message, text, sizeof(req.message) - 1);
    sceKernelSendNotificationRequest(0, (OrbisNotificationRequest*)&req, sizeof(req), 0);
    Log("NOTIFY: %s", text);
}

static void SanitizeString(char* str) {
    if (!str) return;
    for (int i = 0; str[i]; i++) {
        if ((unsigned char)str[i] < 32) str[i] = ' ';
    }
}

static volatile bool s_serverRunning = false;

static void* WebServerThread(void* arg) {
    (void)arg;
    Log("WebServer thread started");
    while (s_serverRunning) {
        WebServer_Process();
        Thread_Sleep(5); // Ultra-responsive 5ms poll
    }
    return NULL;
}

static void* InstallWorkerThread(void* arg) {
    (void)arg;
    Log("InstallWorker thread started");
    while (s_serverRunning) {
        WebServer_ProcessInstallQueue();
        Thread_Sleep(50);
    }
    return NULL;
}

// Pre-bake 1920x1080 background ONCE so each frame is a ~1.5ms memcpy (60 FPS on Jaguar CPU!)
static uint32_t* BuildPrebakedBackground(PNG* bgPng) {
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

int main() {
    LogInit();
    Log("=== STORM PS4 PKG INSTALLER " APP_VER " ===");

    // 1. Load ALL required system modules FIRST (fixes Issue #1: RU auto-detection on FW 9.00!)
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_VIDEO_OUT);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_BGFT);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);

    sceKernelLoadStartModule("/app0/sce_module/libc.prx", 0, NULL, 0, NULL, NULL);
    sceKernelLoadStartModule("/app0/sce_module/libjbc.prx", 0, NULL, 0, NULL, NULL);

    // 2. NOW auto-detect Orbis OS language AFTER SystemService module is loaded!
    Localization_Init();

    HttpHelper_Init();
    sceNetInit();
    sceNetPoolCreate("pool", 4 * 1024 * 1024, 0);
    sceNetCtlInit();

    char ipAddr[32] = "0.0.0.0";
    OrbisNetCtlInfo info;
    if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &info) >= 0) {
        strncpy(ipAddr, info.ip_address, sizeof(ipAddr) - 1);
    }
    WebServer_SetLocalIp(ipAddr);

    // 3. Init Installer BEFORE Graphics
    Installer* installer = new Installer();
    bool hasInstaller = installer && installer->Init();
    Log("Installer: %s", hasInstaller ? "OK" : "FAIL");

    // 4. Init SystemInfo (exact 64-byte OrbisKernelSwVersion struct - fixes FW 9.00 -> 11.00 bug!)
    SystemInfo_Init();

    // 5. Init Scene2D Graphics
    Scene2D* scene = new Scene2D(FRAME_WIDTH, FRAME_HEIGHT, 4);
    bool hasGraphics = scene->Init(0xC000000, 2);
    Log("Graphics: %s", hasGraphics ? "OK" : "FAIL");

    // 6. Start 3 HTTP ports (12813, 12800, 12801) + UDP auto-discovery beacon (12814)
    WebServer_SetInstaller(installer);
    int serverRet = WebServer_Start(PORT, 12800, 12801);
    bool hasServer = (serverRet == 0);
    s_serverRunning = true;

    int serverThreadId = -1;
    int workerThreadId = -1;
    if (hasServer) {
        serverThreadId = Thread_Create(WebServerThread, NULL, "WebServer");
        workerThreadId = Thread_Create(InstallWorkerThread, NULL, "InstallWorker");
    }

    // 7. Single clean startup notification (no debug spam!)
    char startupMsg[160];
    snprintf(startupMsg, sizeof(startupMsg), "STORM PKG " APP_VER " - %s:%d/%d/%d [%s]",
             ipAddr, PORT, WebServer_GetRpiPort(), WebServer_GetPkgFlowPort(), Localization_GetLanguageCode());
    ShowNotification(startupMsg);

    // 8. Init DualShock 4 pad
    int32_t userId = installer->GetUserId();
    int32_t fgUser = -1;
    int32_t padUserId = userId;
    if (sceUserServiceGetForegroundUser(&fgUser) >= 0 && fgUser > 0) padUserId = fgUser;

    scePadInit();
    int padHandle = scePadOpen(padUserId, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    if (padHandle < 0 && padUserId != userId) padHandle = scePadOpen(userId, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    if (padHandle < 0) padHandle = scePadGetHandle(padUserId, ORBIS_PAD_PORT_TYPE_STANDARD, 0);
    if (padHandle < 0) padHandle = scePadOpen(0xFF, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    if (padHandle < 0) padHandle = scePadOpen(0xFE, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);

    // 9. Load & pre-bake background ONCE
    const char* bgPaths[] = {
        "/mnt/sandbox/pfsmnt/SPPI01313-app0/assets/bg.png",
        "/mnt/sandbox/pfsmnt/SPPI01313-app0/sce_sys/pic1.png",
        "/app0/assets/bg.png",
        "/data/pic1.png",
        "/data/bg.png"
    };
    PNG* bgPng = NULL;
    for (int i = 0; i < 5; i++) {
        int fd = sceKernelOpen(bgPaths[i], 0x0000, 0);
        if (fd >= 0) {
            off_t fileSize = sceKernelLseek(fd, 0, SEEK_END);
            sceKernelLseek(fd, 0, SEEK_SET);
            if (fileSize > 0 && fileSize < 20 * 1024 * 1024) {
                uint8_t* buf = (uint8_t*)malloc((size_t)fileSize);
                if (buf) {
                    if (sceKernelRead(fd, buf, (size_t)fileSize) == (ssize_t)fileSize) {
                        bgPng = new PNG(buf, (int)fileSize);
                        if (!bgPng || !bgPng->data) {
                            if (bgPng) delete bgPng;
                            bgPng = NULL;
                        }
                    }
                    free(buf);
                }
            }
            sceKernelClose(fd);
            if (bgPng) break;
        }
    }
    uint32_t* bgCache = BuildPrebakedBackground(bgPng);
    if (bgPng) { delete bgPng; bgPng = NULL; }

    // 10. Load cached TrueType fonts (Century Gothic with Cyrillic + Unicode)
    Font* fontHeader = new Font(century_gothic_ttf, century_gothic_ttf_len, 32);
    Font* fontBold = new Font(century_gothic_ttf, century_gothic_ttf_len, 22);
    Font* fontRegular = new Font(century_gothic_ttf, century_gothic_ttf_len, 20);
    Font* fontSmall = new Font(century_gothic_ttf, century_gothic_ttf_len, 16);

    // STORM AURORA FLUID Midnight Theme Colors
    Color colHeader = {20, 16, 38, 255};
    Color colAccent = {139, 92, 246, 255}; // Violet #8B5CF6
    Color colCyan = {6, 182, 212, 255};    // Cyan #06B6D4
    Color colText = {248, 250, 252, 255};
    Color colMuted = {180, 169, 214, 255};
    Color colSuccess = {52, 211, 153, 255};
    Color colError = {251, 113, 133, 255};
    Color colRowBg = {26, 21, 50, 225};
    Color colRowSel = {46, 38, 82, 245};
    Color colTrack = {18, 14, 34, 255};

    InstallTask* tasks = new InstallTask[MAX_TASKS];
    std::map<int, PNG*> iconCache;
    StorageInfo userStorage;
    memset(&userStorage, 0, sizeof(userStorage));
    SystemInfo_GetStorage("/user", &userStorage);

    int frameID = 0;
    int selectedRow = 0;
    int scrollOffset = 0;
    const int rowsPerPage = 7;
    bool showMenu = false;
    int menuOption = 0;
    bool showFullscreenIcon = false;

    uint32_t lastBtns = 0;
    int holdCounter = 0;
    int lastTaskCount = 0;
    int taskCount = 0;
    OrbisPadData padBuf[64];

    while (s_serverRunning) {
        // === ZERO-DROP GAMEPAD INPUT: drain buffered ring via scePadRead ===
        uint32_t pressedEdges = 0;
        uint32_t heldNow = 0;
        int samples = (padHandle >= 0) ? scePadRead(padHandle, padBuf, 64) : 0;
        if (samples > 0) {
            for (int s = 0; s < samples; s++) {
                uint32_t b = padBuf[s].buttons;
                pressedEdges |= (b & ~lastBtns);
                lastBtns = b;
            }
            heldNow = lastBtns;
        } else if (padHandle >= 0) {
            OrbisPadData pd;
            if (scePadReadState(padHandle, &pd) == 0) {
                uint32_t b = pd.buttons;
                pressedEdges |= (b & ~lastBtns);
                lastBtns = b;
                heldNow = b;
            }
        }

        // Refresh task snapshot at 6 Hz (~10 frames) to avoid spamming BGFT RPC while keeping 60 FPS UI!
        if (frameID % 10 == 0 || pressedEdges != 0) {
            taskCount = installer->GetTasks(tasks, MAX_TASKS);
        }
        if (frameID % 120 == 0) {
            SystemInfo_GetStorage("/user", &userStorage);
        }

        if (showFullscreenIcon) {
            if (pressedEdges) showFullscreenIcon = false;
        } else if (showMenu) {
            if (pressedEdges & ORBIS_PAD_BUTTON_UP) menuOption = (menuOption == 0) ? 1 : 0;
            if (pressedEdges & ORBIS_PAD_BUTTON_DOWN) menuOption = (menuOption == 1) ? 0 : 1;
            if (pressedEdges & ORBIS_PAD_BUTTON_CIRCLE) showMenu = false;
            if (pressedEdges & ORBIS_PAD_BUTTON_CROSS) {
                if (menuOption == 0 && selectedRow < taskCount) {
                    int tid = tasks[selectedRow].taskId;
                    const char* st = tasks[selectedRow].status;
                    if (strstr(st, "Downloading") || strstr(st, "Installing")) {
                        installer->StopTask(tid);
                        ShowNotification(Loc(STR_TASK_STOPPED));
                    }
                    installer->UnregisterTask(tid);
                    ShowNotification(Loc(STR_TASK_REMOVED));
                    auto it = iconCache.find(tid);
                    if (it != iconCache.end()) {
                        if (it->second) delete it->second;
                        iconCache.erase(it);
                    }
                    taskCount = installer->GetTasks(tasks, MAX_TASKS);
                }
                showMenu = false;
            }
        } else {
            if (pressedEdges & ORBIS_PAD_BUTTON_DOWN) {
                selectedRow++;
                holdCounter = 0;
            } else if (heldNow & ORBIS_PAD_BUTTON_DOWN) {
                if (++holdCounter > 18) { selectedRow++; holdCounter = 12; }
            } else if (pressedEdges & ORBIS_PAD_BUTTON_UP) {
                selectedRow--;
                holdCounter = 0;
            } else if (heldNow & ORBIS_PAD_BUTTON_UP) {
                if (++holdCounter > 18) { selectedRow--; holdCounter = 12; }
            } else {
                holdCounter = 0;
            }

            if (pressedEdges & ORBIS_PAD_BUTTON_L1) selectedRow -= rowsPerPage;
            if (pressedEdges & ORBIS_PAD_BUTTON_R1) selectedRow += rowsPerPage;
            if ((pressedEdges & ORBIS_PAD_BUTTON_CROSS) && taskCount > 0) {
                showMenu = true;
                menuOption = 0;
            }
            if ((pressedEdges & ORBIS_PAD_BUTTON_SQUARE) && taskCount > 0 && selectedRow < taskCount) {
                showFullscreenIcon = true;
            }
            if (pressedEdges & ORBIS_PAD_BUTTON_TRIANGLE) {
                Localization_CycleLanguage();
                char lm[128];
                snprintf(lm, sizeof(lm), "%s: %s", Loc(STR_LANG_NAME), Localization_GetLanguageCode());
                ShowNotification(lm);
            }
        }

        if (taskCount > lastTaskCount) {
            selectedRow = taskCount - 1;
        }
        lastTaskCount = taskCount;

        if (taskCount == 0) selectedRow = 0;
        else if (selectedRow < 0) selectedRow = 0;
        else if (selectedRow >= taskCount) selectedRow = taskCount - 1;

        if (selectedRow < scrollOffset) scrollOffset = selectedRow;
        if (selectedRow >= scrollOffset + rowsPerPage) scrollOffset = selectedRow - rowsPerPage + 1;
        if (scrollOffset < 0) scrollOffset = 0;

        if (hasGraphics) {
            if (bgCache) scene->BlitBuffer(bgCache, FRAME_WIDTH, FRAME_HEIGHT);
            else scene->FrameBufferFill(Color(13, 11, 24, 255));

            // Header bar (115px)
            scene->DrawRectangle(0, 0, FRAME_WIDTH, 115, colHeader);
            scene->DrawRectangle(0, 113, FRAME_WIDTH, 2, colCyan);

            fontHeader->DrawText(scene, 48, 28, Loc(STR_APP_TITLE), colText);

            const SystemModelInfo* sysInfo = SystemInfo_Get();
            char sysLine[160];
            snprintf(sysLine, sizeof(sysLine), "%s  |  FW %s  |  %s %s  |  %s",
                     sysInfo->modelName, sysInfo->firmwareStr, sysInfo->henName, sysInfo->henVersion, Loc(STR_DISCOVERY));
            fontSmall->DrawText(scene, 48, 76, sysLine, colMuted);

            char langHint[64];
            snprintf(langHint, sizeof(langHint), "△ [%s] %s", Localization_GetLanguageCode(), Loc(STR_LANG_NAME));
            fontSmall->DrawText(scene, 760, 76, langHint, colCyan);

            char statusLine[160];
            snprintf(statusLine, sizeof(statusLine), "%s : %d / %d / %d  |  %s",
                     ipAddr, PORT, WebServer_GetRpiPort(), WebServer_GetPkgFlowPort(),
                     s_serverRunning ? Loc(STR_ONLINE) : Loc(STR_OFFLINE));
            fontBold->DrawText(scene, 1120, 32, statusLine, s_serverRunning ? colSuccess : colError);

            char storageLine[160];
            if (userStorage.available) {
                snprintf(storageLine, sizeof(storageLine), "%s: %.1f GB %s %.1f GB",
                         Loc(STR_STORAGE), userStorage.freeGB, Loc(STR_FREE_OF), userStorage.totalGB);
            } else {
                snprintf(storageLine, sizeof(storageLine), "%s: -", Loc(STR_STORAGE));
            }
            fontSmall->DrawText(scene, 1120, 76, storageLine, userStorage.isLowSpace ? colError : colText);

            // Gauge bar
            int barX = 1610, barY = 78, barW = 200, barH = 12;
            scene->DrawRectangle(barX - 1, barY - 1, barW + 2, barH + 2, Color(139, 92, 246, 255));
            scene->DrawRectangle(barX, barY, barW, barH, colTrack);
            int fillW = userStorage.available ? (barW * (100 - userStorage.percentUsed)) / 100 : 0;
            if (fillW < 0) fillW = 0;
            if (fillW > barW) fillW = barW;
            scene->DrawRectangle(barX, barY, fillW, barH, userStorage.isLowSpace ? colError : colSuccess);

            char pctStr[16];
            snprintf(pctStr, sizeof(pctStr), "%d%%", userStorage.available ? (100 - userStorage.percentUsed) : 0);
            fontSmall->DrawText(scene, barX + barW + 10, 74, pctStr, colMuted);

            // Table geometry
            int tableX = 48, tableY = 175, tableW = 1824, rowH = 100;
            int xID = tableX + 16;
            int xCAT = tableX + 120;
            int xICON = tableX + 218;
            int xTITLE = tableX + 328;
            int xTITLEID = tableX + 1110;
            int xSIZE = tableX + 1310;
            int xSTATUS = tableX + 1480;
            int xPROG = tableX + 1690;

            uint64_t totalDoneBytes = 0, totalQueueBytes = 0;
            int doneCount = 0, queueCount = 0;
            for (int i = 0; i < taskCount; i++) {
                if (strstr(tasks[i].status, "Completed") || strstr(tasks[i].status, "Installed")) {
                    doneCount++; totalDoneBytes += tasks[i].totalSize;
                } else {
                    queueCount++; totalQueueBytes += tasks[i].totalSize;
                }
            }
            char qLine[96];
            snprintf(qLine, sizeof(qLine), "%s: %d  |  %.2f GB", Loc(STR_PENDING), queueCount, (float)totalQueueBytes / (1024.0f * 1024.0f * 1024.0f));
            fontBold->DrawText(scene, xID, tableY - 40, qLine, colCyan);

            char dLine[96];
            snprintf(dLine, sizeof(dLine), "%s: %d  |  %.2f GB", Loc(STR_COMPLETED), doneCount, (float)totalDoneBytes / (1024.0f * 1024.0f * 1024.0f));
            fontBold->DrawText(scene, xSIZE, tableY - 40, dLine, colSuccess);

            fontBold->DrawText(scene, xID, tableY, Loc(STR_COL_ID), colMuted);
            fontBold->DrawText(scene, xCAT, tableY, Loc(STR_COL_CAT), colMuted);
            fontBold->DrawText(scene, xICON, tableY, Loc(STR_COL_ICON), colMuted);
            fontBold->DrawText(scene, xTITLE, tableY, Loc(STR_COL_TITLE), colMuted);
            fontBold->DrawText(scene, xTITLEID, tableY, Loc(STR_COL_TITLE_ID), colMuted);
            fontBold->DrawText(scene, xSIZE, tableY, Loc(STR_COL_SIZE), colMuted);
            fontBold->DrawText(scene, xSTATUS, tableY, Loc(STR_COL_STATUS), colMuted);
            fontBold->DrawText(scene, xPROG, tableY, Loc(STR_COL_PROGRESS), colMuted);

            if (taskCount == 0) {
                scene->DrawRectangle(tableX, tableY + 46, tableW, 120, colRowBg);
                fontBold->DrawText(scene, tableX + 60, tableY + 90, Loc(STR_WAITING_PACKAGES), colMuted);
            }

            for (int i = scrollOffset; i < taskCount && i < scrollOffset + rowsPerPage; i++) {
                int vis = i - scrollOffset;
                int rowY = tableY + 42 + vis * (rowH + 8);
                bool sel = (i == selectedRow);
                if (sel) {
                    scene->DrawRectangle(tableX - 3, rowY - 3, tableW + 6, rowH + 6, colAccent);
                }
                scene->DrawRectangle(tableX, rowY, tableW, rowH, sel ? colRowSel : colRowBg);

                int tid = tasks[i].taskId;
                if (iconCache.find(tid) == iconCache.end() && strlen(tasks[i].iconPath) > 0) {
                    PNG* ic = new PNG(tasks[i].iconPath);
                    if (ic && ic->data) iconCache[tid] = ic;
                    else { if (ic) delete ic; iconCache[tid] = NULL; }
                }
                PNG* ic = iconCache[tid];
                if (ic) ic->Draw(scene, xICON, rowY + 8, 84, 84);
                else scene->DrawRectangle(xICON, rowY + 8, 84, 84, colTrack);

                char idStr[16];
                snprintf(idStr, sizeof(idStr), "#%d", tid);
                char szStr[32];
                if (tasks[i].totalSize == 0) strcpy(szStr, "-");
                else if (tasks[i].totalSize < 1024 * 1024) snprintf(szStr, sizeof(szStr), "%.1f KB", (float)tasks[i].totalSize / 1024.0f);
                else if (tasks[i].totalSize < 1024ULL * 1024 * 1024) snprintf(szStr, sizeof(szStr), "%.1f MB", (float)tasks[i].totalSize / (1024.0f * 1024.0f));
                else snprintf(szStr, sizeof(szStr), "%.2f GB", (float)tasks[i].totalSize / (1024.0f * 1024.0f * 1024.0f));

                char progStr[16];
                snprintf(progStr, sizeof(progStr), "%d%%", (int)(tasks[i].progress * 100.0f));

                const char* stTxt = tasks[i].status;
                Color stCol = colText;
                if (strstr(tasks[i].status, "Downloading")) { stTxt = Loc(STR_DOWNLOADING); stCol = colCyan; }
                else if (strstr(tasks[i].status, "Installing")) { stTxt = Loc(STR_INSTALLING); stCol = colAccent; }
                else if (strstr(tasks[i].status, "Completed") || strstr(tasks[i].status, "Installed")) { stTxt = Loc(STR_COMPLETED); stCol = colSuccess; }
                else if (strstr(tasks[i].status, "Err") || strstr(tasks[i].status, "Error")) { stTxt = Loc(STR_ERROR); stCol = colError; }
                else if (strstr(tasks[i].status, "Preparing")) { stTxt = Loc(STR_PREPARING); stCol = colMuted; }

                SanitizeString(tasks[i].title);
                fontRegular->DrawText(scene, xID, rowY + 38, idStr, colText);
                fontRegular->DrawText(scene, xCAT, rowY + 38, LocCategory(tasks[i].category), colCyan);
                fontRegular->DrawText(scene, xTITLE, rowY + 38, tasks[i].title, colText);
                fontRegular->DrawText(scene, xTITLEID, rowY + 38, tasks[i].titleId, colMuted);
                fontRegular->DrawText(scene, xSIZE, rowY + 38, szStr, colText);
                fontRegular->DrawText(scene, xSTATUS, rowY + 38, stTxt, stCol);
                fontBold->DrawText(scene, xPROG, rowY + 38, progStr, stCol);

                // Inline bottom progress bar inside row
                int pBarW = tableW - 24;
                int pFill = (int)(pBarW * tasks[i].progress);
                scene->DrawRectangle(tableX + 12, rowY + rowH - 8, pBarW, 4, colTrack);
                if (pFill > 0) scene->DrawRectangle(tableX + 12, rowY + rowH - 8, pFill, 4, stCol);
            }

            // Bottom control hint bar
            scene->DrawRectangle(0, FRAME_HEIGHT - 56, FRAME_WIDTH, 56, colHeader);
            fontSmall->DrawText(scene, 48, FRAME_HEIGHT - 36, Loc(STR_CONTROLS_HINT), colMuted);

            if (showMenu) {
                scene->DrawRectangle(0, 0, FRAME_WIDTH, FRAME_HEIGHT, Color(0, 0, 0, 165));
                int mx = 660, my = 390, mw = 600, mh = 260;
                scene->DrawRectangle(mx - 2, my - 2, mw + 4, mh + 4, colAccent);
                scene->DrawRectangle(mx, my, mw, mh, colHeader);
                fontBold->DrawText(scene, mx + 36, my + 28, Loc(STR_MENU_MANAGE), colCyan);
                scene->DrawRectangle(mx + 32, my + 88, mw - 64, 58, menuOption == 0 ? colAccent : colRowBg);
                fontRegular->DrawText(scene, mx + 56, my + 104, Loc(STR_MENU_DELETE), colText);
                scene->DrawRectangle(mx + 32, my + 162, mw - 64, 58, menuOption == 1 ? colAccent : colRowBg);
                fontRegular->DrawText(scene, mx + 56, my + 178, Loc(STR_MENU_BACK), colText);
            }

            if (showFullscreenIcon && selectedRow < taskCount) {
                scene->DrawRectangle(0, 0, FRAME_WIDTH, FRAME_HEIGHT, Color(0, 0, 0, 215));
                PNG* ic = iconCache[tasks[selectedRow].taskId];
                if (ic) ic->Draw(scene, (FRAME_WIDTH - 512) / 2, (FRAME_HEIGHT - 512) / 2 - 20, 512, 512);
                else fontBold->DrawText(scene, 820, 520, Loc(STR_NO_ICON), colMuted);
                fontSmall->DrawText(scene, 740, 820, Loc(STR_HELP_CLOSE), colMuted);
            }

            scene->SubmitFlip(frameID);
            scene->FrameWait(frameID);
            frameID++;
        } else {
            Thread_Sleep(16);
        }
    }

    s_serverRunning = false;
    WebServer_Stop();
    if (serverThreadId >= 0) Thread_Join(serverThreadId);
    if (workerThreadId >= 0) Thread_Join(workerThreadId);
    for (auto& kv : iconCache) { if (kv.second) delete kv.second; }
    if (bgCache) free(bgCache);
    delete[] tasks;
    delete fontHeader; delete fontBold; delete fontRegular; delete fontSmall;
    delete scene;
    delete installer;
    return 0;
}
