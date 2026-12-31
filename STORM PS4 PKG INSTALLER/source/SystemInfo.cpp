#include "../include/SystemInfo.h"
#include "../include/Common.h"
#include <sys/types.h>
#include <sys/param.h>
#include <sys/statvfs.h>
#include <dlfcn.h>
#include <dirent.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <setjmp.h>
#include <orbis/libkernel.h>

// Shared deduplicated STORM PS4 PKG INSTALLER helpers (declared in Common.h)
struct StormNotifyReq {
    int type;
    int unk0;
    int targetId;
    char message[1024];
    char uri[1024];
    char unk1[1024];
};

extern "C" void Storm_ShowNotification(const char* text) {
    if (!text) return;
    StormNotifyReq req;
    memset(&req, 0, sizeof(req));
    req.type = 0;
    req.targetId = -1;
    strncpy(req.message, text, sizeof(req.message) - 1);
    sceKernelSendNotificationRequest(0, (OrbisNotificationRequest*)&req, sizeof(req), 0);
    Log("NOTIFY: %s", text);
}

extern "C" void Storm_JsonEscape(const char* src, char* dst, size_t dstSize) {
    if (!dst || dstSize == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t o = 0;
    for (size_t i = 0; src[i] != '\0' && o + 2 < dstSize; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"' || c == '\\') {
            dst[o++] = '\\';
            dst[o++] = (char)c;
        } else if (c == '\n' || c == '\r' || c == '\t') {
            dst[o++] = ' ';
        } else if (c >= 0x20) {
            dst[o++] = (char)c;
        }
    }
    dst[o] = '\0';
}

extern "C" void Storm_AppendSnprintf(char* buf, size_t cap, int* pos, const char* fmt, ...) {
    if (!buf || !pos || cap == 0 || *pos < 0 || (size_t)(*pos) >= cap - 1) return;
    size_t rem = cap - (size_t)(*pos);
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(buf + *pos, rem, fmt, args);
    va_end(args);
    if (n <= 0) return;
    if ((size_t)n >= rem) {
        *pos = (int)(cap - 1);
    } else {
        *pos += n;
    }
}

extern "C" void Storm_SanitizeTitle(char* str) {
    if (!str) return;
    size_t len = strlen(str);
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c < 32 && c != 0) str[i] = ' ';
    }
    while (len > 0 && str[len - 1] == ' ') {
        str[--len] = '\0';
    }
}

extern "C" void Storm_SanitizeTitleCopy(const char* src, char* dst, size_t dstSize) {
    if (!dst || dstSize == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t i = 0;
    for (; src[i] != '\0' && i + 1 < dstSize; i++) {
        unsigned char c = (unsigned char)src[i];
        dst[i] = (c < 32) ? ' ' : (char)c;
    }
    dst[i] = '\0';
    Storm_SanitizeTitle(dst);
}

extern "C" bool Storm_IsValidTitleId(const char* tid) {
    if (!tid) return false;
    size_t len = strlen(tid);
    if (len < 4 || len > 15) return false;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)tid[i];
        if (!(isalnum(c) || c == '_' || c == '-')) return false;
    }
    return true;
}

extern "C" bool Storm_IsValidContentId(const char* cid) {
    if (!cid) return false;
    size_t len = strlen(cid);
    if (len < 1 || len > 47) return false;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)cid[i];
        if (!(isalnum(c) || c == '_' || c == '-')) return false;
    }
    return true;
}

extern "C" bool Storm_IsValidHttpUrl(const char* url) {
    if (!url) return false;
    size_t len = strlen(url);
    if (len < 8 || len > 2040) return false;
    bool isHttp = (strncasecmp(url, "http://", 7) == 0);
    bool isHttps = (strncasecmp(url, "https://", 8) == 0);
    if (!isHttp && !isHttps) return false;
    size_t prefixLen = isHttps ? 8u : 7u;
    if (len <= prefixLen || url[prefixLen] == '/' || url[prefixLen] == ' ') return false;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)url[i];
        if (c < 0x20 || c == 0x7F) return false;
    }
    return true;
}

