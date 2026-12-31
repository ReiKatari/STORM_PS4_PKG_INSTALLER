#pragma once

#include <stdint.h>
#include <stdbool.h>

#define MAX_STORAGE_VOLUMES 4

struct StorageInfo {
    char id[16];
    char path[32];
    bool available;
    uint64_t totalBytes;
    uint64_t freeBytes;
    uint64_t usedBytes;
    float freeGB;
    float totalGB;
    float usedGB;
    int percentUsed;
    bool isLowSpace; // < 15 GB
};

struct SystemModelInfo {
    char modelName[32];     // "PS4 Pro", "PS4"
    char firmwareStr[16];   // "9.00", "11.00", "14.05", etc.
    uint32_t firmwareRaw;
    char henName[32];       // "GoldHEN"
    char henVersion[32];    // Detected dynamically
    bool isNeo;             // true if PS4 Pro
    bool isGoldHen;
    int cpuTempC;           // -1 if unavailable
    int socTempC;           // -1 if unavailable
};

// Initialize system and hardware detection
void SystemInfo_Init();

// Get cached system model and firmware info
const SystemModelInfo* SystemInfo_Get();

// Query live APU/CPU and SoC temperatures in Celsius (-1 if unavailable)
bool SystemInfo_GetTemperatures(int* outCpuC, int* outSocC);

// Refresh and query storage info for given mount (default: "/user")
bool SystemInfo_GetStorage(const char* path, StorageInfo* outInfo);
bool SystemInfo_GetStorageFresh(const char* path, StorageInfo* outInfo);

// Query all supported PS4 storage volumes (/user, /mnt/ext0, /mnt/usb0, /mnt/usb1)
int SystemInfo_GetAllVolumes(StorageInfo* outVolumes, int maxVolumes);

// Default install volume: "/mnt/ext0" if mounted and free > 2 GB, else "/user"
const char* SystemInfo_GetDefaultInstallVolume();

// Check if console has at least 2x requiredBytes free on /user or /mnt/ext0
bool SystemInfo_HasDoubleSpace(uint64_t requiredBytes);

// Check if console has enough space for package download
bool SystemInfo_CheckHasEnoughSpace(uint64_t requiredBytes, uint64_t safetyMargin = 1024ULL * 1024 * 1024);

// Returns true if /user or /mnt/ext0 storage metrics are readable via statvfs
bool SystemInfo_IsStorageReadable();
