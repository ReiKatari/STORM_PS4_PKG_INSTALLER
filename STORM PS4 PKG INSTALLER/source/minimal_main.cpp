// STORM PS4 PKG INSTALLER - STORM PRISM (5.0.0) Native 1080p 60 FPS UI, 13 Themes, 13 Accents, Live Temps, USB Browser, PC Catalog
#include "../include/Graphics.h"
#include "../include/UiRenderer.h"
#include "../include/Installer.h"
#include "../include/WebServer.h"
#include "../include/ThreadHelper.h"
#include "../include/HttpHelper.h"
#include "../include/Localization.h"
#include "../include/SystemInfo.h"
#include "../include/Common.h"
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
#include <dlfcn.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <map>

struct alignas(8) StormSysServiceEvent {
    int32_t eventType;
    uint8_t data[508];
};

typedef int32_t (*sceSystemServiceHideSplashScreen_t)(void);
typedef int32_t (*sceSystemServiceReceiveEvent_t)(StormSysServiceEvent* event);

static void* ResolveSystemServiceSym(const char* name) {
    void* sym = dlsym(RTLD_DEFAULT, name);
    if (sym) return sym;
    int mod = sceKernelLoadStartModule("/system/common/lib/libSceSystemService.sprx", 0, NULL, 0, NULL, NULL);
    if (mod >= 0) {
        sceKernelDlsym(mod, name, &sym);
    }
    return sym;
}

static int HidePs4SplashScreen() {
    sceSystemServiceHideSplashScreen_t fn =
        (sceSystemServiceHideSplashScreen_t)ResolveSystemServiceSym("sceSystemServiceHideSplashScreen");
    if (!fn) {
        Log("Splash: sceSystemServiceHideSplashScreen symbol not found");
        return -1;
    }
    int rc = fn();
    Log("Splash: sceSystemServiceHideSplashScreen() = 0x%08X", rc);
    return rc;
}