static pthread_mutex_t s_sysInfoMutex = PTHREAD_MUTEX_INITIALIZER;

// Uses SDK OrbisKernelSwVersion (Size, VersionString, Version) from <orbis/libkernel.h>

typedef int (*statvfs_t)(const char*, struct statvfs*);
typedef int (*sceKernelIsNeoMode_t)();
typedef int (*sceKernelGetSystemSwVersion_t)(OrbisKernelSwVersion*);
typedef int (*sceKernelGetCpuTemperature_t)(int*);
typedef int (*sceKernelGetSocSensorTemperature_t)(int, int*);
typedef int (*sysctlbyname_t)(const char*, void*, size_t*, const void*, size_t);

static statvfs_t s_pfnStatvfs = NULL;
static sceKernelGetCpuTemperature_t s_pfnCpuTemp = NULL;
static sceKernelGetSocSensorTemperature_t s_pfnSocTemp = NULL;
static bool s_tempSymsResolved = false;
static int s_libkHandle = -1;
static bool s_libkLoadTried = false;
static SystemModelInfo s_modelInfo;
static bool s_modelInfoInited = false;

static void* ResolveLibKernelSym(const char* name) {
    if (!name) return NULL;
    void* sym = dlsym(RTLD_DEFAULT, name);
    if (sym) return sym;
    if (!s_libkLoadTried) {
        s_libkLoadTried = true;
        s_libkHandle = sceKernelLoadStartModule("/system/common/lib/libkernel.sprx", 0, NULL, 0, NULL, NULL);
    }
    if (s_libkHandle >= 0) {
        if (sceKernelDlsym(s_libkHandle, name, &sym) == 0 && sym) {
            return sym;
        }
    }
    return NULL;
}

static void ResolveTemperatureSymbols() {
    if (s_tempSymsResolved) return;
    s_pfnCpuTemp = (sceKernelGetCpuTemperature_t)ResolveLibKernelSym("sceKernelGetCpuTemperature");
    s_pfnSocTemp = (sceKernelGetSocSensorTemperature_t)ResolveLibKernelSym("sceKernelGetSocSensorTemperature");
    s_tempSymsResolved = true;
    Log("SystemInfo: temp syms cpu=%p soc=%p", (void*)s_pfnCpuTemp, (void*)s_pfnSocTemp);
}

// Parse " 09.000.000" -> "9.00", " 11.000.000" -> "11.00", " 14.050.000" -> "14.05"
static bool ParseVersionString(const char* raw, char* out, size_t outLen) {
    if (!raw || !out || outLen < 6) return false;
    while (*raw == ' ' || *raw == '\t') raw++;
    if (!*raw) return false;

    int major = -1;
    int minor = -1;
    int patch = -1;
    int parsed = sscanf(raw, "%d.%d.%d", &major, &minor, &patch);
    if (parsed >= 2 && major >= 1 && major <= 99 && minor >= 0 && minor <= 999) {
        // Orbis version_string uses 3-digit minor like "09.000.000" -> minor = 0, or "14.050.000" -> minor = 50 -> "05"
        int displayMinor = (minor >= 100) ? (minor / 10) : (minor >= 10 ? (minor / 10) : minor);
        // Handle e.g. "09.000" -> 0, "09.030" -> 3, "11.020" -> 2, "14.050" -> 5, "11.520" -> 52, "06.720" -> 72
        if (strchr(raw, '.') != NULL) {
            const char* dot = strchr(raw, '.');
            if (dot && dot[1] >= '0' && dot[1] <= '9' && dot[2] >= '0' && dot[2] <= '9') {
                displayMinor = (dot[1] - '0') * 10 + (dot[2] - '0');
            }
        }
        snprintf(out, outLen, "%d.%02d", major, displayMinor);
        return true;
    }
    return false;
}

