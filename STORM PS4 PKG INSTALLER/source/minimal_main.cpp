// STORM PS4 PKG INSTALLER 2.1.4 - STORM HYPER VELVET 2.0.0 Native 1080p 60 FPS UI, Live Temps, USB Browser, PC Catalog
#include "../include/Graphics.h"
#include "../include/UiRenderer.h"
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
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <dirent.h>
#include <sys/stat.h>
#include <pthread.h>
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

#ifndef ORBIS_PAD_BUTTON_OPTIONS
#define ORBIS_PAD_BUTTON_OPTIONS 0x00000008u
#endif

#define PORT 12813
#define APP_VER "2.1.4"
#define DEFAULT_SENDER_PORT 8899
#define MAX_USB_PKGS 256
#define MAX_CATALOG_ITEMS 256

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

static volatile bool s_serverRunning = false;
static volatile bool s_forceTelemetryRefresh = true;
static Installer* s_globalInstaller = NULL;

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

// Background telemetry & task snapshot state (eliminates BGFT/statvfs stalls on 60 FPS UI thread!)
static pthread_mutex_t s_uiStateMutex = PTHREAD_MUTEX_INITIALIZER;
static InstallTask* s_snapTasks = NULL;
static int s_snapTaskCount = 0;
static StorageInfo s_snapUserStorage;
static StorageInfo s_snapVolumes[MAX_STORAGE_VOLUMES];
static int s_snapVolumeCount = 0;
static int s_snapCpuTempC = -1;
static int s_snapSocTempC = -1;
static char s_snapIpAddr[32] = "0.0.0.0";

static void* TelemetryThread(void* arg) {
    (void)arg;
    Log("Telemetry thread started");
    InstallTask* localTasks = (InstallTask*)malloc(sizeof(InstallTask) * MAX_TASKS);
    if (!localTasks) return NULL;

    int tick = 0;
    while (s_serverRunning) {
        bool refreshSys = (tick % 8 == 0) || s_forceTelemetryRefresh;
        bool refreshIp = (tick % 20 == 0);
        s_forceTelemetryRefresh = false;

        int tCount = 0;
        if (s_globalInstaller && s_globalInstaller->IsInitialized()) {
            tCount = s_globalInstaller->GetTasks(localTasks, MAX_TASKS);
        }

        StorageInfo localVols[MAX_STORAGE_VOLUMES];
        StorageInfo localUser;
        int localVolCount = 0;
        int localCpu = -1, localSoc = -1;
        bool gotSys = false;

        if (refreshSys) {
            localVolCount = SystemInfo_GetAllVolumes(localVols, MAX_STORAGE_VOLUMES);
            memset(&localUser, 0, sizeof(localUser));
            bool foundUser = false;
            for (int v = 0; v < localVolCount; v++) {
                if (strcmp(localVols[v].id, "user") == 0) {
                    localUser = localVols[v];
                    foundUser = true;
                    break;
                }
            }
            if (!foundUser) {
                SystemInfo_GetStorage("/user", &localUser);
            }
            SystemInfo_GetTemperatures(&localCpu, &localSoc);
            gotSys = true;
        }

        char newIp[32] = {0};
        if (refreshIp) {
            bool needIp = false;
            pthread_mutex_lock(&s_uiStateMutex);
            needIp = (strcmp(s_snapIpAddr, "0.0.0.0") == 0 || s_snapIpAddr[0] == '\0');
            pthread_mutex_unlock(&s_uiStateMutex);
            if (needIp) {
                OrbisNetCtlInfo ninfo;
                memset(&ninfo, 0, sizeof(ninfo));
                if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &ninfo) >= 0 && ninfo.ip_address[0] != '\0') {
                    strncpy(newIp, ninfo.ip_address, sizeof(newIp) - 1);
                    newIp[sizeof(newIp) - 1] = '\0';
                    WebServer_SetLocalIp(newIp);
                }
            }
        }

        pthread_mutex_lock(&s_uiStateMutex);
        if (s_snapTasks) {
            memcpy(s_snapTasks, localTasks, (size_t)tCount * sizeof(InstallTask));
            s_snapTaskCount = tCount;
        }
        if (gotSys) {
            memcpy(s_snapVolumes, localVols, sizeof(s_snapVolumes));
            s_snapVolumeCount = localVolCount;
            s_snapUserStorage = localUser;
            s_snapCpuTempC = localCpu;
            s_snapSocTempC = localSoc;
        }
        if (newIp[0] != '\0') {
            strncpy(s_snapIpAddr, newIp, sizeof(s_snapIpAddr) - 1);
            s_snapIpAddr[sizeof(s_snapIpAddr) - 1] = '\0';
        }
        pthread_mutex_unlock(&s_uiStateMutex);

        tick++;
        for (int s = 0; s < 5 && s_serverRunning && !s_forceTelemetryRefresh; s++) {
            Thread_Sleep(50);
        }
    }

    free(localTasks);
    return NULL;
}

