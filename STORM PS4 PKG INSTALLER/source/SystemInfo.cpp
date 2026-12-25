#include "../include/SystemInfo.h"
#include "../include/Common.h"
#include <sys/types.h>
#include <sys/param.h>
#include <sys/statvfs.h>
#include <dlfcn.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <orbis/libkernel.h>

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
static SystemModelInfo s_modelInfo;
static bool s_modelInfoInited = false;

static void ResolveTemperatureSymbols() {
    if (s_tempSymsResolved) return;
    s_pfnCpuTemp = (sceKernelGetCpuTemperature_t)dlsym(RTLD_DEFAULT, "sceKernelGetCpuTemperature");
    s_pfnSocTemp = (sceKernelGetSocSensorTemperature_t)dlsym(RTLD_DEFAULT, "sceKernelGetSocSensorTemperature");
    if (!s_pfnCpuTemp || !s_pfnSocTemp) {
        int libk = sceKernelLoadStartModule("/system/common/lib/libkernel.sprx", 0, NULL, 0, NULL, NULL);
        if (libk >= 0) {
            void* sym = NULL;
            if (!s_pfnCpuTemp && sceKernelDlsym(libk, "sceKernelGetCpuTemperature", &sym) == 0 && sym) {
                s_pfnCpuTemp = (sceKernelGetCpuTemperature_t)sym;
            }
            sym = NULL;
            if (!s_pfnSocTemp && sceKernelDlsym(libk, "sceKernelGetSocSensorTemperature", &sym) == 0 && sym) {
                s_pfnSocTemp = (sceKernelGetSocSensorTemperature_t)sym;
            }
        }
    }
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

static void DetectHenInfo(SystemModelInfo* info) {
    info->isGoldHen = false;
    strncpy(info->henName, "HEN", sizeof(info->henName) - 1);
    strncpy(info->henVersion, "Active", sizeof(info->henVersion) - 1);

    DIR* d = opendir("/data/GoldHEN");
    if (d) {
        closedir(d);
        info->isGoldHen = true;
        strncpy(info->henName, "GoldHEN", sizeof(info->henName) - 1);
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
        if (strcmp(info->henVersion, "Active") == 0) {
            strncpy(info->henVersion, "2.4+", sizeof(info->henVersion) - 1);
        }
    }
}

void SystemInfo_Init() {
    if (s_modelInfoInited) return;
    memset(&s_modelInfo, 0, sizeof(s_modelInfo));

    s_pfnStatvfs = (statvfs_t)dlsym(RTLD_DEFAULT, "statvfs");

    // 1. Detect PS4 Model (PS4 Pro / Neo vs Standard PS4)
    sceKernelIsNeoMode_t fnIsNeo = (sceKernelIsNeoMode_t)dlsym(RTLD_DEFAULT, "sceKernelIsNeoMode");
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
        (sceKernelGetSystemSwVersion_t)dlsym(RTLD_DEFAULT, "sceKernelGetSystemSwVersion");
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

    // Fallback: sysctl kern.sdk_version (resolved dynamically via dlsym)
    if (!fwOk) {
        sysctlbyname_t fnSysctlByName = (sysctlbyname_t)dlsym(RTLD_DEFAULT, "sysctlbyname");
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

    int cpuT = -1, socT = -1;
    SystemInfo_GetTemperatures(&cpuT, &socT);

    Log("SystemInfo: Model=%s, FW=%s, HEN=%s %s, CPU=%dC, SoC=%dC",
        s_modelInfo.modelName, s_modelInfo.firmwareStr, s_modelInfo.henName, s_modelInfo.henVersion,
        s_modelInfo.cpuTempC, s_modelInfo.socTempC);
}

const SystemModelInfo* SystemInfo_Get() {
    if (!s_modelInfoInited) SystemInfo_Init();
    return &s_modelInfo;
}

bool SystemInfo_GetTemperatures(int* outCpuC, int* outSocC) {
    if (!s_modelInfoInited) SystemInfo_Init();
    ResolveTemperatureSymbols();

    int cpuC = -1;
    int socC = -1;
    if (s_pfnCpuTemp) {
        int val = -1;
        if (s_pfnCpuTemp(&val) == 0 && val > 0 && val < 130) {
            cpuC = val;
        }
    }
    if (s_pfnSocTemp) {
        int val = -1;
        if (s_pfnSocTemp(0, &val) == 0 && val > 0 && val < 130) {
            socC = val;
        }
    }

    s_modelInfo.cpuTempC = cpuC;
    s_modelInfo.socTempC = socC;
    if (outCpuC) *outCpuC = cpuC;
    if (outSocC) *outSocC = socC;
    return (cpuC >= 0 || socC >= 0);
}

bool SystemInfo_GetStorage(const char* path, StorageInfo* outInfo) {
    if (!outInfo) return false;
    memset(outInfo, 0, sizeof(StorageInfo));

    if (!path || strlen(path) == 0) path = "/user";
    strncpy(outInfo->path, path, sizeof(outInfo->path) - 1);
    if (strcmp(path, "/user") == 0) strncpy(outInfo->id, "user", sizeof(outInfo->id) - 1);
    else if (strstr(path, "ext0")) strncpy(outInfo->id, "ext0", sizeof(outInfo->id) - 1);
    else if (strstr(path, "usb0")) strncpy(outInfo->id, "usb0", sizeof(outInfo->id) - 1);
    else if (strstr(path, "usb1")) strncpy(outInfo->id, "usb1", sizeof(outInfo->id) - 1);
    else strncpy(outInfo->id, "vol", sizeof(outInfo->id) - 1);

    if (!s_modelInfoInited) SystemInfo_Init();

    if (s_pfnStatvfs) {
        struct statvfs vfs;
        memset(&vfs, 0, sizeof(vfs));
        if (s_pfnStatvfs(path, &vfs) == 0 && vfs.f_blocks > 0) {
            uint64_t blockSize = vfs.f_frsize ? (uint64_t)vfs.f_frsize : (uint64_t)vfs.f_bsize;
            if (blockSize > 0) {
                outInfo->available = true;
                outInfo->totalBytes = (uint64_t)vfs.f_blocks * blockSize;
                outInfo->freeBytes = (uint64_t)vfs.f_bavail * blockSize;
                outInfo->usedBytes = outInfo->totalBytes > outInfo->freeBytes
                    ? (outInfo->totalBytes - outInfo->freeBytes) : 0;
            }
        }
    }

    if (!outInfo->available || outInfo->totalBytes == 0) {
        return false;
    }

    outInfo->totalGB = (float)outInfo->totalBytes / (1024.0f * 1024.0f * 1024.0f);
    outInfo->freeGB = (float)outInfo->freeBytes / (1024.0f * 1024.0f * 1024.0f);
    outInfo->usedGB = (float)outInfo->usedBytes / (1024.0f * 1024.0f * 1024.0f);
    outInfo->percentUsed = (int)((outInfo->usedBytes * 100ULL) / outInfo->totalBytes);
    outInfo->isLowSpace = (outInfo->freeBytes < 15ULL * 1024 * 1024 * 1024);
    return true;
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

bool SystemInfo_HasDoubleSpace(uint64_t requiredBytes) {
    if (requiredBytes == 0) return true;
    if (requiredBytes > (UINT64_MAX / 2ULL)) return false;
    uint64_t needed = requiredBytes * 2ULL;

    StorageInfo info;
    if (SystemInfo_GetStorage("/user", &info) && info.available && info.freeBytes >= needed) {
        return true;
    }
    StorageInfo ext;
    if (SystemInfo_GetStorage("/mnt/ext0", &ext) && ext.available && ext.freeBytes >= needed) {
        return true;
    }
    return false;
}

bool SystemInfo_CheckHasEnoughSpace(uint64_t requiredBytes, uint64_t safetyMargin) {
    StorageInfo info;
    // Check external HDD (/mnt/ext0) if present and larger, or internal /user
    if (!SystemInfo_GetStorage("/user", &info)) return true;
    if (info.freeBytes <= safetyMargin) return false;
    if ((info.freeBytes - safetyMargin) >= requiredBytes) return true;

    StorageInfo ext;
    if (SystemInfo_GetStorage("/mnt/ext0", &ext) && ext.freeBytes > safetyMargin) {
        if ((ext.freeBytes - safetyMargin) >= requiredBytes) return true;
    }
    return false;
}