static bool FormatBcdVersion(uint32_t ver, char* out, size_t outLen) {
    if (ver == 0 || !out || outLen < 6) return false;
    // Example: 0x09000000 -> 9.00, 0x11000000 -> 11.00, 0x14050000 -> 14.05
    unsigned int b3 = (ver >> 24) & 0xFF;
    unsigned int b2 = (ver >> 16) & 0xFF;
    // Verify BCD digits
    if (((b3 >> 4) <= 9) && ((b3 & 0xF) <= 9) && ((b2 >> 4) <= 9) && ((b2 & 0xF) <= 9)) {
        unsigned int maj = ((b3 >> 4) * 10) + (b3 & 0xF);
        unsigned int min = ((b2 >> 4) * 10) + (b2 & 0xF);
        if (maj >= 1 && maj <= 30 && min <= 99) {
            snprintf(out, outLen, "%u.%02u", maj, min);
            return true;
        }
    }
    // Hex fallback if non-BCD binary encoding (e.g. 0x0E050000 -> 14.05)
    if (b3 >= 1 && b3 <= 30 && b2 <= 99) {
        snprintf(out, outLen, "%u.%02u", b3, b2);
        return true;
    }
    return false;
}

typedef int64_t (*storm_orbis_syscall_t)(int64_t, ...);

static sigjmp_buf s_sysSigsysJmp;
static volatile sig_atomic_t s_sysInSigsysProbe = 0;

static void SysSigsysHandler(int sig) {
    (void)sig;
    if (s_sysInSigsysProbe) {
        siglongjmp(s_sysSigsysJmp, 1);
    }
}

static int64_t ProbeGoldHenSyscallGuarded(storm_orbis_syscall_t fn) {
    if (!fn) return -1;
    struct sigaction saNew, saOld;
    memset(&saNew, 0, sizeof(saNew));
    saNew.sa_handler = SysSigsysHandler;
    sigemptyset(&saNew.sa_mask);
    int64_t ver = -1;
    if (sigaction(SIGSYS, &saNew, &saOld) == 0) {
        s_sysInSigsysProbe = 1;
        if (sigsetjmp(s_sysSigsysJmp, 1) == 0) {
            ver = fn(500, 0, 0, 0);
        } else {
            ver = -1;
        }
        s_sysInSigsysProbe = 0;
        sigaction(SIGSYS, &saOld, NULL);
    }
    return ver;
}

static void DetectHenInfo(SystemModelInfo* info) {
    info->isGoldHen = false;
    strncpy(info->henName, "HEN", sizeof(info->henName) - 1);
    strncpy(info->henVersion, "Active", sizeof(info->henVersion) - 1);

    int64_t ghSdkVer = -1;
    DIR* d = opendir("/data/GoldHEN");
    if (d) {
        closedir(d);
        info->isGoldHen = true;
        strncpy(info->henName, "GoldHEN", sizeof(info->henName) - 1);

        // Only probe GoldHEN syscall(500) after confirming /data/GoldHEN exists AND under SIGSYS guard
        storm_orbis_syscall_t fnSyscall = (storm_orbis_syscall_t)ResolveLibKernelSym("syscall");
        if (fnSyscall) {
            int64_t ver = ProbeGoldHenSyscallGuarded(fnSyscall);
            if (ver >= 0x100 && ver < 0x1000000) {
                ghSdkVer = ver;
            }
        }

        FILE* f = fopen("/data/GoldHEN/config.ini", "r");
        if (f) {
            char line[128];
            while (fgets(line, sizeof(line), f)) {
                if (strncmp(line, "version", 7) == 0 || strncmp(line, "Version", 7) == 0) {
                    char* eq = strchr(line, '=');
                    if (eq) {
                        eq++;
                        while (*eq == ' ' || *eq == '\t' || *eq == 'v' || *eq == 'V') eq++;
                        size_t l = strlen(eq);
                        while (l > 0 && (eq[l - 1] == '\r' || eq[l - 1] == '\n' || eq[l - 1] == ' ')) {
                            eq[--l] = '\0';
                        }
                        if (l > 0) {
                            strncpy(info->henVersion, eq, sizeof(info->henVersion) - 1);
                        }
                    }
                    break;
                }
            }
            fclose(f);
        }
    }

    if (info->isGoldHen && strcmp(info->henVersion, "Active") == 0) {
        if (ghSdkVer >= 0x100) {
            snprintf(info->henVersion, sizeof(info->henVersion), "SDK 0x%llX", (unsigned long long)ghSdkVer);
        } else {
            strncpy(info->henVersion, "2.4+", sizeof(info->henVersion) - 1);
        }
    }
}