static bool HasPkgExtension(const char* name) {
    if (!name) return false;
    size_t len = strlen(name);
    if (len < 4) return false;
    return (tolower((unsigned char)name[len - 4]) == '.' &&
            tolower((unsigned char)name[len - 3]) == 'p' &&
            tolower((unsigned char)name[len - 2]) == 'k' &&
            tolower((unsigned char)name[len - 1]) == 'g');
}

static void ScanUsbDir(const char* dirPath, UsbPkgEntry* out, int* count, int maxCount, int depth) {
    if (!dirPath || *count >= maxCount || depth > 1) return;
    DIR* d = opendir(dirPath);
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d)) != NULL && *count < maxCount) {
        if (e->d_name[0] == '.') continue;
        char fullPath[512];
        snprintf(fullPath, sizeof(fullPath), "%s/%s", dirPath, e->d_name);
        struct stat st;
        if (stat(fullPath, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth == 0) ScanUsbDir(fullPath, out, count, maxCount, depth + 1);
        } else if (S_ISREG(st.st_mode) && HasPkgExtension(e->d_name)) {
            UsbPkgEntry* ent = &out[*count];
            strncpy(ent->path, fullPath, sizeof(ent->path) - 1);
            ent->path[sizeof(ent->path) - 1] = '\0';
            strncpy(ent->name, e->d_name, sizeof(ent->name) - 1);
            ent->name[sizeof(ent->name) - 1] = '\0';
            ent->size = (st.st_size > 0) ? (uint64_t)st.st_size : 0;
            (*count)++;
        }
    }
    closedir(d);
}

static pthread_mutex_t s_usbMutex = PTHREAD_MUTEX_INITIALIZER;
static UsbPkgEntry* s_usbItems = NULL;
static int s_usbCountShared = 0;
static bool s_usbScanning = false;

static void* UsbScanThread(void* arg) {
    bool notify = (arg != NULL);
    UsbPkgEntry* tmp = (UsbPkgEntry*)malloc(sizeof(UsbPkgEntry) * MAX_USB_PKGS);
    int count = 0;
    if (tmp) {
        ScanUsbDir("/mnt/usb0", tmp, &count, MAX_USB_PKGS, 0);
        ScanUsbDir("/mnt/usb1", tmp, &count, MAX_USB_PKGS, 0);
    }
    Log("ScanUsbPkgs: found %d pkg files", count);

    pthread_mutex_lock(&s_usbMutex);
    if (tmp && s_usbItems && count > 0) {
        memcpy(s_usbItems, tmp, (size_t)count * sizeof(UsbPkgEntry));
    }
    s_usbCountShared = count;
    s_usbScanning = false;
    pthread_mutex_unlock(&s_usbMutex);

    if (tmp) free(tmp);
    if (notify) {
        char um[64];
        snprintf(um, sizeof(um), "USB PKG: %d", count);
        ShowNotification(um);
    }
    return NULL;
}

static void StartUsbScan(bool notifyWhenDone) {
    pthread_mutex_lock(&s_usbMutex);
    if (s_usbScanning) {
        pthread_mutex_unlock(&s_usbMutex);
        return;
    }
    s_usbScanning = true;
    pthread_mutex_unlock(&s_usbMutex);

    pthread_t th;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&attr, 256 * 1024);
    if (pthread_create(&th, &attr, UsbScanThread, notifyWhenDone ? (void*)1 : NULL) != 0) {
        pthread_mutex_lock(&s_usbMutex);
        s_usbScanning = false;
        pthread_mutex_unlock(&s_usbMutex);
    }
    pthread_attr_destroy(&attr);
}

// Lightweight C JSON field extractors for PC SENDER /api/catalog
static bool CatExtractString(const char* obj, const char* key, char* out, size_t outSize) {
    if (!obj || !key || !out || outSize < 2) return false;
    out[0] = '\0';
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(obj, pat);
    if (!p) return false;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') return false;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != '"') return false;
    p++;
    size_t o = 0;
    while (*p && *p != '"' && o + 1 < outSize) {
        if (*p == '\\' && p[1] == '/') { out[o++] = '/'; p += 2; }
        else if (*p == '\\' && p[1] == '"') { out[o++] = '"'; p += 2; }
        else if (*p == '\\' && p[1] == '\\') { out[o++] = '\\'; p += 2; }
        else if (*p == '\\' && p[1] != '\0') { out[o++] = p[1]; p += 2; }
        else { out[o++] = *p++; }
    }
    out[o] = '\0';
    return o > 0;
}

