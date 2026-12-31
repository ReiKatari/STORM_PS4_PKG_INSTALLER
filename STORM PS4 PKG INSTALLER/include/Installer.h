#pragma once

#include "Common.h"
#include <orbis/Bgft.h>
#include <pthread.h>

#define MAX_TASKS 256

struct InstallTask {
    int taskId;
    int reservedTaskId;
    char title[128];
    float progress;
    char status[32];
    char iconPath[256];
    char category[8];
    char titleId[16];
    uint64_t totalSize;
    uint32_t speedBytesPerSec;
    int32_t etaSeconds;
    int errorCode;
};

struct AppInfo {
    char titleId[16];
    char title[128];
    char version[16];
    char category[8];
    char storage[16];
    uint64_t size;
    bool hasPatch;
};

class Installer {
private:
    int userId;
    bool initialized;
    bool ownUserService;
    bool ownBgft;
    bool m_monitorMode;
    void* bgftHeapPtr;
    int activeTaskIds[MAX_TASKS];
    int reservedTaskIds[MAX_TASKS];
    bool taskCancelled[MAX_TASKS];
    char taskTitles[MAX_TASKS][128];
    char taskTitleIds[MAX_TASKS][16];
    char taskContentIds[MAX_TASKS][48];
    char taskIcons[MAX_TASKS][256];
    char taskCategories[MAX_TASKS][8];
    char* taskUrls[MAX_TASKS];
    uint64_t taskTotalSizes[MAX_TASKS];
    int taskErrorCodes[MAX_TASKS];

    int activeTaskCount;
    int lastError;
    int moduleLoadResult;
    int jbcResult;
    pthread_mutex_t mutex;
    static pthread_mutex_t s_bgftMutex;

    int RegisterTask(int taskId, const char* title, const char* titleId, const char* iconPath, uint64_t totalSize, const char* category, const char* url);
    int ResolveSlotIndexLocked(int anyTaskId);
    int ResolveRealTaskId(int anyTaskId);
    void RemoveSlotLocked(int taskId);
    bool EvictOldestFinishedLocked();
    void SavePersistedTasksAndUnlock();
    void LoadPersistedTasks();

public:
    Installer();
    ~Installer();

    bool Init();
    void Term();
    void SetMonitorMode(bool enabled);

    // Synchronous install (kept for direct callers)
    int Install(const char* url, const char* title, uint64_t senderSize = 0, bool overwrite = false);

    // Direct local USB/HDD PKG install via sceAppInstUtilAppInstallPkg
    int InstallLocalPkg(const char* localPath);

    // Non-blocking async install (reserve slot in <1ms, execute I/O on worker thread)
    int ReserveInstallSlot(const char* url, const char* defaultTitle, uint64_t senderSize, bool overwrite = false, bool* outIsNew = NULL);
    int ProcessReservedInstall(int reservedTaskId, const char* url, const char* defaultTitle, uint64_t senderSize, bool overwrite = false);

    // Task management - RPI + STORM compatible API
    int PauseTask(int taskId);
    int ResumeTask(int taskId);
    int StopTask(int taskId);
    int UnregisterTask(int taskId);
    int ClearFinishedTasks();
    int FindTaskByContentId(const char* contentId);
    int FindTaskByUrl(const char* url);

    // App launch and kill via libSceLncUtil (dynamically resolved)
    int LaunchApp(const char* titleId);
    int KillApp(const char* titleId);

    int GetTasks(InstallTask* outTasks, int maxTasks);
    bool GetTaskProgress(int taskId, InstallTask* outTask);
    void ReloadPersistedTasks();

    // Uninstall API
    int UninstallGame(const char* titleId);
    int UninstallPatch(const char* titleId);
    int UninstallAddcont(const char* titleId, const char* contentId);
    int UninstallTheme(const char* contentId);

    bool AppExists(const char* titleId);
    int64_t GetAppSize(const char* titleId);
    int GetInstalledApps(AppInfo* outApps, int maxApps);
    bool IsAppInstalled(const char* titleId);

    // JSON helpers for Companion API (/apps/title/{id}, /api/saves/list)
    int BuildAppDetailsJson(const char* titleId, char* outBuf, size_t bufSize);
    int BuildSavesListJson(char* outBuf, size_t bufSize);

    int GetLastError() const { return lastError; }
    int GetModuleLoadResult() const { return moduleLoadResult; }
    int GetJbcResult() const { return jbcResult; }
    int GetActiveTaskCount() const { return activeTaskCount; }
    bool IsInitialized() { return initialized; }
    int GetUserId() const { return userId; }
};