static void* ResolveStatvfsSym() {
    void* sym = dlsym(RTLD_DEFAULT, "statvfs");
    if (sym) return sym;
    const char* mods[] = {
        "/system/common/lib/libScePosix.sprx",
        "/system/common/lib/libSceLibcInternal.sprx",
        "/app0/sce_module/libc.prx",
        "/system/common/lib/libkernel.sprx",
        NULL
    };
    for (int i = 0; mods[i] != NULL; i++) {
        int h = sceKernelLoadStartModule(mods[i], 0, NULL, 0, NULL, NULL);
        if (h >= 0 && sceKernelDlsym(h, "statvfs", &sym) == 0 && sym) {
            Log("SystemInfo: resolved statvfs from %s", mods[i]);
            return sym;
        }
    }
    Log("SystemInfo: statvfs symbol unavailable across runtime modules");
    return NULL;
}

void SystemInfo_Init() {
    pthread_mutex_lock(&s_sysInfoMutex);
    if (s_modelInfoInited) {
        pthread_mutex_unlock(&s_sysInfoMutex);
        return;
    }
    memset(&s_modelInfo, 0, sizeof(s_modelInfo));

    s_pfnStatvfs = (statvfs_t)ResolveStatvfsSym();

    // 1. Detect PS4 Model (PS4 Pro / Neo vs Standard PS4)
    sceKernelIsNeoMode_t fnIsNeo = (sceKernelIsNeoMode_t)ResolveLibKernelSym("sceKernelIsNeoMode");
    if (fnIsNeo && fnIsNeo() == 1) {
        s_modelInfo.isNeo = true;
        strncpy(s_modelInfo.modelName, "PS4 Pro", sizeof(s_modelInfo.modelName) - 1);
    } else {
        s_modelInfo.isNeo = false;
        strncpy(s_modelInfo.modelName, "PS4", sizeof(s_modelInfo.modelName) - 1);
    }

    // 2. Detect Firmware Version safely (ALL firmwares 3.55 - 14.05+)
    bool fwOk = false;
    OrbisKernelSwVersion sw;
    memset(&sw, 0, sizeof(sw));
    sw.Size = sizeof(OrbisKernelSwVersion);

    sceKernelGetSystemSwVersion_t fnSwVer =
        (sceKernelGetSystemSwVersion_t)ResolveLibKernelSym("sceKernelGetSystemSwVersion");
    if (fnSwVer) {
        int ret = fnSwVer(&sw);
        Log("SystemInfo: sceKernelGetSystemSwVersion ret=0x%08X str='%s' ver=0x%08X",
            ret, sw.VersionString, sw.Version);
        if (ret == 0) {
            s_modelInfo.firmwareRaw = sw.Version;
            if (ParseVersionString(sw.VersionString, s_modelInfo.firmwareStr, sizeof(s_modelInfo.firmwareStr))) {
                fwOk = true;
            } else if (FormatBcdVersion(sw.Version, s_modelInfo.firmwareStr, sizeof(s_modelInfo.firmwareStr))) {
                fwOk = true;
            }
        }
    }

    // Fallback: sysctl kern.sdk_version (resolved dynamically via ResolveLibKernelSym)
    if (!fwOk) {
        sysctlbyname_t fnSysctlByName = (sysctlbyname_t)ResolveLibKernelSym("sysctlbyname");
        if (fnSysctlByName) {
            uint32_t sdkVer = 0;
            size_t len = sizeof(sdkVer);
            if (fnSysctlByName("kern.sdk_version", &sdkVer, &len, NULL, 0) == 0 && sdkVer > 0) {
                s_modelInfo.firmwareRaw = sdkVer;
                fwOk = FormatBcdVersion(sdkVer, s_modelInfo.firmwareStr, sizeof(s_modelInfo.firmwareStr));
                Log("SystemInfo: sysctl kern.sdk_version=0x%08X -> %s", sdkVer, s_modelInfo.firmwareStr);
            }
        }
    }

    if (!fwOk) {
        strncpy(s_modelInfo.firmwareStr, "Unknown", sizeof(s_modelInfo.firmwareStr) - 1);
    }

    // 3. Dynamic GoldHEN / HEN detection
    DetectHenInfo(&s_modelInfo);

    // 4. Temperature sensors (initialized to -1, polled dynamically)
    s_modelInfo.cpuTempC = -1;
    s_modelInfo.socTempC = -1;
    s_modelInfoInited = true;
    pthread_mutex_unlock(&s_sysInfoMutex);

    int cpuT = -1, socT = -1;
    SystemInfo_GetTemperatures(&cpuT, &socT);

    Log("SystemInfo: Model=%s, FW=%s, HEN=%s %s, CPU=%dC, SoC=%dC",
        s_modelInfo.modelName, s_modelInfo.firmwareStr, s_modelInfo.henName, s_modelInfo.henVersion,
        cpuT, socT);
}