static uint64_t CatExtractUInt64(const char* obj, const char* key) {
    if (!obj || !key) return 0;
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(obj, pat);
    if (!p) return 0;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') return 0;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == '"') p++;
    if (*p < '0' || *p > '9') return 0;
    return strtoull(p, NULL, 10);
}

static int ParseCatalogJson(const char* json, CatalogEntry* out, int maxCount) {
    if (!json || !out || maxCount <= 0) return 0;
    const char* arr = strchr(json, '[');
    if (!arr) return 0;
    const char* p = arr + 1;
    int count = 0;

    while (*p && count < maxCount) {
        while (*p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ',')) p++;
        if (*p == ']' || *p == '\0') break;
        if (*p != '{') { p++; continue; }

        const char* objStart = p;
        int depth = 0;
        bool inStr = false;
        while (*p) {
            if (inStr) {
                if (*p == '\\' && p[1] != '\0') { p += 2; continue; }
                if (*p == '"') inStr = false;
            } else {
                if (*p == '"') inStr = true;
                else if (*p == '{') depth++;
                else if (*p == '}') {
                    depth--;
                    if (depth == 0) { p++; break; }
                }
            }
            p++;
        }

        size_t objLen = (size_t)(p - objStart);
        if (objLen > 2 && objLen < 4096) {
            char objBuf[4096];
            memcpy(objBuf, objStart, objLen);
            objBuf[objLen] = '\0';

            CatalogEntry ent;
            memset(&ent, 0, sizeof(ent));
            CatExtractString(objBuf, "id", ent.id, sizeof(ent.id));
            if (!CatExtractString(objBuf, "title", ent.title, sizeof(ent.title))) {
                CatExtractString(objBuf, "name", ent.title, sizeof(ent.title));
            }
            if (!CatExtractString(objBuf, "titleId", ent.titleId, sizeof(ent.titleId))) {
                CatExtractString(objBuf, "title_id", ent.titleId, sizeof(ent.titleId));
            }
            CatExtractString(objBuf, "category", ent.category, sizeof(ent.category));
            if (ent.category[0] == '\0') strncpy(ent.category, "gd", sizeof(ent.category) - 1);
            ent.size = CatExtractUInt64(objBuf, "size");
            if (ent.size == 0) ent.size = CatExtractUInt64(objBuf, "sizeBytes");
            if (ent.size == 0) ent.size = CatExtractUInt64(objBuf, "file_size");
            CatExtractString(objBuf, "url", ent.url, sizeof(ent.url));

            if (ent.url[0] != '\0' || ent.title[0] != '\0') {
                if (ent.id[0] == '\0') snprintf(ent.id, sizeof(ent.id), "%d", count + 1);
                if (ent.title[0] == '\0') strncpy(ent.title, ent.id, sizeof(ent.title) - 1);
                if (ent.titleId[0] == '\0') strncpy(ent.titleId, "-", sizeof(ent.titleId) - 1);
                out[count++] = ent;
            }
        }
    }
    return count;
}

static pthread_mutex_t s_catalogMutex = PTHREAD_MUTEX_INITIALIZER;
static CatalogEntry* s_catalogItems = NULL;
static int s_catalogCount = 0;
static bool s_catalogFetching = false;
static bool s_catalogConnected = false;
static char s_catalogStatus[128] = {0};