static int OpenDualShockPad(int32_t fallbackUserId) {
    int32_t fgUser = -1;
    int32_t padUserId = (sceUserServiceGetForegroundUser(&fgUser) >= 0 && fgUser > 0) ? fgUser : fallbackUserId;
    int h = scePadOpen(padUserId, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    if (h < 0 && padUserId != fallbackUserId) h = scePadOpen(fallbackUserId, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    if (h < 0) h = scePadGetHandle(padUserId, ORBIS_PAD_PORT_TYPE_STANDARD, 0);
    if (h < 0) h = scePadOpen(0xFF, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    if (h < 0) h = scePadOpen(0xFE, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    return h;
}

#ifndef ORBIS_PAD_BUTTON_L3
#define ORBIS_PAD_BUTTON_L3 0x00000002u
#endif
#ifndef ORBIS_PAD_BUTTON_R3
#define ORBIS_PAD_BUTTON_R3 0x00000004u
#endif
#ifndef ORBIS_PAD_BUTTON_OPTIONS
#define ORBIS_PAD_BUTTON_OPTIONS 0x00000008u
#endif

#define PORT 12813
#define DEFAULT_SENDER_PORT 8899
#define MAX_USB_PKGS 256
#define MAX_CATALOG_ITEMS 256

static int logFd = -1;
static pthread_mutex_t s_logMutex = PTHREAD_MUTEX_INITIALIZER;

void LogInit() {
    pthread_mutex_lock(&s_logMutex);
    if (logFd < 0) {
        logFd = open("/data/sppi_main.log", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    }
    pthread_mutex_unlock(&s_logMutex);
}

extern "C" void Log(const char* fmt, ...) {
    char buf[520];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(buf, sizeof(buf) - 2, fmt, args);
    va_end(args);
    if (n < 0) return;
    size_t len = (size_t)n;
    if (len >= sizeof(buf) - 2) len = sizeof(buf) - 3;
    buf[len++] = '\n';
    buf[len] = '\0';
    pthread_mutex_lock(&s_logMutex);
    if (logFd >= 0) {
        ssize_t written = write(logFd, buf, len);
        (void)written;
    }
    pthread_mutex_unlock(&s_logMutex);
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

static volatile bool s_serverRunning = false;
static volatile bool s_daemonAttached = false;
static volatile bool s_appSuspended = false;
static volatile bool s_forceTelemetryRefresh = true;
static volatile bool s_forceIpRefresh = false;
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
        bool refreshIp = (tick % 20 == 0) || s_forceIpRefresh;
        s_forceTelemetryRefresh = false;
        s_forceIpRefresh = false;

        int tCount = 0;
        if (s_globalInstaller && s_globalInstaller->IsInitialized()) {
            // Poll BGFT task progress BEFORE pruning removed records so completed tasks stay visible
            tCount = s_globalInstaller->GetTasks(localTasks, MAX_TASKS);
            if (s_daemonAttached && !s_appSuspended && (tick % 8 == 0)) {
                s_globalInstaller->ReloadPersistedTasks();
                tCount = s_globalInstaller->GetTasks(localTasks, MAX_TASKS);
            }
        }

        StorageInfo localVols[MAX_STORAGE_VOLUMES];
        StorageInfo localUser;
        int localVolCount = 0;
        int localCpu = -1, localSoc = -1;
        bool gotSys = false;

        if (refreshSys && !s_appSuspended) {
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
        bool ipUpdated = false;
        if (refreshIp) {
            OrbisNetCtlInfo ninfo;
            memset(&ninfo, 0, sizeof(ninfo));
            if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &ninfo) >= 0 && ninfo.ip_address[0] != '\0') {
                strncpy(newIp, ninfo.ip_address, sizeof(newIp) - 1);
                newIp[sizeof(newIp) - 1] = '\0';
            } else {
                strcpy(newIp, "0.0.0.0");
            }
            ipUpdated = true;
            WebServer_SetLocalIp(newIp);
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
        if (ipUpdated) {
            strncpy(s_snapIpAddr, newIp, sizeof(s_snapIpAddr) - 1);
            s_snapIpAddr[sizeof(s_snapIpAddr) - 1] = '\0';
        }
        pthread_mutex_unlock(&s_uiStateMutex);

        tick++;
        for (int s = 0; s < 5 && s_serverRunning && !s_forceTelemetryRefresh && !s_forceIpRefresh; s++) {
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

static void ScanUsbDir(const char* dirPath, UsbPkgEntry* out, int* count, int maxCount, int depth, int* visitedTotal) {
    if (!dirPath || *count >= maxCount || depth > 4 || (visitedTotal && *visitedTotal >= 2048)) return;
    DIR* d = opendir(dirPath);
    if (!d) return;
    struct dirent* e;
    int visited = 0;
    while ((e = readdir(d)) != NULL && *count < maxCount && visited < 1024 && (!visitedTotal || *visitedTotal < 2048)) {
        visited++;
        if (visitedTotal) (*visitedTotal)++;
        if (e->d_name[0] == '.') continue;
        char fullPath[512];
        int pn = snprintf(fullPath, sizeof(fullPath), "%s/%s", dirPath, e->d_name);
        if (pn <= 0 || pn >= (int)sizeof(fullPath)) continue;
        struct stat st;
        if (stat(fullPath, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 4) ScanUsbDir(fullPath, out, count, maxCount, depth + 1, visitedTotal);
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
        int visitedTotal = 0;
        ScanUsbDir("/mnt/usb0", tmp, &count, MAX_USB_PKGS, 0, &visitedTotal);
        ScanUsbDir("/mnt/usb1", tmp, &count, MAX_USB_PKGS, 0, &visitedTotal);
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
        Storm_ShowNotification(um);
    }
    BgJobLeave();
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

    BgJobEnter();
    pthread_t th;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&attr, 256 * 1024);
    if (pthread_create(&th, &attr, UsbScanThread, notifyWhenDone ? (void*)1 : NULL) != 0) {
        BgJobLeave();
        pthread_mutex_lock(&s_usbMutex);
        s_usbScanning = false;
        pthread_mutex_unlock(&s_usbMutex);
    }
    pthread_attr_destroy(&attr);
}

// Quote-aware C JSON field extractors for PC SENDER /api/catalog
static const char* CatFindKeyValue(const char* obj, const char* key) {
    if (!obj || !key) return NULL;
    size_t keyLen = strlen(key);
    const char* p = obj;
    while (*p) {
        if (*p == '"') {
            p++;
            const char* start = p;
            while (*p && *p != '"') {
                if (*p == '\\' && p[1] != '\0') p += 2;
                else p++;
            }
            size_t len = (size_t)(p - start);
            if (*p == '"') p++;
            const char* after = p;
            while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
            if (*after == ':' && len == keyLen && strncmp(start, key, keyLen) == 0) {
                after++;
                while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
                return after;
            }
            continue;
        }
        p++;
    }
    return NULL;
}

static bool CatExtractString(const char* obj, const char* key, char* out, size_t outSize) {
    if (!obj || !key || !out || outSize < 2) return false;
    out[0] = '\0';
    const char* p = CatFindKeyValue(obj, key);
    if (!p || *p != '"') return false;
    p++;
    size_t o = 0;
    while (*p && *p != '"' && o + 1 < outSize) {
        if (*p == '\\' && p[1] == '/') { out[o++] = '/'; p += 2; }
        else if (*p == '\\' && p[1] == '"') { out[o++] = '"'; p += 2; }
        else if (*p == '\\' && p[1] == '\\') { out[o++] = '\\'; p += 2; }
        else if (*p == '\\' && p[1] == 'n') { out[o++] = ' '; p += 2; }
        else if (*p == '\\' && p[1] == 'r') { p += 2; }
        else if (*p == '\\' && p[1] == 't') { out[o++] = ' '; p += 2; }
        else if (*p == '\\' && p[1] != '\0') { out[o++] = p[1]; p += 2; }
        else { out[o++] = *p++; }
    }
    out[o] = '\0';
    return o > 0;
}

static uint64_t CatExtractUInt64(const char* obj, const char* key) {
    const char* p = CatFindKeyValue(obj, key);
    if (!p) return 0;
    if (*p == '"') p++;
    if (*p < '0' || *p > '9') return 0;
    return strtoull(p, NULL, 10);
}

static int ParseCatalogJson(const char* json, CatalogEntry* out, int maxCount) {
    if (!json || !out || maxCount <= 0) return 0;
    const char* arr = strchr(json, '[');
    if (!arr) return 0;
    const char* p = arr + 1;
    int count = 0;

    char* objBuf = (char*)malloc(8192);
    if (!objBuf) return 0;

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
        if (objLen > 2 && objLen < 8192) {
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
    free(objBuf);
    return count;
}

static pthread_mutex_t s_catalogMutex = PTHREAD_MUTEX_INITIALIZER;
static CatalogEntry* s_catalogItems = NULL;
static int s_catalogCount = 0;
static bool s_catalogFetching = false;
static bool s_catalogConnected = false;
static char s_catalogStatus[128] = {0};

static bool LoadSenderFromIniOrDaemon(char* outIp, size_t ipSize, int* outPort) {
    if (!outIp || ipSize == 0) return false;
    outIp[0] = '\0';
    if (outPort) *outPort = 0;
    if (WebServer_GetLastSender(outIp, ipSize, outPort) && outIp[0]) {
        return true;
    }
    if (s_daemonAttached) {
        char statusBuf[2048];
        char statusUrl[96];
        snprintf(statusUrl, sizeof(statusUrl), "http://127.0.0.1:%d/api/status", PORT);
        int got = HttpHelper_GetText(statusUrl, statusBuf, sizeof(statusBuf));
        if (got > 0) {
            char ipVal[32] = {0};
            if (CatExtractString(statusBuf, "lastSenderIp", ipVal, sizeof(ipVal)) && ipVal[0]) {
                strncpy(outIp, ipVal, ipSize - 1);
                outIp[ipSize - 1] = '\0';
                if (outPort) {
                    const char* pk = strstr(statusBuf, "\"lastSenderPort\"");
                    if (pk) {
                        pk = strchr(pk, ':');
                        if (pk) *outPort = atoi(pk + 1);
                    }
                }
                return true;
            }
        }
    }
    FILE* sf = fopen("/data/sppi_sender.ini", "r");
    if (sf) {
        char line[128];
        char ipVal[32] = {0};
        int portVal = 0;
        while (fgets(line, sizeof(line), sf)) {
            if (strncmp(line, "ip=", 3) == 0) {
                char* v = line + 3;
                size_t l = strlen(v);
                while (l > 0 && (v[l - 1] == '\r' || v[l - 1] == '\n' || v[l - 1] == ' ')) v[--l] = '\0';
                if (l > 0 && strcmp(v, "0.0.0.0") != 0 && strcmp(v, "127.0.0.1") != 0) {
                    strncpy(ipVal, v, sizeof(ipVal) - 1);
                }
            } else if (strncmp(line, "port=", 5) == 0) {
                int p = atoi(line + 5);
                if (p > 0 && p <= 65535) portVal = p;
            }
        }
        fclose(sf);
        if (ipVal[0]) {
            strncpy(outIp, ipVal, ipSize - 1);
            outIp[ipSize - 1] = '\0';
            if (outPort) *outPort = portVal;
            return true;
        }
    }
    return false;
}

static int PostLocalDaemonInstall(const char* url, const char* title, uint64_t size) {
    char escUrl[2200];
    char escTitle[256];
    Storm_JsonEscape(url, escUrl, sizeof(escUrl));
    Storm_JsonEscape(title, escTitle, sizeof(escTitle));
    char body[2600];
    int blen = snprintf(body, sizeof(body),
                        "{\"url\":\"%s\",\"title\":\"%s\",\"size\":%llu}",
                        escUrl, escTitle, (unsigned long long)size);
    if (blen <= 0 || blen >= (int)sizeof(body)) return -1;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return -2;
#ifdef SO_NOSIGPIPE
    int nosig = 1;
    setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, &nosig, sizeof(nosig));
#endif
    struct timeval tv;
    tv.tv_sec = 4;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        close(sock);
        return -3;
    }

    char req[3072];
    int rlen = snprintf(req, sizeof(req),
                        "POST /api/install HTTP/1.1\r\n"
                        "Host: 127.0.0.1:%d\r\n"
                        "Content-Type: application/json\r\n"
                        "Content-Length: %d\r\n"
                        "Connection: close\r\n\r\n%s",
                        PORT, blen, body);
    if (rlen <= 0 || rlen >= (int)sizeof(req)) {
        close(sock);
        return -1;
    }
#ifndef MSG_NOSIGNAL
    int sendFlags = 0;
#else
    int sendFlags = MSG_NOSIGNAL;
#endif
    int sent = 0;
    while (sent < rlen) {
        ssize_t n = send(sock, req + sent, (size_t)(rlen - sent), sendFlags);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { close(sock); return -4; }
        sent += (int)n;
    }
    char resp[1024];
    int got = 0;
    while (got < (int)sizeof(resp) - 1) {
        ssize_t n = recv(sock, resp + got, sizeof(resp) - 1 - (size_t)got, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        got += (int)n;
    }
    resp[got] = '\0';
    close(sock);
    bool status200 = (strncmp(resp, "HTTP/1.0 200", 12) == 0 || strncmp(resp, "HTTP/1.1 200", 12) == 0) &&
                     (resp[12] == ' ' || resp[12] == '\r' || resp[12] == '\n');
    if (!status200) return -5;
    const char* succVal = CatFindKeyValue(resp, "success");
    if (succVal && strncasecmp(succVal, "false", 5) == 0) return -5;
    const char* tkVal = CatFindKeyValue(resp, "task_id");
    if (tkVal) {
        int tid = atoi(tkVal);
        if (tid >= 0) return tid;
    }
    if (succVal && strncasecmp(succVal, "true", 4) == 0) return 0;
    return -5;
}

static void* CatalogFetchThread(void* arg) {
    (void)arg;
    char senderIp[32] = {0};
    int senderPort = 0;
    bool hasSender = LoadSenderFromIniOrDaemon(senderIp, sizeof(senderIp), &senderPort);
    if (!hasSender) {
        pthread_mutex_lock(&s_catalogMutex);
        s_catalogConnected = false;
        s_catalogCount = 0;
        s_catalogStatus[0] = '\0';
        s_catalogFetching = false;
        pthread_mutex_unlock(&s_catalogMutex);
        BgJobLeave();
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
        BgJobLeave();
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
    BgJobLeave();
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

    BgJobEnter();
    pthread_t th;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&attr, 256 * 1024);
    if (pthread_create(&th, &attr, CatalogFetchThread, NULL) != 0) {
        BgJobLeave();
        pthread_mutex_lock(&s_catalogMutex);
        s_catalogFetching = false;
        pthread_mutex_unlock(&s_catalogMutex);
    }
    pthread_attr_destroy(&attr);
}

struct LocalInstallJob {
    Installer* installer;
    char path[512];
    char name[128];
};

static void* UsbInstallThread(void* arg) {
    LocalInstallJob* job = (LocalInstallJob*)arg;
    int res = job->installer->InstallLocalPkg(job->path);
    s_forceTelemetryRefresh = true;
    char msg[192];
    if (res >= 0) snprintf(msg, sizeof(msg), "%s: %s", Loc(STR_COMPLETED), job->name);
    else snprintf(msg, sizeof(msg), "%s (0x%X): %s", Loc(STR_ERROR), (unsigned int)res, job->name);
    Storm_ShowNotification(msg);
    free(job);
    BgJobLeave();
    return NULL;
}

struct CatalogInstallJob {
    Installer* installer;
    char url[2048];
    char title[128];
    uint64_t size;
};

static void* CatalogInstallThread(void* arg) {
    CatalogInstallJob* job = (CatalogInstallJob*)arg;
    int res = s_daemonAttached
        ? PostLocalDaemonInstall(job->url, job->title, job->size)
        : job->installer->Install(job->url, job->title, job->size);
    s_forceTelemetryRefresh = true;
    char msg[192];
    if (res >= 0) snprintf(msg, sizeof(msg), "#%d %s", res, job->title);
    else snprintf(msg, sizeof(msg), "%s (0x%X): %s", Loc(STR_ERROR), (unsigned int)res, job->title);
    Storm_ShowNotification(msg);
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
    Log("=== STORM PS4 PKG INSTALLER " APP_VERSION " ===");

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

    // 2. Auto-detect Orbis OS language + load saved STORM PRISM appearance (theme/accent)
    Localization_Init();
    int themeIdx = 0;
    int accentIdx = 0;
    Localization_GetSavedAppearance(&themeIdx, &accentIdx);
    UiTheme uiTheme = UiRenderer_GetTheme(themeIdx, accentIdx);

    // 3. Init Network pool BEFORE HttpHelper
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

    // Probe local PRX background daemon BEFORE Installer::Init() so Monitor Mode never writes/unlinks /data/sppi_tasks.dat
    bool daemonAttached = WebServer_ProbeLocalDaemon(PORT);
    s_daemonAttached = daemonAttached;

    // 4. Init Installer BEFORE Graphics
    Installer* installer = new Installer();
    if (installer && daemonAttached) {
        installer->SetMonitorMode(true);
    }
    bool hasInstaller = installer && installer->Init();
    s_globalInstaller = installer;
    Log("Installer: %s", hasInstaller ? "OK" : "FAIL");

    // 5. Init SystemInfo
    SystemInfo_Init();

    // 6. Init Scene2D Graphics (32 MB with 20 MB & Onion fallback - never fails OOM on FW 12.52!)
    // Defer Unicode fallback fonts until AFTER Frame 0 flips & splash screen hides.
    Graphics_EnableFallbackFonts(false);
    Scene2D* scene = new Scene2D(FRAME_WIDTH, FRAME_HEIGHT, 4);
    bool hasGraphics = scene->Init(0x2000000, 2);
    int gfxErr = scene->GetLastError();
    Log("Graphics: %s (err=0x%08X)", hasGraphics ? "OK" : "FAIL", gfxErr);
    WebServer_SetDiagState(hasGraphics, gfxErr, false, 0, 0);

    // 7. Allocate shared UI snapshots before starting background threads
    s_snapTasks = new InstallTask[MAX_TASKS];
    s_usbItems = new UsbPkgEntry[MAX_USB_PKGS];
    s_catalogItems = new CatalogEntry[MAX_CATALOG_ITEMS];

    InstallTask* tasks = new InstallTask[MAX_TASKS];
    UsbPkgEntry* usbPkgs = new UsbPkgEntry[MAX_USB_PKGS];
    CatalogEntry* catalogSnap = new CatalogEntry[MAX_CATALOG_ITEMS];

    // 8. If no PRX background daemon attached, start 3 HTTP ports (12813, 12800, 12801) + UDP beacon (12814)
    bool hasServer = false;
    int serverThreadId = -1;
    int workerThreadId = -1;

    if (daemonAttached) {
        Log("Attached to active storm_bg_daemon.prx on port %d (Monitor Mode read-only)", PORT);
        WebServer_SetLocalIp(ipAddr);
    } else {
        WebServer_SetInstaller(installer);
        int serverRet = WebServer_Start(PORT, 12800, 12801);
        hasServer = (serverRet == 0);
    }

    s_serverRunning = true;
    int telemetryThreadId = Thread_Create(TelemetryThread, NULL, "Telemetry");
    if (hasServer && !daemonAttached) {
        serverThreadId = Thread_Create(WebServerThread, NULL, "WebServer");
        workerThreadId = Thread_Create(InstallWorkerThread, NULL, "InstallWorker");
    }

    // Async initial USB scan (never blocks startup!)
    StartUsbScan(false);

    // 9. Single clean startup notification
    char startupMsg[160];
    if (daemonAttached) {
        snprintf(startupMsg, sizeof(startupMsg), "STORM PKG " APP_VERSION " - %s:%d (Daemon) [%s]",
                 ipAddr, PORT, Localization_GetLanguageCode());
    } else {
        snprintf(startupMsg, sizeof(startupMsg), "STORM PKG " APP_VERSION " - %s:%d/%d/%d [%s]",
                 ipAddr, PORT, WebServer_GetRpiPort(), WebServer_GetPkgFlowPort(), Localization_GetLanguageCode());
    }
    Storm_ShowNotification(startupMsg);

    // 10. Init DualShock 4 pad & PS4 SystemService lifecycle event receiver
    int32_t userId = installer->GetUserId();
    scePadInit();
    int padHandle = OpenDualShockPad(userId);
    sceSystemServiceReceiveEvent_t fnReceiveEvent =
        (sceSystemServiceReceiveEvent_t)ResolveSystemServiceSym("sceSystemServiceReceiveEvent");
    Log("Lifecycle: sceSystemServiceReceiveEvent = %p", (void*)fnReceiveEvent);

    // 11. Load source background PNG & pre-bake for active STORM PRISM theme (kept for instant L3 theme switches)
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
                    if ((ssize_t)sceKernelRead(fd, buf, (size_t)fileSize) == (ssize_t)fileSize) {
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
    uint32_t* bgCache = UiRenderer_BuildPrebakedBackground(bgPng, &uiTheme);

    // 12. Load cached TrueType fonts (Century Gothic with Cyrillic + synthesized DS4 glyphs + RTL Arabic/Urdu shaping)
    Font* fontHeader = new Font(century_gothic_ttf, century_gothic_ttf_len, 32, true);
    Font* fontBold = new Font(century_gothic_ttf, century_gothic_ttf_len, 22, true);
    Font* fontRegular = new Font(century_gothic_ttf, century_gothic_ttf_len, 20, false);
    Font* fontSmall = new Font(century_gothic_ttf, century_gothic_ttf_len, 18, false);

    UiFonts uiFonts = { fontHeader, fontBold, fontRegular, fontSmall };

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
    bool splashHidden = false;
    int splashRet = 0;
    int activeTab = 0; // 0 = Queue, 1 = USB PKGs, 2 = PC Catalog
    int selectedRows[3] = {0, 0, 0};
    int scrollOffsets[3] = {0, 0, 0};
    const int rowsPerPage = 7;
    bool showMenu = false;
    int menuOption = 0;
    const int menuCount = 5;
    bool showFullscreenIcon = false;

    uint32_t lastBtns = 0;
    uint64_t repeatNextUs = 0;
    uint32_t repeatBtn = 0;
    uint64_t lastUiActivityUs = sceKernelGetProcessTime();
    int lastTaskCount = 0;
    int padRetryTick = 0;
    int padFailStreak = 0;
    OrbisPadData padBuf[64];

    // If graphics failed to initialize, still explicitly hide splash so PS4 never hangs invisibly
    if (!hasGraphics) {
        splashRet = HidePs4SplashScreen();
        splashHidden = true;
        WebServer_SetDiagState(false, gfxErr, false, 0, splashRet);
    }

    while (s_serverRunning) {
        // Poll up to 8 PS4 SystemService lifecycle events per frame (ON_RESUME / ON_PAUSE / APP_STOP)
        for (int evIdx = 0; evIdx < 8 && fnReceiveEvent; evIdx++) {
            StormSysServiceEvent sysEv;
            memset(&sysEv, 0, sizeof(sysEv));
            if (fnReceiveEvent(&sysEv) != 0) break;
            if (sysEv.eventType == 0x10000001) { // ON_RESUME
                s_appSuspended = false;
                lastBtns = 0;
                padFailStreak = 0;
                s_forceTelemetryRefresh = true;
                s_forceIpRefresh = true;
                if (padHandle < 0) {
                    padHandle = OpenDualShockPad(userId);
                }
                Log("Lifecycle: ON_RESUME (0x10000001)");
            } else if (sysEv.eventType == 0x10000004) { // ON_PAUSE
                s_appSuspended = true;
                lastBtns = 0;
                Log("Lifecycle: ON_PAUSE (0x10000004)");
            } else if (sysEv.eventType == 0x10000002) { // APP_STOP
                s_serverRunning = false;
                Log("Lifecycle: APP_STOP (0x10000002)");
                break;
            }
        }
        if (!s_serverRunning) break;
        if (s_appSuspended) {
            // Skip rendering/video flip/pad polling while suspended so PS4 never hangs on video flip
            // while SceBgft continues downloading natively in background Notifications
            Thread_Sleep(50);
            continue;
        }

        // Retry DualShock 4 handle if controller was powered on after app launch or disconnected
        if (padHandle < 0 && (++padRetryTick % 60) == 0) {
            padHandle = OpenDualShockPad(userId);
            padFailStreak = 0;
        }
        // === ZERO-DROP GAMEPAD INPUT ===
        uint32_t pressedEdges = 0;
        uint32_t heldNow = 0;
        int samples = (padHandle >= 0) ? scePadRead(padHandle, padBuf, 64) : -1;
        if (samples > 0) {
            padFailStreak = 0;
            for (int s = 0; s < samples; s++) {
                uint32_t b = padBuf[s].buttons;
                pressedEdges |= (b & ~lastBtns);
                lastBtns = b;
            }
            heldNow = lastBtns;
        } else if (padHandle >= 0) {
            OrbisPadData pd;
            int stRet = scePadReadState(padHandle, &pd);
            if (stRet == 0) {
                padFailStreak = 0;
                uint32_t b = pd.buttons;
                pressedEdges |= (b & ~lastBtns);
                lastBtns = b;
                heldNow = b;
            } else if (samples < 0 && stRet < 0) {
                if (++padFailStreak >= 60) {
                    scePadClose(padHandle);
                    padHandle = -1;
                    padFailStreak = 0;
                    lastBtns = 0;
                    Log("Pad: disconnected for 60 frames, resetting handle for auto-reconnect");
                }
            } else {
                padFailStreak = 0;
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
            UiRenderer_PruneIconFailCache(tasks, taskCount);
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
                    Storm_ShowNotification(Loc(STR_TASK_STOPPED));
                    s_forceTelemetryRefresh = true;
                } else if (menuOption == 2 && sel < taskCount) {
                    int tid = tasks[sel].taskId;
                    const char* st = tasks[sel].status;
                    if (strstr(st, "Downloading") || strstr(st, "Installing") || strstr(st, "Paused") || strstr(st, "Preparing")) {
                        installer->StopTask(tid);
                        Storm_ShowNotification(Loc(STR_TASK_STOPPED));
                    }
                    installer->UnregisterTask(tid);
                    Storm_ShowNotification(Loc(STR_TASK_REMOVED));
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
                    Storm_ShowNotification(cm);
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

            uint64_t nowInputUs = sceKernelGetProcessTime();
            if (pressedEdges & ORBIS_PAD_BUTTON_DOWN) {
                selectedRows[activeTab]++;
                repeatBtn = ORBIS_PAD_BUTTON_DOWN;
                repeatNextUs = nowInputUs + 320000ULL;
            } else if (pressedEdges & ORBIS_PAD_BUTTON_UP) {
                selectedRows[activeTab]--;
                repeatBtn = ORBIS_PAD_BUTTON_UP;
                repeatNextUs = nowInputUs + 320000ULL;
            } else if ((heldNow & repeatBtn) && repeatBtn != 0 && nowInputUs >= repeatNextUs) {
                if (repeatBtn == ORBIS_PAD_BUTTON_DOWN) selectedRows[activeTab]++;
                else if (repeatBtn == ORBIS_PAD_BUTTON_UP) selectedRows[activeTab]--;
                repeatNextUs = nowInputUs + 90000ULL;
            } else if (!(heldNow & (ORBIS_PAD_BUTTON_DOWN | ORBIS_PAD_BUTTON_UP))) {
                repeatBtn = 0;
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
                        BgJobEnter();
                        pthread_t th;
                        pthread_attr_t attr;
                        pthread_attr_init(&attr);
                        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
                        pthread_attr_setstacksize(&attr, 256 * 1024);
                        if (pthread_create(&th, &attr, UsbInstallThread, job) == 0) {
                            char nm[192];
                            snprintf(nm, sizeof(nm), "%s: %s", Loc(STR_INSTALLING), usbPkgs[selectedRows[1]].name);
                            Storm_ShowNotification(nm);
                            activeTab = 0;
                        } else {
                            BgJobLeave();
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
                            BgJobEnter();
                            pthread_t th;
                            pthread_attr_t attr;
                            pthread_attr_init(&attr);
                            pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
                            pthread_attr_setstacksize(&attr, 256 * 1024);
                            if (pthread_create(&th, &attr, CatalogInstallThread, job) == 0) {
                                char nm[192];
                                snprintf(nm, sizeof(nm), "%s: %s", Loc(STR_PREPARING), catalogSnap[selectedRows[2]].title);
                                Storm_ShowNotification(nm);
                                activeTab = 0;
                            } else {
                                BgJobLeave();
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
                Storm_ShowNotification(lm);
            }

            // L3: Cycle 13 canonical STORM PRISM themes live & persist
            if (pressedEdges & ORBIS_PAD_BUTTON_L3) {
                themeIdx = (themeIdx + 1) % STORM_THEME_COUNT;
                uiTheme = UiRenderer_GetTheme(themeIdx, accentIdx);
                uint32_t* nextBg = UiRenderer_BuildPrebakedBackground(bgPng, &uiTheme);
                if (nextBg) {
                    if (bgCache) free(bgCache);
                    bgCache = nextBg;
                }
                Localization_SaveAppearance(themeIdx, accentIdx);
                char tm[128];
                snprintf(tm, sizeof(tm), "%s: %s", Loc(STR_THEME), uiTheme.name);
                Storm_ShowNotification(tm);
            }

            // R3: Cycle 13 canonical STORM PRISM accents live, rebuild studio glow bgCache & persist
            if (pressedEdges & ORBIS_PAD_BUTTON_R3) {
                accentIdx = (accentIdx + 1) % STORM_ACCENT_COUNT;
                uiTheme = UiRenderer_GetTheme(themeIdx, accentIdx);
                uint32_t* nextBg = UiRenderer_BuildPrebakedBackground(bgPng, &uiTheme);
                if (nextBg) {
                    if (bgCache) free(bgCache);
                    bgCache = nextBg;
                }
                Localization_SaveAppearance(themeIdx, accentIdx);
                char am[128];
                snprintf(am, sizeof(am), "%s: %s", Loc(STR_ACCENT), uiTheme.accentName);
                Storm_ShowNotification(am);
            }
        }

        // Guard selection auto-jump when task action modal is open
        if (taskCount > lastTaskCount && !showMenu) {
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
            int activeBgftCount = 0;
            for (int i = 0; i < taskCount; i++) {
                if (tasks[i].taskId >= 0 && tasks[i].taskId < 10000) {
                    const char* tst = tasks[i].status;
                    if (!strstr(tst, "Completed") && !strstr(tst, "Installed") &&
                        !strstr(tst, "Stopped") && !strstr(tst, "Err")) {
                        activeBgftCount++;
                    }
                }
            }
            char lastSenderIp[32] = {0};
            if (!WebServer_GetLastSender(lastSenderIp, sizeof(lastSenderIp), NULL)) {
                static uint64_t s_lastIniPollUs = 0;
                static char s_cachedIniIp[32] = {0};
                uint64_t nowPollUs = sceKernelGetProcessTime();
                if (nowPollUs - s_lastIniPollUs >= 3000000ULL) {
                    s_lastIniPollUs = nowPollUs;
                    s_cachedIniIp[0] = '\0';
                    FILE* sf = fopen("/data/sppi_sender.ini", "r");
                    if (sf) {
                        char ln[96];
                        while (fgets(ln, sizeof(ln), sf)) {
                            if (strncmp(ln, "ip=", 3) == 0) {
                                char* v = ln + 3;
                                size_t l = strlen(v);
                                while (l > 0 && (v[l - 1] == '\r' || v[l - 1] == '\n' || v[l - 1] == ' ')) v[--l] = '\0';
                                if (l > 0 && strcmp(v, "0.0.0.0") != 0 && strcmp(v, "127.0.0.1") != 0) {
                                    strncpy(s_cachedIniIp, v, sizeof(s_cachedIniIp) - 1);
                                }
                            }
                        }
                        fclose(sf);
                    }
                }
                strncpy(lastSenderIp, s_cachedIniIp, sizeof(lastSenderIp) - 1);
            }

            // Idle frame throttle: keep flipping on active input/transfers, throttle redraw after 2s idle
            uint64_t nowFrameUs = sceKernelGetProcessTime();
            bool hasMotionOrActivity = (pressedEdges != 0) || (activeBgftCount > 0) || usbScanning || catFetching || !splashHidden;
            if (hasMotionOrActivity) {
                lastUiActivityUs = nowFrameUs;
            }
            if (splashHidden && !hasMotionOrActivity && (nowFrameUs - lastUiActivityUs) > 2000000ULL && (frameID % 6) != 0) {
                frameID++;
                Thread_Sleep(16);
                continue;
            }

            UiRenderState uiState;
            memset(&uiState, 0, sizeof(uiState));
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
            uiState.serverRunning = WebServer_IsRunning();
            uiState.daemonAttached = s_daemonAttached;
            uiState.activeBgftCount = activeBgftCount;
            uiState.lastSenderIp = lastSenderIp;
            uiState.activeTab = activeTab;
            uiState.selectedRows = selectedRows;
            uiState.scrollOffsets = scrollOffsets;
            uiState.rowsPerPage = rowsPerPage;
            uiState.showMenu = showMenu;
            uiState.menuOption = menuOption;
            uiState.menuCount = menuCount;
            uiState.showFullscreenIcon = showFullscreenIcon;

            UiRenderer_RenderFrame(scene, &uiFonts, &uiTheme, &uiState, iconCache);

            bool flipped = scene->SubmitFlip(frameID);
            if (!splashHidden) {
                splashRet = HidePs4SplashScreen();
                splashHidden = true;
                Graphics_EnableFallbackFonts(true);
                WebServer_SetDiagState(true, scene->GetLastError(), flipped, (uint32_t)(frameID + 1), splashRet);
            } else if ((frameID % 60) == 0) {
                WebServer_SetDiagState(true, scene->GetLastError(), true, (uint32_t)(frameID + 1), splashRet);
            }
            scene->FrameWait(frameID);
            frameID++;
        } else {
            Thread_Sleep(16);
        }
    }

    // Strict ordered shutdown: join worker loops -> stop sockets -> drain detached HTTP & BG jobs -> release handles
    s_serverRunning = false;
    s_forceTelemetryRefresh = true;
    if (telemetryThreadId >= 0) Thread_Join(telemetryThreadId);
    if (serverThreadId >= 0) Thread_Join(serverThreadId);
    if (workerThreadId >= 0) Thread_Join(workerThreadId);
    WebServer_SetInstaller(NULL);
    WebServer_Stop();
    bool drained = WebServer_WaitForDrain(5000);
    int waitCycles = 0;
    while (true) {
        pthread_mutex_lock(&s_bgJobMutex);
        int rem = s_activeBgJobs;
        pthread_mutex_unlock(&s_bgJobMutex);
        if (rem <= 0) break;
        if ((++waitCycles % 250) == 0) {
            Log("Shutdown: waiting for %d active background job(s) to finish before freeing Installer", rem);
        }
        Thread_Sleep(20);
    }
    HttpHelper_Term();
    if (padHandle >= 0) {
        scePadClose(padHandle);
        padHandle = -1;
    }
    for (auto& kv : iconCache) { if (kv.second) delete kv.second; }
    iconCache.clear();
    if (bgCache) { free(bgCache); bgCache = NULL; }
    if (bgPng) { delete bgPng; bgPng = NULL; }
    delete[] catalogSnap;
    pthread_mutex_lock(&s_catalogMutex);
    delete[] s_catalogItems;
    s_catalogItems = NULL;
    pthread_mutex_unlock(&s_catalogMutex);
    delete[] usbPkgs;
    pthread_mutex_lock(&s_usbMutex);
    delete[] s_usbItems;
    s_usbItems = NULL;
    pthread_mutex_unlock(&s_usbMutex);
    delete[] tasks;
    pthread_mutex_lock(&s_uiStateMutex);
    delete[] s_snapTasks;
    s_snapTasks = NULL;
    pthread_mutex_unlock(&s_uiStateMutex);
    delete fontHeader; delete fontBold; delete fontRegular; delete fontSmall;
    Graphics_ReleaseFallbackFonts();
    delete scene;
    s_globalInstaller = NULL;
    pthread_mutex_lock(&s_bgJobMutex);
    int finalBgRem = s_activeBgJobs;
    pthread_mutex_unlock(&s_bgJobMutex);
    if (drained && finalBgRem == 0) {
        delete installer;
    } else if (!drained) {
        Log("Shutdown: WebServer drain timed out; skipping Installer delete to avoid UAF");
    }
    if (netPoolId >= 0) {
        sceNetPoolDestroy(netPoolId);
        netPoolId = -1;
    }
    sceNetCtlTerm();
    sceNetTerm();
    pthread_mutex_lock(&s_logMutex);
    if (logFd >= 0) {
        close(logFd);
        logFd = -1;
    }
    pthread_mutex_unlock(&s_logMutex);
    return 0;
}