const SystemModelInfo* SystemInfo_Get() {
    SystemInfo_Init();
    return &s_modelInfo;
}

bool SystemInfo_GetTemperatures(int* outCpuC, int* outSocC) {
    SystemInfo_Init();
    pthread_mutex_lock(&s_sysInfoMutex);
    ResolveTemperatureSymbols();
    sceKernelGetCpuTemperature_t fnCpu = s_pfnCpuTemp;
    sceKernelGetSocSensorTemperature_t fnSoc = s_pfnSocTemp;
    pthread_mutex_unlock(&s_sysInfoMutex);

    int cpuC = -1;
    int socC = -1;
    if (fnCpu) {
        int val = -1;
        if (fnCpu(&val) == 0 && val > 0 && val < 130) {
            cpuC = val;
        }
    }
    if (fnSoc) {
        int val = -1;
        if (fnSoc(0, &val) == 0 && val > 0 && val < 130) {
            socC = val;
        }
    }

    pthread_mutex_lock(&s_sysInfoMutex);
    s_modelInfo.cpuTempC = cpuC;
    s_modelInfo.socTempC = socC;
    pthread_mutex_unlock(&s_sysInfoMutex);
    if (outCpuC) *outCpuC = cpuC;
    if (outSocC) *outSocC = socC;
    return (cpuC >= 0 || socC >= 0);
}

struct StatvfsCacheEntry {
    char path[64];
    uint64_t stampUs;
    bool valid;
    bool ok;
    StorageInfo info;
};
static StatvfsCacheEntry s_vfsCache[MAX_STORAGE_VOLUMES + 2];