static void* CatalogFetchThread(void* arg) {
    (void)arg;
    char senderIp[32] = {0};
    int senderPort = 0;
    bool hasSender = WebServer_GetLastSender(senderIp, sizeof(senderIp), &senderPort);
    if (!hasSender) {
        pthread_mutex_lock(&s_catalogMutex);
        s_catalogConnected = false;
        s_catalogCount = 0;
        s_catalogStatus[0] = '\0';
        s_catalogFetching = false;
        pthread_mutex_unlock(&s_catalogMutex);
        return NULL;
    }
    if (senderPort <= 0) {
        senderPort = DEFAULT_SENDER_PORT;
    }

    char url[160];
    snprintf(url, sizeof(url), "http://%s:%d/api/catalog", senderIp, senderPort);
    const int bufSize = 256 * 1024;
    char* respBuf = (char*)malloc((size_t)bufSize);
    CatalogEntry* tmp = (CatalogEntry*)malloc(sizeof(CatalogEntry) * MAX_CATALOG_ITEMS);
    if (!respBuf || !tmp) {
        if (respBuf) free(respBuf);
        if (tmp) free(tmp);
        pthread_mutex_lock(&s_catalogMutex);
        s_catalogFetching = false;
        pthread_mutex_unlock(&s_catalogMutex);
        return NULL;
    }

    int got = HttpHelper_GetText(url, respBuf, bufSize);
    Log("CatalogFetch: %s -> %d bytes", url, got);

    pthread_mutex_lock(&s_catalogMutex);
    s_catalogConnected = true;
    if (got > 0) {
        int parsed = ParseCatalogJson(respBuf, tmp, MAX_CATALOG_ITEMS);
        if (s_catalogItems && parsed > 0) memcpy(s_catalogItems, tmp, (size_t)parsed * sizeof(CatalogEntry));
        s_catalogCount = parsed;
        snprintf(s_catalogStatus, sizeof(s_catalogStatus), "%s:%d (%d)", senderIp, senderPort, parsed);
    } else {
        s_catalogCount = 0;
        snprintf(s_catalogStatus, sizeof(s_catalogStatus), "%s:%d (%s %d)", senderIp, senderPort, Loc(STR_CATALOG_ERR), got);
    }
    s_catalogFetching = false;
    pthread_mutex_unlock(&s_catalogMutex);

    free(tmp);
    free(respBuf);
    return NULL;
}

static void StartCatalogFetch() {
    pthread_mutex_lock(&s_catalogMutex);
    if (s_catalogFetching) {
        pthread_mutex_unlock(&s_catalogMutex);
        return;
    }
    s_catalogFetching = true;
    pthread_mutex_unlock(&s_catalogMutex);

    pthread_t th;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&attr, 256 * 1024);
    if (pthread_create(&th, &attr, CatalogFetchThread, NULL) != 0) {
        pthread_mutex_lock(&s_catalogMutex);
        s_catalogFetching = false;
        pthread_mutex_unlock(&s_catalogMutex);
    }
    pthread_attr_destroy(&attr);
}

static pthread_mutex_t s_bgJobMutex = PTHREAD_MUTEX_INITIALIZER;
static volatile int s_activeBgJobs = 0;

static void BgJobEnter() {
    pthread_mutex_lock(&s_bgJobMutex);
    s_activeBgJobs++;
    pthread_mutex_unlock(&s_bgJobMutex);
}

static void BgJobLeave() {
    pthread_mutex_lock(&s_bgJobMutex);
    if (s_activeBgJobs > 0) s_activeBgJobs--;
    pthread_mutex_unlock(&s_bgJobMutex);
}

struct LocalInstallJob {
    Installer* installer;
    char path[512];
    char name[128];
};

static void* UsbInstallThread(void* arg) {
    BgJobEnter();
    LocalInstallJob* job = (LocalInstallJob*)arg;
    int res = job->installer->InstallLocalPkg(job->path);
    s_forceTelemetryRefresh = true;
    char msg[192];
    if (res >= 0) snprintf(msg, sizeof(msg), "%s: %s", Loc(STR_COMPLETED), job->name);
    else snprintf(msg, sizeof(msg), "%s (0x%X): %s", Loc(STR_ERROR), (unsigned int)res, job->name);
    ShowNotification(msg);
    free(job);
    BgJobLeave();
    return NULL;
}

struct CatalogInstallJob {
    Installer* installer;
    char url[512];
    char title[128];
    uint64_t size;
};

static void* CatalogInstallThread(void* arg) {
    BgJobEnter();
    CatalogInstallJob* job = (CatalogInstallJob*)arg;
    int res = job->installer->Install(job->url, job->title, job->size);
    s_forceTelemetryRefresh = true;
    char msg[192];
    if (res >= 0) snprintf(msg, sizeof(msg), "#%d %s", res, job->title);
    else snprintf(msg, sizeof(msg), "%s (0x%X): %s", Loc(STR_ERROR), (unsigned int)res, job->title);
    ShowNotification(msg);
    free(job);
    BgJobLeave();
    return NULL;
}

static void PruneIconCache(std::map<int, PNG*>& iconCache, const InstallTask* tasks, int taskCount) {
    for (auto it = iconCache.begin(); it != iconCache.end(); ) {
        bool exists = false;
        for (int k = 0; k < taskCount; k++) {
            if (tasks[k].taskId == it->first) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            if (it->second) delete it->second;
            it = iconCache.erase(it);
        } else {
            ++it;
        }
    }
}

