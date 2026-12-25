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
};

// Initialize system and hardware detection
void SystemInfo_Init();

// Get cached system model and firmware info
const SystemModelInfo* SystemInfo_Get();

// Refresh and query storage info for given mount (default: "/user")
bool SystemInfo_GetStorage(const char* path, StorageInfo* outInfo);

// Query all supported PS4 storage volumes (/user, /mnt/ext0, /mnt/usb0, /mnt/usb1)
int SystemInfo_GetAllVolumes(StorageInfo* outVolumes, int maxVolumes);

// Check if console has enough space for package download
bool SystemInfo_CheckHasEnoughSpace(uint64_t requiredBytes, uint64_t safetyMargin = 1024ULL * 1024 * 1024);