static bool GetStorageImpl(const char* path, StorageInfo* outInfo, bool forceRefresh) {
    if (!outInfo) return false;
    memset(outInfo, 0, sizeof(StorageInfo));

    if (!path || strlen(path) == 0) path = "/user";
    uint64_t nowUs = sceKernelGetProcessTime();
    if (!forceRefresh) {
        pthread_mutex_lock(&s_sysInfoMutex);
        for (int i = 0; i < MAX_STORAGE_VOLUMES + 2; i++) {
            uint64_t ttlUs = s_vfsCache[i].ok ? 4000000ULL : 500000ULL;
            if (s_vfsCache[i].valid && strcmp(s_vfsCache[i].path, path) == 0 &&
                nowUs >= s_vfsCache[i].stampUs && (nowUs - s_vfsCache[i].stampUs) < ttlUs) {
                *outInfo = s_vfsCache[i].info;
                bool ok = s_vfsCache[i].ok;
                pthread_mutex_unlock(&s_sysInfoMutex);
                return ok;
            }
        }
        pthread_mutex_unlock(&s_sysInfoMutex);
    }

    strncpy(outInfo->path, path, sizeof(outInfo->path) - 1);
    if (strcmp(path, "/user") == 0) strncpy(outInfo->id, "user", sizeof(outInfo->id) - 1);
    else if (strstr(path, "ext0")) strncpy(outInfo->id, "ext0", sizeof(outInfo->id) - 1);
    else if (strstr(path, "usb0")) strncpy(outInfo->id, "usb0", sizeof(outInfo->id) - 1);
    else if (strstr(path, "usb1")) strncpy(outInfo->id, "usb1", sizeof(outInfo->id) - 1);
    else strncpy(outInfo->id, "vol", sizeof(outInfo->id) - 1);

    SystemInfo_Init();
    pthread_mutex_lock(&s_sysInfoMutex);
    statvfs_t fnStatvfs = s_pfnStatvfs;
    pthread_mutex_unlock(&s_sysInfoMutex);

    if (fnStatvfs) {
        struct statvfs vfs;
        memset(&vfs, 0, sizeof(vfs));
        if (fnStatvfs(path, &vfs) == 0 && vfs.f_blocks > 0) {
            uint64_t blockSize = vfs.f_frsize ? (uint64_t)vfs.f_frsize : (uint64_t)vfs.f_bsize;
            if (blockSize > 0) {
                outInfo->available = true;
                outInfo->totalBytes = (uint64_t)vfs.f_blocks * blockSize;
                outInfo->freeBytes = (uint64_t)vfs.f_bavail * blockSize;
                if (outInfo->freeBytes > outInfo->totalBytes) outInfo->freeBytes = outInfo->totalBytes;
                outInfo->usedBytes = outInfo->totalBytes > outInfo->freeBytes
                    ? (outInfo->totalBytes - outInfo->freeBytes) : 0;
            }
        }
    }

    bool ok = (outInfo->available && outInfo->totalBytes > 0);
    if (ok) {
        outInfo->totalGB = (float)outInfo->totalBytes / (1024.0f * 1024.0f * 1024.0f);
        outInfo->freeGB = (float)outInfo->freeBytes / (1024.0f * 1024.0f * 1024.0f);
        outInfo->usedGB = (float)outInfo->usedBytes / (1024.0f * 1024.0f * 1024.0f);
        int pct = (int)((outInfo->usedBytes * 100ULL) / outInfo->totalBytes);
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;
        outInfo->percentUsed = pct;
        outInfo->isLowSpace = (outInfo->freeBytes < 15ULL * 1024 * 1024 * 1024);
    }

    pthread_mutex_lock(&s_sysInfoMutex);
    int slot = -1;
    int oldest = 0;
    for (int i = 0; i < MAX_STORAGE_VOLUMES + 2; i++) {
        if (!s_vfsCache[i].valid || strcmp(s_vfsCache[i].path, path) == 0) {
            slot = i;
            break;
        }
        if (s_vfsCache[i].stampUs < s_vfsCache[oldest].stampUs) oldest = i;
    }
    if (slot < 0) slot = oldest;
    strncpy(s_vfsCache[slot].path, path, sizeof(s_vfsCache[slot].path) - 1);
    s_vfsCache[slot].path[sizeof(s_vfsCache[slot].path) - 1] = '\0';
    s_vfsCache[slot].stampUs = nowUs;
    s_vfsCache[slot].valid = true;
    s_vfsCache[slot].ok = ok;
    s_vfsCache[slot].info = *outInfo;
    pthread_mutex_unlock(&s_sysInfoMutex);
    return ok;
}