int main() {
    LogInit();
    Log("=== STORM PS4 PKG INSTALLER " APP_VER " ===");

    // 1. Load ALL required system modules FIRST (fixes RU auto-detection on FW 9.00+)
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_VIDEO_OUT);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_BGFT);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);

    sceKernelLoadStartModule("/app0/sce_module/libc.prx", 0, NULL, 0, NULL, NULL);
    // libjbc.prx is loaded once under mutex inside Installer::Init() -> jbc_init()

    // 2. Auto-detect Orbis OS language AFTER SystemService module is loaded
    Localization_Init();

    // 3. Init Network pool BEFORE HttpHelper (fixes invalid netMemId=-1 in sceHttpInit!)
    sceNetInit();
    int netPoolId = sceNetPoolCreate("storm_net_pool", 4 * 1024 * 1024, 0);
    Log("sceNetPoolCreate = %d", netPoolId);
    sceNetCtlInit();
    int httpRet = HttpHelper_Init(netPoolId);
    Log("HttpHelper_Init = 0x%08X", httpRet);

    char ipAddr[32] = "0.0.0.0";
    OrbisNetCtlInfo info;
    memset(&info, 0, sizeof(info));
    if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &info) >= 0 && info.ip_address[0] != '\0') {
        strncpy(ipAddr, info.ip_address, sizeof(ipAddr) - 1);
    }
    WebServer_SetLocalIp(ipAddr);
    strncpy(s_snapIpAddr, ipAddr, sizeof(s_snapIpAddr) - 1);

    // 4. Init Installer BEFORE Graphics
    Installer* installer = new Installer();
    bool hasInstaller = installer && installer->Init();
    s_globalInstaller = installer;
    Log("Installer: %s", hasInstaller ? "OK" : "FAIL");

    // 5. Init SystemInfo (exact 64-byte OrbisKernelSwVersion struct)
    SystemInfo_Init();

    // 6. Init Scene2D Graphics
    Scene2D* scene = new Scene2D(FRAME_WIDTH, FRAME_HEIGHT, 4);
    bool hasGraphics = scene->Init(0xC000000, 2);
    Log("Graphics: %s", hasGraphics ? "OK" : "FAIL");

    // 7. Allocate shared UI snapshots before starting background threads
    s_snapTasks = new InstallTask[MAX_TASKS];
    s_usbItems = new UsbPkgEntry[MAX_USB_PKGS];
    s_catalogItems = new CatalogEntry[MAX_CATALOG_ITEMS];

    InstallTask* tasks = new InstallTask[MAX_TASKS];
    UsbPkgEntry* usbPkgs = new UsbPkgEntry[MAX_USB_PKGS];
    CatalogEntry* catalogSnap = new CatalogEntry[MAX_CATALOG_ITEMS];

    // 8. Start 3 HTTP ports (12813, 12800, 12801) + UDP beacon (12814) + Telemetry thread
    WebServer_SetInstaller(installer);
    int serverRet = WebServer_Start(PORT, 12800, 12801);
    bool hasServer = (serverRet == 0);
    s_serverRunning = true;

    int serverThreadId = -1;
    int workerThreadId = -1;
    int telemetryThreadId = Thread_Create(TelemetryThread, NULL, "Telemetry");
    if (hasServer) {
        serverThreadId = Thread_Create(WebServerThread, NULL, "WebServer");
        workerThreadId = Thread_Create(InstallWorkerThread, NULL, "InstallWorker");
    }

    // Async initial USB scan (never blocks startup!)
    StartUsbScan(false);

    // 9. Single clean startup notification
    char startupMsg[160];
    snprintf(startupMsg, sizeof(startupMsg), "STORM PKG " APP_VER " - %s:%d/%d/%d [%s]",
             ipAddr, PORT, WebServer_GetRpiPort(), WebServer_GetPkgFlowPort(), Localization_GetLanguageCode());
    ShowNotification(startupMsg);

    // 10. Init DualShock 4 pad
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

    // 11. Load & pre-bake background ONCE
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
    uint32_t* bgCache = UiRenderer_BuildPrebakedBackground(bgPng);
    if (bgPng) { delete bgPng; bgPng = NULL; }

    // 12. Load cached TrueType fonts (Century Gothic with Cyrillic + synthesized DS4 glyphs, HYPER VELVET 2.0.0 bold headers)
    Font* fontHeader = new Font(century_gothic_ttf, century_gothic_ttf_len, 32, true);
    Font* fontBold = new Font(century_gothic_ttf, century_gothic_ttf_len, 22, true);
    Font* fontRegular = new Font(century_gothic_ttf, century_gothic_ttf_len, 20, false);
    Font* fontSmall = new Font(century_gothic_ttf, century_gothic_ttf_len, 18, false);

    UiFonts uiFonts = { fontHeader, fontBold, fontRegular, fontSmall };
    UiTheme uiTheme = UiRenderer_GetDefaultTheme();

    std::map<int, PNG*> iconCache;
    StorageInfo userStorage;
    memset(&userStorage, 0, sizeof(userStorage));
    StorageInfo allVolumes[MAX_STORAGE_VOLUMES];
    memset(allVolumes, 0, sizeof(allVolumes));
    int volumeCount = 0;
    int cpuTempC = -1, socTempC = -1;
    int taskCount = 0;
    int usbCount = 0;
    bool usbScanning = false;

    int frameID = 0;
    int activeTab = 0; // 0 = Queue, 1 = USB PKGs, 2 = PC Catalog
    int selectedRows[3] = {0, 0, 0};
    int scrollOffsets[3] = {0, 0, 0};
    const int rowsPerPage = 7;
    bool showMenu = false;
    int menuOption = 0;
    const int menuCount = 5;
    bool showFullscreenIcon = false;

    uint32_t lastBtns = 0;
    int holdCounter = 0;
    int lastTaskCount = 0;
    OrbisPadData padBuf[64];

    while (s_serverRunning) {
        // === ZERO-DROP GAMEPAD INPUT ===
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

        // Fast non-blocking memory snapshot copies (zero I/O or IPC on UI thread!)
        pthread_mutex_lock(&s_uiStateMutex);
        taskCount = s_snapTaskCount;
        if (taskCount > 0) memcpy(tasks, s_snapTasks, (size_t)taskCount * sizeof(InstallTask));
        userStorage = s_snapUserStorage;
        volumeCount = s_snapVolumeCount;
        if (volumeCount > 0) memcpy(allVolumes, s_snapVolumes, (size_t)volumeCount * sizeof(StorageInfo));
        cpuTempC = s_snapCpuTempC;
        socTempC = s_snapSocTempC;
        strncpy(ipAddr, s_snapIpAddr, sizeof(ipAddr) - 1);
        ipAddr[sizeof(ipAddr) - 1] = '\0';
        pthread_mutex_unlock(&s_uiStateMutex);

        if (taskCount != lastTaskCount) {
            PruneIconCache(iconCache, tasks, taskCount);
        }

        pthread_mutex_lock(&s_usbMutex);
        usbCount = s_usbCountShared;
        usbScanning = s_usbScanning;
        if (activeTab == 1 && usbCount > 0) {
            memcpy(usbPkgs, s_usbItems, (size_t)usbCount * sizeof(UsbPkgEntry));
        }
        pthread_mutex_unlock(&s_usbMutex);

        int catCount = 0;
        bool catFetching = false;
        bool catConnected = false;
        char catStatus[128] = {0};
        pthread_mutex_lock(&s_catalogMutex);
        catCount = s_catalogCount;
        catFetching = s_catalogFetching;
        catConnected = s_catalogConnected;
        strncpy(catStatus, s_catalogStatus, sizeof(catStatus) - 1);
        if (activeTab == 2 && catCount > 0) {
            memcpy(catalogSnap, s_catalogItems, (size_t)catCount * sizeof(CatalogEntry));
        }
        pthread_mutex_unlock(&s_catalogMutex);

        if (pressedEdges & ORBIS_PAD_BUTTON_OPTIONS) {
            s_serverRunning = false;
            break;
        }

        if (showFullscreenIcon) {
            if (pressedEdges) showFullscreenIcon = false;
        } else if (showMenu) {
            if (pressedEdges & ORBIS_PAD_BUTTON_UP) menuOption = (menuOption + menuCount - 1) % menuCount;
            if (pressedEdges & ORBIS_PAD_BUTTON_DOWN) menuOption = (menuOption + 1) % menuCount;
            if (pressedEdges & ORBIS_PAD_BUTTON_CIRCLE) showMenu = false;
            if (pressedEdges & ORBIS_PAD_BUTTON_CROSS) {
                int sel = selectedRows[0];
                if (menuOption == 0 && sel < taskCount) {
                    int tid = tasks[sel].taskId;
                    if (strstr(tasks[sel].status, "Paused")) installer->ResumeTask(tid);
                    else installer->PauseTask(tid);
                    s_forceTelemetryRefresh = true;
                } else if (menuOption == 1 && sel < taskCount) {
                    int tid = tasks[sel].taskId;
                    installer->StopTask(tid);
                    ShowNotification(Loc(STR_TASK_STOPPED));
                    s_forceTelemetryRefresh = true;
                } else if (menuOption == 2 && sel < taskCount) {
                    int tid = tasks[sel].taskId;
                    const char* st = tasks[sel].status;
                    if (strstr(st, "Downloading") || strstr(st, "Installing") || strstr(st, "Paused") || strstr(st, "Preparing")) {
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
                    s_forceTelemetryRefresh = true;
                } else if (menuOption == 3) {
                    int removed = installer->ClearFinishedTasks();
                    char cm[96];
                    snprintf(cm, sizeof(cm), "%s: %d", Loc(STR_MENU_CLEAR_FINISHED), removed);
                    ShowNotification(cm);
                    s_forceTelemetryRefresh = true;
                }
                showMenu = false;
            }
        } else {
            if (pressedEdges & ORBIS_PAD_BUTTON_L2) {
                activeTab = (activeTab + 2) % 3;
                if (activeTab == 1) StartUsbScan(false);
                else if (activeTab == 2) StartCatalogFetch();
            } else if (pressedEdges & ORBIS_PAD_BUTTON_R2) {
                activeTab = (activeTab + 1) % 3;
                if (activeTab == 1) StartUsbScan(false);
                else if (activeTab == 2) StartCatalogFetch();
            }

            if (pressedEdges & ORBIS_PAD_BUTTON_DOWN) {
                selectedRows[activeTab]++;
                holdCounter = 0;
            } else if (heldNow & ORBIS_PAD_BUTTON_DOWN) {
                if (++holdCounter > 18) { selectedRows[activeTab]++; holdCounter = 12; }
            } else if (pressedEdges & ORBIS_PAD_BUTTON_UP) {
                selectedRows[activeTab]--;
                holdCounter = 0;
            } else if (heldNow & ORBIS_PAD_BUTTON_UP) {
                if (++holdCounter > 18) { selectedRows[activeTab]--; holdCounter = 12; }
            } else {
                holdCounter = 0;
            }

            if (pressedEdges & ORBIS_PAD_BUTTON_L1) selectedRows[activeTab] -= rowsPerPage;
            if (pressedEdges & ORBIS_PAD_BUTTON_R1) selectedRows[activeTab] += rowsPerPage;

            if (pressedEdges & ORBIS_PAD_BUTTON_CROSS) {
                if (activeTab == 0 && taskCount > 0) {
                    showMenu = true;
                    menuOption = 0;
                } else if (activeTab == 1 && usbCount > 0 && selectedRows[1] < usbCount) {
                    LocalInstallJob* job = (LocalInstallJob*)malloc(sizeof(LocalInstallJob));
                    if (job) {
                        job->installer = installer;
                        strncpy(job->path, usbPkgs[selectedRows[1]].path, sizeof(job->path) - 1);
                        job->path[sizeof(job->path) - 1] = '\0';
                        strncpy(job->name, usbPkgs[selectedRows[1]].name, sizeof(job->name) - 1);
                        job->name[sizeof(job->name) - 1] = '\0';
                        pthread_t th;
                        pthread_attr_t attr;
                        pthread_attr_init(&attr);
                        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
                        pthread_attr_setstacksize(&attr, 256 * 1024);
                        if (pthread_create(&th, &attr, UsbInstallThread, job) == 0) {
                            char nm[192];
                            snprintf(nm, sizeof(nm), "%s: %s", Loc(STR_INSTALLING), job->name);
                            ShowNotification(nm);
                            activeTab = 0;
                        } else {
                            free(job);
                        }
                        pthread_attr_destroy(&attr);
                    }
                } else if (activeTab == 2 && catCount > 0 && selectedRows[2] < catCount) {
                    if (catalogSnap[selectedRows[2]].url[0] != '\0') {
                        CatalogInstallJob* job = (CatalogInstallJob*)malloc(sizeof(CatalogInstallJob));
                        if (job) {
                            job->installer = installer;
                            strncpy(job->url, catalogSnap[selectedRows[2]].url, sizeof(job->url) - 1);
                            job->url[sizeof(job->url) - 1] = '\0';
                            strncpy(job->title, catalogSnap[selectedRows[2]].title, sizeof(job->title) - 1);
                            job->title[sizeof(job->title) - 1] = '\0';
                            job->size = catalogSnap[selectedRows[2]].size;
                            pthread_t th;
                            pthread_attr_t attr;
                            pthread_attr_init(&attr);
                            pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
                            pthread_attr_setstacksize(&attr, 256 * 1024);
                            if (pthread_create(&th, &attr, CatalogInstallThread, job) == 0) {
                                char nm[192];
                                snprintf(nm, sizeof(nm), "%s: %s", Loc(STR_PREPARING), job->title);
                                ShowNotification(nm);
                                activeTab = 0;
                            } else {
                                free(job);
                            }
                            pthread_attr_destroy(&attr);
                        }
                    }
                }
            }

            if (pressedEdges & ORBIS_PAD_BUTTON_SQUARE) {
                if (activeTab == 0 && taskCount > 0 && selectedRows[0] < taskCount) {
                    showFullscreenIcon = true;
                } else if (activeTab == 1) {
                    StartUsbScan(true);
                } else if (activeTab == 2) {
                    StartCatalogFetch();
                }
            }

            if (pressedEdges & ORBIS_PAD_BUTTON_TRIANGLE) {
                Localization_CycleLanguage();
                char lm[128];
                snprintf(lm, sizeof(lm), "%s: %s", Loc(STR_LANG_NAME), Localization_GetLanguageCode());
                ShowNotification(lm);
            }
        }

        if (taskCount > lastTaskCount) {
            selectedRows[0] = taskCount - 1;
        }
        lastTaskCount = taskCount;

        for (int t = 0; t < 3; t++) {
            int cnt = (t == 0) ? taskCount : ((t == 1) ? usbCount : catCount);
            if (cnt == 0) selectedRows[t] = 0;
            else if (selectedRows[t] < 0) selectedRows[t] = 0;
            else if (selectedRows[t] >= cnt) selectedRows[t] = cnt - 1;
            if (selectedRows[t] < scrollOffsets[t]) scrollOffsets[t] = selectedRows[t];
            if (selectedRows[t] >= scrollOffsets[t] + rowsPerPage) scrollOffsets[t] = selectedRows[t] - rowsPerPage + 1;
            if (scrollOffsets[t] < 0) scrollOffsets[t] = 0;
        }

        if (hasGraphics) {
            UiRenderState uiState;
            uiState.bgCache = bgCache;
            uiState.tasks = tasks;
            uiState.taskCount = taskCount;
            uiState.usbPkgs = usbPkgs;
            uiState.usbCount = usbCount;
            uiState.usbScanning = usbScanning;
            uiState.catalogItems = catalogSnap;
            uiState.catalogCount = catCount;
            uiState.catFetching = catFetching;
            uiState.catConnected = catConnected;
            uiState.catStatus = catStatus;
            uiState.userStorage = &userStorage;
            uiState.volumes = allVolumes;
            uiState.volumeCount = volumeCount;
            uiState.cpuTempC = cpuTempC;
            uiState.socTempC = socTempC;
            uiState.ipAddr = ipAddr;
            uiState.primaryPort = PORT;
            uiState.serverRunning = s_serverRunning;
            uiState.activeTab = activeTab;
            uiState.selectedRows = selectedRows;
            uiState.scrollOffsets = scrollOffsets;
            uiState.rowsPerPage = rowsPerPage;
            uiState.showMenu = showMenu;
            uiState.menuOption = menuOption;
            uiState.menuCount = menuCount;
            uiState.showFullscreenIcon = showFullscreenIcon;

            UiRenderer_RenderFrame(scene, &uiFonts, &uiTheme, &uiState, iconCache);

            scene->SubmitFlip(frameID);
            scene->FrameWait(frameID);
            frameID++;
        } else {
            Thread_Sleep(16);
        }
    }

    s_serverRunning = false;
    s_forceTelemetryRefresh = true;
    WebServer_Stop();
    if (telemetryThreadId >= 0) Thread_Join(telemetryThreadId);
    if (serverThreadId >= 0) Thread_Join(serverThreadId);
    if (workerThreadId >= 0) Thread_Join(workerThreadId);
    // Wait for any detached USB/Catalog install threads before deleting installer (prevents UAF)
    for (int w = 0; w < 250; w++) {
        pthread_mutex_lock(&s_bgJobMutex);
        int rem = s_activeBgJobs;
        pthread_mutex_unlock(&s_bgJobMutex);
        if (rem <= 0) break;
        Thread_Sleep(20);
    }
    HttpHelper_Term();
    for (auto& kv : iconCache) { if (kv.second) delete kv.second; }
    if (bgCache) free(bgCache);
    delete[] catalogSnap;
    delete[] s_catalogItems;
    s_catalogItems = NULL;
    delete[] usbPkgs;
    delete[] s_usbItems;
    s_usbItems = NULL;
    delete[] tasks;
    delete[] s_snapTasks;
    s_snapTasks = NULL;
    delete fontHeader; delete fontBold; delete fontRegular; delete fontSmall;
    delete scene;
    s_globalInstaller = NULL;
    delete installer;
    return 0;
}