bool SystemInfo_GetStorage(const char* path, StorageInfo* outInfo) {
    return GetStorageImpl(path, outInfo, false);
}

bool SystemInfo_GetStorageFresh(const char* path, StorageInfo* outInfo) {
    return GetStorageImpl(path, outInfo, true);
}

int SystemInfo_GetAllVolumes(StorageInfo* outVolumes, int maxVolumes) {
    if (!outVolumes || maxVolumes <= 0) return 0;
    const char* mounts[MAX_STORAGE_VOLUMES] = { "/user", "/mnt/ext0", "/mnt/usb0", "/mnt/usb1" };
    int count = 0;
    for (int i = 0; i < MAX_STORAGE_VOLUMES && count < maxVolumes; i++) {
        StorageInfo tmp;
        if (SystemInfo_GetStorage(mounts[i], &tmp)) {
            outVolumes[count++] = tmp;
        }
    }
    return count;
}

const char* SystemInfo_GetDefaultInstallVolume() {
    StorageInfo ext;
    if (SystemInfo_GetStorage("/mnt/ext0", &ext) && ext.available && ext.freeBytes > (2ULL * 1024 * 1024 * 1024)) {
        return "/mnt/ext0";
    }
    return "/user";
}

bool SystemInfo_IsStorageReadable() {
    StorageInfo info;
    if (SystemInfo_GetStorage("/user", &info) && info.available && info.totalBytes > 0) return true;
    StorageInfo ext;
    if (SystemInfo_GetStorage("/mnt/ext0", &ext) && ext.available && ext.totalBytes > 0) return true;
    return false;
}

bool SystemInfo_HasDoubleSpace(uint64_t requiredBytes) {
    if (requiredBytes == 0) return true;
    if (requiredBytes > (UINT64_MAX / 2ULL)) return false;
    uint64_t needed = requiredBytes * 2ULL;

    StorageInfo info;
    bool userAvail = (SystemInfo_GetStorageFresh("/user", &info) && info.available && info.totalBytes > 0);
    if (userAvail && info.freeBytes >= needed) {
        return true;
    }
    StorageInfo ext;
    bool extAvail = (SystemInfo_GetStorageFresh("/mnt/ext0", &ext) && ext.available && ext.totalBytes > 0);
    if (extAvail && ext.freeBytes >= needed) {
        return true;
    }
    // If OS storage metrics are unreadable (e.g. sandboxed), do not emit false low-space warnings
    if (!userAvail && !extAvail) return true;
    return false;
}

bool SystemInfo_CheckHasEnoughSpace(uint64_t requiredBytes, uint64_t safetyMargin) {
    if (requiredBytes == 0) return true;
    StorageInfo info;
    bool userAvail = (SystemInfo_GetStorageFresh("/user", &info) && info.available && info.totalBytes > 0);
    if (userAvail && info.freeBytes > safetyMargin) {
        if ((info.freeBytes - safetyMargin) >= requiredBytes) return true;
    }

    StorageInfo ext;
    bool extAvail = (SystemInfo_GetStorageFresh("/mnt/ext0", &ext) && ext.available && ext.totalBytes > 0);
    if (extAvail && ext.freeBytes > safetyMargin) {
        if ((ext.freeBytes - safetyMargin) >= requiredBytes) return true;
    }
    // Fail-open when neither /user nor /mnt/ext0 statvfs is readable: let BGFT enforce real disk space
    // instead of blocking every /api/install with false 0x80990001!
    if (!userAvail && !extAvail) {
        Log("SystemInfo: storage unreadable via statvfs - deferring space check to BGFT");
        return true;
    }
    return false;
}
