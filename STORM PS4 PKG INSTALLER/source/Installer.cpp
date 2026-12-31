#include "../include/Installer.h"
#include "../include/HttpHelper.h"
#include "../include/SystemInfo.h"
#include "../include/libjbc.h"
#include "../include/PkgUtils.h"
#include "../include/Common.h"
#include <orbis/UserService.h>
#include <orbis/Sysmodule.h>
#include <orbis/_types/sysmodule.h>
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdarg.h>
#include <dirent.h>
#include <sys/stat.h>
#include <ctype.h>
#include <dlfcn.h>
#include <atomic>

static const char* strcasestr_custom(const char* haystack, const char* needle) {
    if (!haystack || !needle) return NULL;
    if (!*needle) return haystack;
    for (; *haystack; ++haystack) {
        if (toupper((unsigned char)*haystack) == toupper((unsigned char)*needle)) {
            const char* h = haystack + 1;
            const char* n = needle + 1;
            while (*h && *n && toupper((unsigned char)*h) == toupper((unsigned char)*n)) {
                h++;
                n++;
            }
            if (!*n) return haystack;
        }
    }
    return NULL;
}

static float g_taskProgress[MAX_TASKS];
static char g_taskStatus[MAX_TASKS][32];
static uint64_t g_taskLastUpdate[MAX_TASKS];
static uint64_t g_taskTransferredOffset[MAX_TASKS];
static uint64_t g_taskLastTransferred[MAX_TASKS];
static float g_taskSpeedEma[MAX_TASKS];
static uint64_t g_taskPrevBytes[MAX_TASKS];
static uint64_t g_taskPrevTimeUs[MAX_TASKS];
static int s_pendingCounter = 0;
static int s_iconCounter = 0;

pthread_mutex_t Installer::s_bgftMutex = PTHREAD_MUTEX_INITIALIZER;

static void CopyUtf8Safe(char* dst, size_t dstSize, const char* src) {
    if (!dst || dstSize == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    while (src[i] != '\0') {
        unsigned char c = (unsigned char)src[i];
        size_t seqLen = 1;
        if ((c & 0x80u) == 0) seqLen = 1;
        else if ((c & 0xE0u) == 0xC0u) seqLen = 2;
        else if ((c & 0xF0u) == 0xE0u) seqLen = 3;
        else if ((c & 0xF8u) == 0xF0u) seqLen = 4;
        else seqLen = 1;

        if (i + seqLen >= dstSize) break;
        bool complete = true;
        for (size_t k = 1; k < seqLen; k++) {
            if (((unsigned char)src[i + k] & 0xC0u) != 0x80u) {
                complete = false;
                break;
            }
        }
        if (!complete) {
            if ((c & 0x80u) == 0) {
                dst[i] = src[i];
                i++;
                continue;
            }
            break;
        }
        memcpy(dst + i, src + i, seqLen);
        i += seqLen;
    }
    dst[i] = '\0';
}

#define SPPI_TASKS_DAT_PATH "/data/sppi_tasks.dat"
#define SPPI_TASKS_DAT_LOCK "/data/sppi_tasks.dat.lock"
#define SPPI_TASKS_MAGIC    0x53505049u
#define SPPI_TASKS_VERSION  1u

static int AcquireTasksFileLock(bool exclusive) {
    int fd = open(SPPI_TASKS_DAT_LOCK, O_CREAT | O_RDWR, 0666);
    if (fd < 0) return -1;
#ifdef F_SETLKW
    struct flock fl;
    memset(&fl, 0, sizeof(fl));
    fl.l_type = exclusive ? F_WRLCK : F_RDLCK;
    fl.l_whence = SEEK_SET;
    fl.l_start = 0;
    fl.l_len = 0;
    while (fcntl(fd, F_SETLKW, &fl) < 0) {
        if (errno != EINTR) {
            close(fd);
            return -1;
        }
    }
#else
    (void)exclusive;
#endif
    return fd;
}

static void ReleaseTasksFileLock(int fd) {
    if (fd < 0) return;
#ifdef F_SETLK
    struct flock fl;
    memset(&fl, 0, sizeof(fl));
    fl.l_type = F_UNLCK;
    fl.l_whence = SEEK_SET;
    fl.l_start = 0;
    fl.l_len = 0;
    fcntl(fd, F_SETLK, &fl);
#endif
    close(fd);
}

struct PersistedBgftHeader {
    uint32_t magic;
    uint32_t version;
    int32_t count;
    int32_t reserved;
};

struct PersistedBgftRecord {
    int32_t taskId;
    int32_t reserved;
    uint64_t totalSize;
    char titleId[16];
    char contentId[48];
    char category[8];
    char title[128];
};

extern "C" {
    int sceAppInstUtilInitialize();
    int sceAppInstUtilTerminate();
    int sceAppInstUtilAppInstallPkg(const char* pkgPath, void* reserved);
    int sceAppInstUtilAppUnInstall(const char* titleId);
    int sceAppInstUtilAppUnInstallPat(const char* titleId);
    int sceAppInstUtilAppUnInstallAddcont(const char* titleId, const char* contentId);
    int sceAppInstUtilAppUnInstallTheme(const char* contentId);
    int sceAppInstUtilAppExists(const char* titleId, int* exists);
    int sceAppInstUtilAppGetSize(const char* titleId, uint64_t* size);
}

static bool s_appInstUtilInitialized = false;
static pthread_mutex_t s_appInstUtilMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t s_appInstInstallMutex = PTHREAD_MUTEX_INITIALIZER;
static std::atomic<int> s_appInstInFlight{0};
static pthread_mutex_t s_tasksFileMutex = PTHREAD_MUTEX_INITIALIZER;
static std::atomic<uint64_t> s_tasksPersistGen{0};
static uint64_t s_tasksPersistedGen = 0;

struct LncAppParam {
    uint32_t size;
    int32_t userId;
    uint32_t appOpt;
    uint64_t crashReport;
    uint32_t checkFlag;
};

typedef int (*sceLncUtilInitialize_t)();
typedef int (*sceLncUtilLaunchApp_t)(const char* titleId, const char* argv[], LncAppParam* param);
typedef int (*sceLncUtilGetAppId_t)(const char* titleId);
typedef int (*sceLncUtilKillApp_t)(int appId);
typedef int (*sceLncUtilForceKillApp_t)(int appId);

static pthread_mutex_t s_lncMutex = PTHREAD_MUTEX_INITIALIZER;
static bool s_lncResolved = false;
static bool s_lncInitialized = false;
static sceLncUtilInitialize_t s_fnLncInit = NULL;
static sceLncUtilLaunchApp_t s_fnLncLaunchApp = NULL;
static sceLncUtilGetAppId_t s_fnLncGetAppId = NULL;
static sceLncUtilKillApp_t s_fnLncKillApp = NULL;
static sceLncUtilForceKillApp_t s_fnLncForceKillApp = NULL;

static void* ResolveLncSymbol(int mod, const char* name) {
    void* sym = NULL;
    if (mod >= 0 && sceKernelDlsym(mod, name, &sym) == 0 && sym) {
        return sym;
    }
    return dlsym(RTLD_DEFAULT, name);
}

static bool EnsureLncUtil() {
    pthread_mutex_lock(&s_lncMutex);
    if (!s_lncResolved) {
        int mod = sceKernelLoadStartModule("/system/common/lib/libSceLncUtil.sprx", 0, NULL, 0, NULL, NULL);
        Log("EnsureLncUtil: load libSceLncUtil.sprx = 0x%08X", mod);
        s_fnLncInit = (sceLncUtilInitialize_t)ResolveLncSymbol(mod, "sceLncUtilInitialize");
        s_fnLncLaunchApp = (sceLncUtilLaunchApp_t)ResolveLncSymbol(mod, "sceLncUtilLaunchApp");
        s_fnLncGetAppId = (sceLncUtilGetAppId_t)ResolveLncSymbol(mod, "sceLncUtilGetAppId");
        s_fnLncKillApp = (sceLncUtilKillApp_t)ResolveLncSymbol(mod, "sceLncUtilKillApp");
        s_fnLncForceKillApp = (sceLncUtilForceKillApp_t)ResolveLncSymbol(mod, "sceLncUtilForceKillApp");
        s_lncResolved = true;
    }
    if (!s_lncInitialized && s_fnLncInit) {
        int rc = s_fnLncInit();
        Log("EnsureLncUtil: sceLncUtilInitialize = 0x%08X", rc);
        s_lncInitialized = true;
    }
    bool ready = (s_fnLncLaunchApp != NULL || s_fnLncGetAppId != NULL);
    pthread_mutex_unlock(&s_lncMutex);
    return ready;
}

// Caller MUST hold s_appInstUtilMutex
static bool InitAppInstUtilLocked() {
    if (s_appInstUtilInitialized) return true;
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL);
    int res = sceAppInstUtilInitialize();
    Log("sceAppInstUtilInitialize = 0x%08X", res);
    if (res >= 0) {
        s_appInstUtilInitialized = true;
        return true;
    }
    return false;
}

static bool InitAppInstUtil() {
    pthread_mutex_lock(&s_appInstUtilMutex);
    bool ok = InitAppInstUtilLocked();
    pthread_mutex_unlock(&s_appInstUtilMutex);
    return ok;
}

static uint64_t GetDirSizeShallow(const char* path, int* outFileCount, int depth = 0) {
    if (outFileCount) *outFileCount = 0;
    if (!path || depth > 4) return 0;
    DIR* d = opendir(path);
    if (!d) return 0;
    uint64_t total = 0;
    int files = 0;
    struct dirent* e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char child[512];
        snprintf(child, sizeof(child), "%s/%s", path, e->d_name);
        struct stat st;
        if (lstat(child, &st) == 0) {
            if (S_ISLNK(st.st_mode)) continue;
            if (S_ISDIR(st.st_mode)) {
                if (depth < 4) {
                    int subFiles = 0;
                    total += GetDirSizeShallow(child, &subFiles, depth + 1);
                    files += subFiles;
                }
            } else if (S_ISREG(st.st_mode)) {
                total += (uint64_t)st.st_size;
                files++;
            }
        }
    }
    closedir(d);
    if (outFileCount) *outFileCount = files;
    return total;
}

static bool ReadAppMetaSfo(const char* sfoPath, char* outTitle, size_t titleLen, char* outTid, size_t tidLen, char* outCat, size_t catLen, char* outVer, size_t verLen) {
    int fd = open(sfoPath, O_RDONLY);
    if (fd < 0) return false;
    off_t size = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);
    bool ok = false;
    if (size > 0 && size < 128 * 1024) {
        uint8_t* buf = (uint8_t*)malloc((size_t)size);
        if (buf) {
            if (read(fd, buf, (size_t)size) == size) {
                ok = PkgUtils::ParseSfoFull(buf, (size_t)size, outTitle, (int)titleLen, outTid, (int)tidLen, outCat, (int)catLen, outVer, (int)verLen, NULL, 0);
            }
            free(buf);
        }
    }
    close(fd);
    return ok;
}

Installer::Installer() {
    initialized = false;
    ownUserService = false;
    ownBgft = false;
    m_monitorMode = false;
    bgftHeapPtr = nullptr;
    userId = -1;
    activeTaskCount = 0;
    lastError = 0;
    moduleLoadResult = 0;
    jbcResult = 0;

    memset(g_taskProgress, 0, sizeof(g_taskProgress));
    memset(g_taskStatus, 0, sizeof(g_taskStatus));
    memset(g_taskLastUpdate, 0, sizeof(g_taskLastUpdate));
    memset(g_taskTransferredOffset, 0, sizeof(g_taskTransferredOffset));
    memset(g_taskLastTransferred, 0, sizeof(g_taskLastTransferred));
    memset(g_taskSpeedEma, 0, sizeof(g_taskSpeedEma));
    memset(g_taskPrevBytes, 0, sizeof(g_taskPrevBytes));
    memset(g_taskPrevTimeUs, 0, sizeof(g_taskPrevTimeUs));

    memset(activeTaskIds, 0, sizeof(activeTaskIds));
    memset(reservedTaskIds, 0, sizeof(reservedTaskIds));
    memset(taskCancelled, 0, sizeof(taskCancelled));
    memset(taskTitles, 0, sizeof(taskTitles));
    memset(taskTitleIds, 0, sizeof(taskTitleIds));
    memset(taskContentIds, 0, sizeof(taskContentIds));
    memset(taskIcons, 0, sizeof(taskIcons));
    memset(taskCategories, 0, sizeof(taskCategories));
    memset(taskUrls, 0, sizeof(taskUrls));
    memset(taskTotalSizes, 0, sizeof(taskTotalSizes));
    memset(taskErrorCodes, 0, sizeof(taskErrorCodes));

    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&mutex, &attr);
    pthread_mutexattr_destroy(&attr);
}

Installer::~Installer() {
    Term();
    HttpHelper_Term();
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < MAX_TASKS; i++) {
        if (taskUrls[i]) {
            free(taskUrls[i]);
            taskUrls[i] = NULL;
        }
    }
    pthread_mutex_unlock(&mutex);
    pthread_mutex_destroy(&mutex);
}

static void CleanupOrphanedTempFiles(const char* tempDir) {
    DIR* d = opendir(tempDir);
    if (!d) return;
    struct dirent* e;
    int removed = 0;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        bool isTempPkg = (strncmp(e->d_name, "sppi_pkg_", 9) == 0);
        bool isTempIcon = (strncmp(e->d_name, "icon_", 5) == 0);
        if (!isTempPkg && !isTempIcon) continue;
        char full[512];
        snprintf(full, sizeof(full), "%s/%s", tempDir, e->d_name);
        if (unlink(full) == 0) removed++;
    }
    closedir(d);
    if (removed > 0) Log("CleanupOrphanedTempFiles: removed %d stale files", removed);
}

void Installer::SetMonitorMode(bool enabled) {
    pthread_mutex_lock(&mutex);
    m_monitorMode = enabled;
    pthread_mutex_unlock(&mutex);
}

bool Installer::Init() {
    int rc;
    Log("Installer::Init() starting (STORM PS4 PKG INSTALLER " APP_VERSION ")...");

#ifndef STORM_PRX_DAEMON
    // Firmware-agnostic GoldHEN SDK syscall 500 sandbox escape (FW 5.05-12.52-14.05+),
    // with automatic legacy libjbc.prx fallback on non-GoldHEN setups.
    jbcResult = jbc_escape_sandbox();
#else
    // Inside SceShellUI PRX daemon, avoid modifying host process credentials
    jbcResult = jbc_is_sandbox_escaped() ? 0 : -1;
#endif
    Log("Sandbox escape: ret=%d method=%s escaped=%d",
        jbcResult, jbc_get_method(), jbc_is_sandbox_escaped() ? 1 : 0);

    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL);
    rc = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_BGFT);
    moduleLoadResult = rc;
    Log("BGFT module = 0x%08X", rc);

    InitAppInstUtil();

    OrbisUserServiceInitializeParams userInitParams;
    memset(&userInitParams, 0, sizeof(userInitParams));
    userInitParams.priority = ORBIS_KERNEL_PRIO_FIFO_NORMAL;
    rc = sceUserServiceInitialize(&userInitParams);
    ownUserService = (rc >= 0);
    Log("UserService = 0x%08X", rc);

    userId = -1;
    int fgUid = -1;
    if (sceUserServiceGetForegroundUser(&fgUid) >= 0 && fgUid > 0) {
        userId = fgUid;
    } else if (sceUserServiceGetInitialUser(&userId) < 0 || userId < 0) {
        OrbisUserServiceLoginUserIdList loginList;
        memset(&loginList, 0, sizeof(loginList));
        if (sceUserServiceGetLoginUserIdList(&loginList) >= 0) {
            for (int u = 0; u < ORBIS_USER_SERVICE_MAX_LOGIN_USERS; u++) {
                if (loginList.userId[u] != ORBIS_USER_SERVICE_USER_ID_INVALID && loginList.userId[u] > 0) {
                    userId = loginList.userId[u];
                    break;
                }
            }
        }
    }
    if (userId < 0) {
        userId = ORBIS_USER_SERVICE_USER_ID_SYSTEM;
    }

    OrbisBgftInitParams bgftInit;
    memset(&bgftInit, 0, sizeof(bgftInit));
    if (bgftHeapPtr) {
        free(bgftHeapPtr);
        bgftHeapPtr = nullptr;
    }
    const size_t bgftHeapSize = 8 * 1024 * 1024;
    if (posix_memalign(&bgftHeapPtr, 16, bgftHeapSize) != 0 || !bgftHeapPtr) {
        bgftHeapPtr = nullptr;
        lastError = -ENOMEM;
        Log("BGFT heap allocation failed");
        return false;
    }
    memset(bgftHeapPtr, 0, bgftHeapSize);
    bgftInit.heap = bgftHeapPtr;
    bgftInit.heapSize = bgftHeapSize;

    pthread_mutex_lock(&s_bgftMutex);
    rc = sceBgftServiceIntInit(&bgftInit);
    pthread_mutex_unlock(&s_bgftMutex);
    Log("BGFT IntInit = 0x%08X", rc);
    if (rc >= 0) {
        ownBgft = true;
    } else {
        free(bgftHeapPtr);
        bgftHeapPtr = nullptr;
#ifdef STORM_PRX_DAEMON
        if (rc == (int)0x80990002) {
            ownBgft = false;
            Log("BGFT IntInit: already initialized by host process, sharing service");
        } else {
            lastError = rc;
            return false;
        }
#else
        lastError = rc;
        return false;
#endif
    }

    initialized = true;
    CleanupOrphanedTempFiles("/user/app/sppi_temp");
    CleanupOrphanedTempFiles("/data/sppi_temp");
    LoadPersistedTasks();
    Log("Installer::Init() complete (userId=0x%08X method=%s)", (unsigned int)userId, jbc_get_method());
    return true;
}

void Installer::Term() {
    if (initialized) {
        // Leave started SceBgft download tasks running natively in PS4 background Notifications on exit
#ifndef STORM_PRX_DAEMON
        if (ownBgft) {
            pthread_mutex_lock(&s_bgftMutex);
            sceBgftServiceIntTerm();
            pthread_mutex_unlock(&s_bgftMutex);
            ownBgft = false;
        }
        if (bgftHeapPtr) {
            free(bgftHeapPtr);
            bgftHeapPtr = nullptr;
        }
#else
        if (!ownBgft && bgftHeapPtr) {
            free(bgftHeapPtr);
            bgftHeapPtr = nullptr;
        }
#endif
#ifndef STORM_PRX_DAEMON
        pthread_mutex_lock(&s_appInstUtilMutex);
        if (s_appInstUtilInitialized && s_appInstInFlight.load(std::memory_order_acquire) == 0) {
            sceAppInstUtilTerminate();
            s_appInstUtilInitialized = false;
        }
        pthread_mutex_unlock(&s_appInstUtilMutex);
        if (ownUserService) {
            sceUserServiceTerminate();
            ownUserService = false;
        }
#else
        ownUserService = false;
#endif
        initialized = false;
    }
#ifndef STORM_PRX_DAEMON
    jbc_restore_sandbox();
#endif
}

void Installer::SavePersistedTasksAndUnlock() {
    if (m_monitorMode) {
        pthread_mutex_unlock(&mutex);
        return;
    }

    uint64_t myGen = s_tasksPersistGen.fetch_add(1, std::memory_order_acq_rel) + 1;
    PersistedBgftRecord* recs = (PersistedBgftRecord*)calloc(MAX_TASKS, sizeof(PersistedBgftRecord));
    int count = 0;
    if (recs) {
        for (int i = 0; i < activeTaskCount && count < MAX_TASKS; i++) {
            int tid = activeTaskIds[i];
            if (tid < 0 || tid >= 10000) continue;
            const char* st = g_taskStatus[i];
            if (strstr(st, "Completed") || strstr(st, "Installed") || strstr(st, "Stopped") || strstr(st, "Err")) {
                continue;
            }
            memset(&recs[count], 0, sizeof(PersistedBgftRecord));
            recs[count].taskId = tid;
            recs[count].totalSize = taskTotalSizes[i];
            strncpy(recs[count].titleId, taskTitleIds[i], sizeof(recs[count].titleId) - 1);
            strncpy(recs[count].contentId, taskContentIds[i], sizeof(recs[count].contentId) - 1);
            strncpy(recs[count].category, taskCategories[i], sizeof(recs[count].category) - 1);
            CopyUtf8Safe(recs[count].title, sizeof(recs[count].title), taskTitles[i]);
            count++;
        }
    }
    // Release Installer::mutex BEFORE acquiring in-process + cross-process locks
    pthread_mutex_unlock(&mutex);
    if (!recs) return;

    pthread_mutex_lock(&s_tasksFileMutex);
    if (myGen < s_tasksPersistedGen) {
        pthread_mutex_unlock(&s_tasksFileMutex);
        free(recs);
        return;
    }

    int lockFd = AcquireTasksFileLock(true);
    if (lockFd < 0) {
        pthread_mutex_unlock(&s_tasksFileMutex);
        free(recs);
        return;
    }
    if (count == 0) {
        unlink(SPPI_TASKS_DAT_PATH);
        s_tasksPersistedGen = myGen;
        ReleaseTasksFileLock(lockFd);
        pthread_mutex_unlock(&s_tasksFileMutex);
        free(recs);
        return;
    }

    char tmpPath[160];
    snprintf(tmpPath, sizeof(tmpPath), "%s.%d.%llu.tmp", SPPI_TASKS_DAT_PATH, (int)getpid(), (unsigned long long)myGen);
    FILE* f = fopen(tmpPath, "wb");
    if (!f) {
        ReleaseTasksFileLock(lockFd);
        pthread_mutex_unlock(&s_tasksFileMutex);
        free(recs);
        return;
    }
    PersistedBgftHeader hdr;
    hdr.magic = SPPI_TASKS_MAGIC;
    hdr.version = SPPI_TASKS_VERSION;
    hdr.count = count;
    hdr.reserved = 0;
    bool ok = (fwrite(&hdr, sizeof(hdr), 1, f) == 1) &&
              (fwrite(recs, sizeof(PersistedBgftRecord), (size_t)count, f) == (size_t)count) &&
              (fflush(f) == 0);
    fclose(f);
    if (ok) {
        rename(tmpPath, SPPI_TASKS_DAT_PATH);
        s_tasksPersistedGen = myGen;
    } else {
        unlink(tmpPath);
    }
    ReleaseTasksFileLock(lockFd);
    pthread_mutex_unlock(&s_tasksFileMutex);
    free(recs);
}

void Installer::LoadPersistedTasks() {
    int lockFd = AcquireTasksFileLock(false);
    FILE* f = fopen(SPPI_TASKS_DAT_PATH, "rb");
    if (!f) {
        ReleaseTasksFileLock(lockFd);
        return;
    }

    PersistedBgftHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    if (fread(&hdr, sizeof(hdr), 1, f) != 1 ||
        hdr.magic != SPPI_TASKS_MAGIC ||
        hdr.version != SPPI_TASKS_VERSION ||
        hdr.count <= 0 ||
        hdr.count > MAX_TASKS) {
        fclose(f);
        ReleaseTasksFileLock(lockFd);
        return;
    }

    PersistedBgftRecord* recs = (PersistedBgftRecord*)malloc(sizeof(PersistedBgftRecord) * (size_t)hdr.count);
    if (!recs) {
        fclose(f);
        ReleaseTasksFileLock(lockFd);
        return;
    }
    size_t got = fread(recs, sizeof(PersistedBgftRecord), (size_t)hdr.count, f);
    fclose(f);
    ReleaseTasksFileLock(lockFd);

    int restored = 0;
    for (size_t i = 0; i < got; i++) {
        int tid = recs[i].taskId;
        if (tid < 0 || tid >= 10000) continue;

        OrbisBgftTaskProgress prog;
        memset(&prog, 0, sizeof(prog));
        pthread_mutex_lock(&s_bgftMutex);
        int res = sceBgftServiceDownloadGetProgress(tid, &prog);
        pthread_mutex_unlock(&s_bgftMutex);
        if (res < 0 || prog.errorResult != 0) continue;

        uint64_t total = prog.lengthTotal ? prog.lengthTotal : prog.length;
        if (total == 0) total = recs[i].totalSize;
        uint64_t xfer = prog.transferredTotal ? prog.transferredTotal : prog.transferred;
        if ((total > 0 && xfer >= total) || prog.localCopyPercent >= 100) continue;

        pthread_mutex_lock(&mutex);
        if (activeTaskCount < MAX_TASKS && ResolveSlotIndexLocked(tid) < 0) {
            int idx = activeTaskCount++;
            activeTaskIds[idx] = tid;
            reservedTaskIds[idx] = tid;
            taskCancelled[idx] = false;
            taskErrorCodes[idx] = 0;
            CopyUtf8Safe(taskTitles[idx], sizeof(taskTitles[idx]), recs[i].title[0] ? recs[i].title : "Package");
            strncpy(taskTitleIds[idx], recs[i].titleId, sizeof(taskTitleIds[idx]) - 1);
            taskTitleIds[idx][sizeof(taskTitleIds[idx]) - 1] = '\0';
            strncpy(taskContentIds[idx], recs[i].contentId, sizeof(taskContentIds[idx]) - 1);
            taskContentIds[idx][sizeof(taskContentIds[idx]) - 1] = '\0';
            taskIcons[idx][0] = '\0';
            strncpy(taskCategories[idx], recs[i].category[0] ? recs[i].category : "gd", sizeof(taskCategories[idx]) - 1);
            taskCategories[idx][sizeof(taskCategories[idx]) - 1] = '\0';
            taskTotalSizes[idx] = total;
            taskUrls[idx] = NULL;
            g_taskProgress[idx] = (total > 0 && xfer > 0) ? (float)xfer / (float)total : 0.0f;
            if (g_taskProgress[idx] > 1.0f) g_taskProgress[idx] = 1.0f;
            strncpy(g_taskStatus[idx], (prog.localCopyPercent > 0) ? "Installing" : "Downloading", 31);
            g_taskStatus[idx][31] = '\0';
            g_taskLastUpdate[idx] = (uint64_t)time(NULL);
            g_taskTransferredOffset[idx] = 0;
            g_taskLastTransferred[idx] = xfer;
            g_taskSpeedEma[idx] = 0.0f;
            g_taskPrevBytes[idx] = xfer;
            g_taskPrevTimeUs[idx] = sceKernelGetProcessTime();
            restored++;
        }
        pthread_mutex_unlock(&mutex);
    }
    free(recs);

    pthread_mutex_lock(&mutex);
    SavePersistedTasksAndUnlock();
    Log("LoadPersistedTasks: restored %d active BGFT tasks from %s", restored, SPPI_TASKS_DAT_PATH);
}

void Installer::ReloadPersistedTasks() {
    pthread_mutex_lock(&mutex);
    bool isInit = initialized;
    bool monitor = m_monitorMode;
    pthread_mutex_unlock(&mutex);
    if (!isInit) return;

    int lockFd = AcquireTasksFileLock(false);
    FILE* f = fopen(SPPI_TASKS_DAT_PATH, "rb");
    PersistedBgftRecord* recs = NULL;
    size_t got = 0;
    bool fileAuthoritative = false;

    if (!f) {
        if (errno == ENOENT) {
            fileAuthoritative = true;
        }
        ReleaseTasksFileLock(lockFd);
    } else {
        PersistedBgftHeader hdr;
        memset(&hdr, 0, sizeof(hdr));
        if (fread(&hdr, sizeof(hdr), 1, f) == 1 &&
            hdr.magic == SPPI_TASKS_MAGIC &&
            hdr.version == SPPI_TASKS_VERSION &&
            hdr.count >= 0 &&
            hdr.count <= MAX_TASKS) {
            if (hdr.count == 0) {
                fileAuthoritative = true;
            } else {
                recs = (PersistedBgftRecord*)malloc(sizeof(PersistedBgftRecord) * (size_t)hdr.count);
                if (recs) {
                    got = fread(recs, sizeof(PersistedBgftRecord), (size_t)hdr.count, f);
                    fileAuthoritative = true;
                }
            }
        }
        fclose(f);
        ReleaseTasksFileLock(lockFd);
    }

    if (!fileAuthoritative) {
        if (recs) free(recs);
        return;
    }

    // 1. Reconcile additions and status/metadata updates from persisted BGFT records
    for (size_t i = 0; i < got; i++) {
        int tid = recs[i].taskId;
        if (tid < 0 || tid >= 10000) continue;

        OrbisBgftTaskProgress prog;
        memset(&prog, 0, sizeof(prog));
        pthread_mutex_lock(&s_bgftMutex);
        int res = sceBgftServiceDownloadGetProgress(tid, &prog);
        pthread_mutex_unlock(&s_bgftMutex);
        if (res < 0 || prog.errorResult != 0) continue;

        uint64_t total = prog.lengthTotal ? prog.lengthTotal : prog.length;
        if (total == 0) total = recs[i].totalSize;
        uint64_t xfer = prog.transferredTotal ? prog.transferredTotal : prog.transferred;

        pthread_mutex_lock(&mutex);
        int slot = ResolveSlotIndexLocked(tid);
        if (slot < 0 && activeTaskCount < MAX_TASKS) {
            slot = activeTaskCount++;
            activeTaskIds[slot] = tid;
            reservedTaskIds[slot] = tid;
            taskCancelled[slot] = false;
            taskErrorCodes[slot] = 0;
            taskIcons[slot][0] = '\0';
            taskUrls[slot] = NULL;
            g_taskTransferredOffset[slot] = 0;
            g_taskLastTransferred[slot] = xfer;
            g_taskSpeedEma[slot] = 0.0f;
            g_taskPrevBytes[slot] = xfer;
            g_taskPrevTimeUs[slot] = sceKernelGetProcessTime();
        }
        if (slot >= 0) {
            CopyUtf8Safe(taskTitles[slot], sizeof(taskTitles[slot]), recs[i].title[0] ? recs[i].title : "Package");
            strncpy(taskTitleIds[slot], recs[i].titleId, sizeof(taskTitleIds[slot]) - 1);
            taskTitleIds[slot][sizeof(taskTitleIds[slot]) - 1] = '\0';
            strncpy(taskContentIds[slot], recs[i].contentId, sizeof(taskContentIds[slot]) - 1);
            taskContentIds[slot][sizeof(taskContentIds[slot]) - 1] = '\0';
            strncpy(taskCategories[slot], recs[i].category[0] ? recs[i].category : "gd", sizeof(taskCategories[slot]) - 1);
            taskCategories[slot][sizeof(taskCategories[slot]) - 1] = '\0';
            if (total > taskTotalSizes[slot]) {
                taskTotalSizes[slot] = total;
            }
            float newProg = (total > 0 && xfer > 0) ? (float)xfer / (float)total : g_taskProgress[slot];
            if (newProg > 1.0f) newProg = 1.0f;
            bool done = (total > 0 && xfer >= total) || (prog.localCopyPercent >= 100);
            if (done) {
                g_taskProgress[slot] = 1.0f;
                strncpy(g_taskStatus[slot], "Completed", 31);
            } else {
                g_taskProgress[slot] = newProg;
                strncpy(g_taskStatus[slot], (prog.localCopyPercent > 0) ? "Installing" : "Downloading", 31);
            }
            g_taskStatus[slot][31] = '\0';
            g_taskLastUpdate[slot] = (uint64_t)time(NULL);
        }
        pthread_mutex_unlock(&mutex);
    }

    // 2. Prune daemon BGFT tasks (< 10000) removed from /data/sppi_tasks.dat, preserving local Monitor Mode tasks (>= 10000)
    if (monitor) {
        pthread_mutex_lock(&mutex);
        for (int i = activeTaskCount - 1; i >= 0; i--) {
            int tid = activeTaskIds[i];
            if (tid < 0 || tid >= 10000) continue;
            bool found = false;
            for (size_t j = 0; j < got; j++) {
                if (recs[j].taskId == tid) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                // Keep recently completed/installed tasks visible in Monitor Mode until user clears finished tasks
                const char* curSt = g_taskStatus[i];
                if (strstr(curSt, "Completed") || strstr(curSt, "Installed")) {
                    continue;
                }
                RemoveSlotLocked(tid);
            }
        }
        pthread_mutex_unlock(&mutex);
    }

    if (recs) free(recs);
}

int Installer::ResolveSlotIndexLocked(int anyTaskId) {
    for (int i = 0; i < activeTaskCount; i++) {
        if (activeTaskIds[i] == anyTaskId || (reservedTaskIds[i] != 0 && reservedTaskIds[i] == anyTaskId)) {
            return i;
        }
    }
    return -1;
}

int Installer::ResolveRealTaskId(int anyTaskId) {
    pthread_mutex_lock(&mutex);
    int idx = ResolveSlotIndexLocked(anyTaskId);
    int realId = (idx >= 0) ? activeTaskIds[idx] : anyTaskId;
    pthread_mutex_unlock(&mutex);
    return realId;
}

void Installer::RemoveSlotLocked(int taskId) {
    int i = ResolveSlotIndexLocked(taskId);
    if (i < 0) return;
    if (taskUrls[i]) {
        free(taskUrls[i]);
        taskUrls[i] = NULL;
    }
    for (int j = i; j < activeTaskCount - 1; j++) {
        activeTaskIds[j] = activeTaskIds[j + 1];
        reservedTaskIds[j] = reservedTaskIds[j + 1];
        taskCancelled[j] = taskCancelled[j + 1];
        CopyUtf8Safe(taskTitles[j], sizeof(taskTitles[j]), taskTitles[j + 1]);
        strncpy(taskTitleIds[j], taskTitleIds[j + 1], 15);
        taskTitleIds[j][15] = '\0';
        strncpy(taskContentIds[j], taskContentIds[j + 1], 47);
        taskContentIds[j][47] = '\0';
        strncpy(taskIcons[j], taskIcons[j + 1], 255);
        taskIcons[j][255] = '\0';
        taskTotalSizes[j] = taskTotalSizes[j + 1];
        taskErrorCodes[j] = taskErrorCodes[j + 1];
        taskUrls[j] = taskUrls[j + 1];
        strncpy(taskCategories[j], taskCategories[j + 1], 7);
        taskCategories[j][7] = '\0';
        g_taskProgress[j] = g_taskProgress[j + 1];
        strncpy(g_taskStatus[j], g_taskStatus[j + 1], 31);
        g_taskStatus[j][31] = '\0';
        g_taskLastUpdate[j] = g_taskLastUpdate[j + 1];
        g_taskTransferredOffset[j] = g_taskTransferredOffset[j + 1];
        g_taskLastTransferred[j] = g_taskLastTransferred[j + 1];
        g_taskSpeedEma[j] = g_taskSpeedEma[j + 1];
        g_taskPrevBytes[j] = g_taskPrevBytes[j + 1];
        g_taskPrevTimeUs[j] = g_taskPrevTimeUs[j + 1];
    }
    int last = activeTaskCount - 1;
    activeTaskIds[last] = 0;
    reservedTaskIds[last] = 0;
    taskCancelled[last] = false;
    taskTitles[last][0] = '\0';
    taskTitleIds[last][0] = '\0';
    taskContentIds[last][0] = '\0';
    taskIcons[last][0] = '\0';
    taskCategories[last][0] = '\0';
    taskUrls[last] = NULL;
    taskTotalSizes[last] = 0;
    taskErrorCodes[last] = 0;
    g_taskProgress[last] = 0.0f;
    g_taskStatus[last][0] = '\0';
    g_taskLastUpdate[last] = 0;
    g_taskTransferredOffset[last] = 0;
    g_taskLastTransferred[last] = 0;
    g_taskSpeedEma[last] = 0.0f;
    g_taskPrevBytes[last] = 0;
    g_taskPrevTimeUs[last] = 0;
    activeTaskCount--;
}

bool Installer::EvictOldestFinishedLocked() {
    for (int ev = 0; ev < activeTaskCount; ev++) {
        const char* st = g_taskStatus[ev];
        if (strstr(st, "Completed") || strstr(st, "Installed") ||
            strstr(st, "Stopped") || strstr(st, "Err")) {
            RemoveSlotLocked(activeTaskIds[ev]);
            return true;
        }
    }
    return false;
}

int Installer::ReserveInstallSlot(const char* url, const char* defaultTitle, uint64_t senderSize, bool overwrite, bool* outIsNew) {
    if (outIsNew) *outIsNew = false;
    if (!Storm_IsValidHttpUrl(url) || !initialized) return -1;

    pthread_mutex_lock(&mutex);
    if (!overwrite) {
        for (int i = 0; i < activeTaskCount; i++) {
            if (taskUrls[i] && strcmp(taskUrls[i], url) == 0) {
                const char* st = g_taskStatus[i];
                bool isFailedOrStopped = (strstr(st, "Err") != NULL || strcmp(st, "Stopped") == 0);
                if (!isFailedOrStopped) {
                    int existingId = activeTaskIds[i];
                    pthread_mutex_unlock(&mutex);
                    return existingId;
                }
            }
        }
    }

    if (activeTaskCount >= MAX_TASKS) {
        if (!EvictOldestFinishedLocked() || activeTaskCount >= MAX_TASKS) {
            pthread_mutex_unlock(&mutex);
            return -2;
        }
    }

    if (outIsNew) *outIsNew = true;
    int reservedTaskId = 80000 + (++s_pendingCounter);
    int idx = activeTaskCount;
    activeTaskIds[idx] = reservedTaskId;
    reservedTaskIds[idx] = reservedTaskId;
    taskCancelled[idx] = false;
    taskErrorCodes[idx] = 0;
    CopyUtf8Safe(taskTitles[idx], sizeof(taskTitles[idx]), (defaultTitle && defaultTitle[0]) ? defaultTitle : "Preparing...");
    strncpy(taskTitleIds[idx], "Pending", 15);
    taskTitleIds[idx][15] = '\0';
    taskContentIds[idx][0] = '\0';
    taskIcons[idx][0] = '\0';
    strncpy(taskCategories[idx], "gd", 7);
    taskCategories[idx][7] = '\0';
    taskTotalSizes[idx] = senderSize;
    taskUrls[idx] = strdup(url);

    g_taskProgress[idx] = 0.0f;
    strncpy(g_taskStatus[idx], "Preparing...", 31);
    g_taskStatus[idx][31] = '\0';
    g_taskLastUpdate[idx] = (uint64_t)time(NULL);
    g_taskTransferredOffset[idx] = 0;
    g_taskLastTransferred[idx] = 0;
    g_taskSpeedEma[idx] = 0.0f;
    g_taskPrevBytes[idx] = 0;
    g_taskPrevTimeUs[idx] = 0;
    activeTaskCount++;
    pthread_mutex_unlock(&mutex);

    Log("ReserveInstallSlot: id=%d url=%s", reservedTaskId, url);
    return reservedTaskId;
}

int Installer::ProcessReservedInstall(int reservedTaskId, const char* url, const char* defaultTitle, uint64_t senderSize, bool overwrite) {
    if (!url || !initialized) return -1;

    pthread_mutex_lock(&mutex);
    int earlyIdx = ResolveSlotIndexLocked(reservedTaskId);
    if (earlyIdx < 0 || taskCancelled[earlyIdx]) {
        if (earlyIdx >= 0) RemoveSlotLocked(reservedTaskId);
        pthread_mutex_unlock(&mutex);
        Log("ProcessReservedInstall: slot %d cancelled before start", reservedTaskId);
        return -11;
    }
    pthread_mutex_unlock(&mutex);

    int64_t probeSize = (int64_t)senderSize;
    char probeTitle[128] = {0};
    char probeCid[48] = {0};
    int64_t headSize = 0;

    if (HttpHelper_ExtractPkgInfo(url, probeCid, sizeof(probeCid), probeTitle, sizeof(probeTitle), (senderSize > 0) ? NULL : &headSize)) {
        if (probeSize == 0 && headSize > 0) probeSize = headSize;
    }

    bool smallFile = (probeSize > 0 && probeSize < 1024);

    char realContentId[48] = {0};
    char realTitle[128] = {0};
    char iconPath[256] = {0};
    char titleId[16] = {0};
    char category[8] = {0};
    int64_t fileSize = probeSize;

    if (strlen(probeTitle) > 0) CopyUtf8Safe(realTitle, sizeof(realTitle), probeTitle);

    pthread_mutex_lock(&mutex);
    int myIconId = 90000 + (++s_iconCounter);
    pthread_mutex_unlock(&mutex);

    bool infoOk = false;
    if (fileSize == 0 || fileSize >= 1024) {
        infoOk = PkgUtils::GetTitleAndIcon(url, realTitle, 127, iconPath, 255, titleId, 15, category, 4, realContentId, 47, myIconId);
    }

    if (strlen(realTitle) == 0) {
        if (strlen(probeTitle) > 0) CopyUtf8Safe(realTitle, sizeof(realTitle), probeTitle);
        else if (defaultTitle && strlen(defaultTitle) > 0) CopyUtf8Safe(realTitle, sizeof(realTitle), defaultTitle);
        else strcpy(realTitle, "Package");
    }
    if (strlen(category) == 0) {
        strcpy(category, smallFile ? "ac" : "gd");
    }
    if (category[0] == '\0' || strcasecmp(category, "th") == 0) {
        if (strcasestr_custom(url, "THEME") || (realTitle[0] && strcasestr_custom(realTitle, "THEME"))) {
            strcpy(category, "THEME");
        }
    }

    bool isPatch = (strcasecmp(category, "gp") == 0);
    bool isDLC = (strcasecmp(category, "ac") == 0);
    bool isTheme = (strcasecmp(category, "th") == 0 || strcasecmp(category, "THEME") == 0);
    bool isDelta = (strcasecmp(category, "dp") == 0);
    bool allowReinstall = (isPatch || isDLC || isTheme || isDelta);
    bool isValidTitleId = (strlen(titleId) > 8);

    char contentId[48];
    if (strlen(realContentId) > 10) {
        strncpy(contentId, realContentId, 47);
        contentId[47] = '\0';
    } else {
        uint64_t ts = sceKernelGetProcessTime();
        snprintf(contentId, sizeof(contentId), "IV0000-SPPI01313_00-%08X%08d",
                 (unsigned int)(ts & 0xFFFFFFFF), myIconId);
    }

    // Mark slot cleanly as Already Installed (instead of deleting slot -> false 0xFFFFFFFF "Task not found" in SENDER)
    if (!smallFile && infoOk && isValidTitleId && !allowReinstall && !overwrite && AppExists(titleId)) {
        Log("App %s already installed (%s) - marking slot %d Already Installed", titleId, category, reservedTaskId);
        pthread_mutex_lock(&mutex);
        int idx = ResolveSlotIndexLocked(reservedTaskId);
        if (idx >= 0) {
            // Transition activeTaskIds out of reserved >= 80000 range while preserving reservedTaskIds for polling
            activeTaskIds[idx] = 40000 + ((reservedTaskId - 80000) % 39000);
            reservedTaskIds[idx] = reservedTaskId;
            CopyUtf8Safe(taskTitles[idx], sizeof(taskTitles[idx]), realTitle[0] ? realTitle : (defaultTitle ? defaultTitle : titleId));
            strncpy(taskTitleIds[idx], titleId, 15);
            taskTitleIds[idx][15] = '\0';
            strncpy(taskContentIds[idx], contentId, 47);
            taskContentIds[idx][47] = '\0';
            strncpy(taskCategories[idx], category, 7);
            taskCategories[idx][7] = '\0';
            taskErrorCodes[idx] = 0;
            g_taskProgress[idx] = 1.0f;
            strncpy(g_taskStatus[idx], "Already Installed", 31);
            g_taskLastUpdate[idx] = (uint64_t)time(NULL);
        }
        pthread_mutex_unlock(&mutex);
        return -10;
    }
    if (overwrite && isValidTitleId && AppExists(titleId)) {
        Log("Overwrite enabled for installed app %s (%s) - continuing", titleId, category);
    }

    Storm_SanitizeTitle(realTitle);
    if (strlen(probeTitle) > 0) Storm_SanitizeTitle(probeTitle);

    const char* finalTitle = "Package";
    if (strlen(realTitle) > 1) finalTitle = realTitle;
    else if (strlen(probeTitle) > 1) finalTitle = probeTitle;
    else if (defaultTitle && strlen(defaultTitle) > 1) finalTitle = defaultTitle;

    // Update reserved slot metadata early for live UI feedback
    pthread_mutex_lock(&mutex);
    int myIndex = -1;
    for (int i = 0; i < activeTaskCount; i++) {
        if (activeTaskIds[i] == reservedTaskId) {
            myIndex = i;
            break;
        }
    }
    if (myIndex != -1) {
        CopyUtf8Safe(taskTitles[myIndex], sizeof(taskTitles[myIndex]), finalTitle);
        strncpy(taskTitleIds[myIndex], titleId, 15);
        taskTitleIds[myIndex][15] = '\0';
        strncpy(taskContentIds[myIndex], contentId, 47);
        taskContentIds[myIndex][47] = '\0';
        strncpy(taskIcons[myIndex], iconPath, 255);
        taskIcons[myIndex][255] = '\0';
        strncpy(taskCategories[myIndex], category, 7);
        taskCategories[myIndex][7] = '\0';
        taskTotalSizes[myIndex] = (uint64_t)(fileSize > 0 ? fileSize : 0);
    }
    pthread_mutex_unlock(&mutex);

    pthread_mutex_lock(&mutex);
    int preCheckIdx = ResolveSlotIndexLocked(reservedTaskId);
    if (preCheckIdx < 0 || taskCancelled[preCheckIdx]) {
        if (preCheckIdx >= 0) RemoveSlotLocked(reservedTaskId);
        pthread_mutex_unlock(&mutex);
        Log("ProcessReservedInstall: slot %d cancelled before BGFT register", reservedTaskId);
        return -11;
    }
    pthread_mutex_unlock(&mutex);

    if (!smallFile && fileSize > 0 && !SystemInfo_CheckHasEnoughSpace((uint64_t)fileSize)) {
        Log("ProcessReservedInstall: insufficient storage space for %lld bytes (slot %d)", (long long)fileSize, reservedTaskId);
        lastError = -28;
        pthread_mutex_lock(&mutex);
        int spIdx = ResolveSlotIndexLocked(reservedTaskId);
        if (spIdx >= 0) {
            taskErrorCodes[spIdx] = -28;
            strncpy(g_taskStatus[spIdx], "Err:NoSpace", 31);
            g_taskStatus[spIdx][31] = '\0';
            g_taskLastUpdate[spIdx] = (uint64_t)time(NULL);
        }
        pthread_mutex_unlock(&mutex);
        return -28;
    }

    int res = -1;
    int taskId = -1;
    bool bgftUsed = false;

    if (!smallFile) {
        OrbisBgftDownloadParam param;
        memset(&param, 0, sizeof(param));
        param.userId = userId;
        param.entitlementType = 5;
        param.id = contentId;
        param.contentUrl = url;
        param.contentName = finalTitle;
        param.iconPath = iconPath;
        param.option = ORBIS_BGFT_TASK_OPT_DISABLE_CDN_QUERY_PARAM;

        if (isPatch) param.packageType = "PS4GP";
        else if (isDLC) param.packageType = "PS4AC";
        else if (isTheme) param.packageType = "PS4SD";
        else param.packageType = "PS4GD";

        if (fileSize > 0 && (sizeof(param.packageSize) >= 8 || (uint64_t)fileSize < 0xFFFFFFFFULL)) {
            param.packageSize = fileSize;
        } else {
            param.packageSize = 0;
        }

        pthread_mutex_lock(&s_bgftMutex);
        res = sceBgftServiceIntDownloadRegisterTask(&param, &taskId);
        if (res == (int)0x80990004 || res < 0) {
            param.packageType = "PS4GD";
            res = sceBgftServiceIntDownloadRegisterTask(&param, &taskId);
        }
        if (res == (int)0x80990004) {
            param.packageType = NULL;
            res = sceBgftServiceIntDownloadRegisterTask(&param, &taskId);
        }
        bgftUsed = true;

        if (res < 0) {
            res = sceBgftServiceIntDebugDownloadRegisterPkg(&param, &taskId);
        }
        pthread_mutex_unlock(&s_bgftMutex);
    }

    if (res >= 0 && bgftUsed) {
        pthread_mutex_lock(&mutex);
        int preStartIdx = ResolveSlotIndexLocked(reservedTaskId);
        bool wasCancelled = (preStartIdx < 0 || taskCancelled[preStartIdx]);
        if (wasCancelled && preStartIdx >= 0) {
            RemoveSlotLocked(reservedTaskId);
        }
        pthread_mutex_unlock(&mutex);
        if (wasCancelled) {
            pthread_mutex_lock(&s_bgftMutex);
            sceBgftServiceIntDownloadUnregisterTask(taskId);
            pthread_mutex_unlock(&s_bgftMutex);
            Log("ProcessReservedInstall: slot %d cancelled while BGFT registered task %d", reservedTaskId, taskId);
            return -11;
        }

        pthread_mutex_lock(&s_bgftMutex);
        int startRes = sceBgftServiceDownloadStartTask(taskId);
        pthread_mutex_unlock(&s_bgftMutex);
        if (startRes >= 0) {
            pthread_mutex_lock(&mutex);
            int idx = ResolveSlotIndexLocked(reservedTaskId);
            if (idx < 0 || taskCancelled[idx]) {
                if (idx >= 0) RemoveSlotLocked(reservedTaskId);
                pthread_mutex_unlock(&mutex);
                pthread_mutex_lock(&s_bgftMutex);
                sceBgftServiceDownloadStopTask(taskId);
                sceBgftServiceIntDownloadUnregisterTask(taskId);
                pthread_mutex_unlock(&s_bgftMutex);
                Log("ProcessReservedInstall: slot %d cancelled right after BGFT start (%d)", reservedTaskId, taskId);
                return -11;
            }
            activeTaskIds[idx] = taskId;
            // Preserve reservedTaskIds[idx] so SENDER's original ID stays resolvable!
            strncpy(g_taskStatus[idx], "Downloading", 31);
            g_taskStatus[idx][31] = '\0';
            g_taskLastUpdate[idx] = (uint64_t)time(NULL);
            g_taskSpeedEma[idx] = 0.0f;
            g_taskPrevBytes[idx] = 0;
            g_taskPrevTimeUs[idx] = sceKernelGetProcessTime();
            SavePersistedTasksAndUnlock();
            return taskId;
        } else {
            pthread_mutex_lock(&s_bgftMutex);
            sceBgftServiceIntDownloadUnregisterTask(taskId);
            pthread_mutex_unlock(&s_bgftMutex);
            res = startRes;
        }
    }

    // Fallback: direct local download + sceAppInstUtilAppInstallPkg (requires known fileSize <= 256 MB + pre-flight free space)
    bool allowLocalFallback = fileSize > 0
        && (uint64_t)fileSize <= (256ULL * 1024 * 1024)
        && SystemInfo_CheckHasEnoughSpace((uint64_t)fileSize, 256ULL * 1024 * 1024);
    if (allowLocalFallback && (smallFile || res < 0)) {
        const char* tempDirs[2] = { "/user/app/sppi_temp", "/data/sppi_temp" };
        const char* tempDir = "/data/sppi_temp";
        for (int d = 0; d < 2; d++) {
            mkdir(tempDirs[d], 0777);
            struct stat dst;
            if (stat(tempDirs[d], &dst) == 0 && S_ISDIR(dst.st_mode)) {
                tempDir = tempDirs[d];
                break;
            }
        }
        char localPath[256];
        snprintf(localPath, sizeof(localPath), "%s/sppi_pkg_%d_%d.pkg", tempDir, myIconId, rand() % 10000);

        if (HttpHelper_DownloadFile(url, localPath)) {
            int fd = open(localPath, O_RDONLY);
            bool validHdr = false;
            if (fd >= 0) {
                char hdr[4] = {0};
                if (read(fd, hdr, 4) == 4 && hdr[0] == 0x7F && hdr[1] == 'C' && hdr[2] == 'N' && hdr[3] == 'T') {
                    validHdr = true;
                }
                close(fd);
            }
            if (validHdr) {
                pthread_mutex_lock(&s_appInstUtilMutex);
                bool appInstReady = InitAppInstUtilLocked();
                pthread_mutex_unlock(&s_appInstUtilMutex);
                if (appInstReady) {
                    s_appInstInFlight.fetch_add(1, std::memory_order_acq_rel);
                    pthread_mutex_lock(&s_appInstInstallMutex);
                    sync();
                    res = sceAppInstUtilAppInstallPkg(localPath, NULL);
                    pthread_mutex_unlock(&s_appInstInstallMutex);
                    s_appInstInFlight.fetch_sub(1, std::memory_order_acq_rel);
                }
                if (appInstReady && res >= 0) {
                    int fakeId = 30000 + ((myIconId - 90000) % 49000);
                    pthread_mutex_lock(&mutex);
                    for (int i = 0; i < activeTaskCount; i++) {
                        if (activeTaskIds[i] == reservedTaskId) {
                            activeTaskIds[i] = fakeId;
                            strncpy(g_taskStatus[i], "Installed (Local)", 31);
                            g_taskProgress[i] = 1.0f;
                            g_taskLastUpdate[i] = (uint64_t)time(NULL);
                            break;
                        }
                    }
                    pthread_mutex_unlock(&mutex);
                    unlink(localPath);
                    return fakeId;
                }
            }
            unlink(localPath);
        }
    }

    lastError = res;
    Log("ProcessReservedInstall FAILED: 0x%08X - freeing slot %d", res, reservedTaskId);
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < activeTaskCount; i++) {
        if (activeTaskIds[i] == reservedTaskId) {
            taskErrorCodes[i] = res;
            snprintf(g_taskStatus[i], 31, "Err:0x%X", (unsigned int)res);
            g_taskLastUpdate[i] = (uint64_t)time(NULL);
            break;
        }
    }
    pthread_mutex_unlock(&mutex);
    return res;
}

int Installer::Install(const char* url, const char* defaultTitle, uint64_t senderSize, bool overwrite) {
    bool isNew = false;
    int slot = ReserveInstallSlot(url, defaultTitle, senderSize, overwrite, &isNew);
    if (slot < 0) return slot;
    if (!isNew) return slot; // Duplicate existing task (including in-flight >= 80000)
    return ProcessReservedInstall(slot, url, defaultTitle, senderSize, overwrite);
}

int Installer::InstallLocalPkg(const char* localPath) {
    if (!localPath || !localPath[0] || !initialized) return -1;

    int fd = open(localPath, O_RDONLY);
    if (fd < 0) {
        Log("InstallLocalPkg: cannot open %s", localPath);
        return -2;
    }
    off_t fsize = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);
    uint8_t hdr[512];
    memset(hdr, 0, sizeof(hdr));
    ssize_t nr = read(fd, hdr, sizeof(hdr));
    close(fd);

    if (nr < 0x64 || hdr[0] != 0x7F || hdr[1] != 'C' || hdr[2] != 'N' || hdr[3] != 'T') {
        Log("InstallLocalPkg: invalid PKG header in %s", localPath);
        return -3;
    }

    char contentId[48] = {0};
    memcpy(contentId, hdr + 0x40, 36);
    for (int i = 35; i >= 0; i--) {
        if (contentId[i] == '\0' || contentId[i] == ' ') contentId[i] = '\0';
        else break;
    }

    char titleId[16] = "LOCAL";
    const char* dash = strchr(contentId, '-');
    if (dash) {
        const char* under = strchr(dash + 1, '_');
        if (under && under > dash + 1) {
            int tl = (int)(under - (dash + 1));
            if (tl > 15) tl = 15;
            strncpy(titleId, dash + 1, (size_t)tl);
            titleId[tl] = '\0';
        }
    }

    const char* slash = strrchr(localPath, '/');
    const char* baseName = slash ? (slash + 1) : localPath;
    char displayTitle[128];
    CopyUtf8Safe(displayTitle, sizeof(displayTitle), baseName);
    Storm_SanitizeTitle(displayTitle);

    pthread_mutex_lock(&mutex);
    int localTaskId = 20000 + ((++s_iconCounter) % 10000);
    if (activeTaskCount >= MAX_TASKS) {
        EvictOldestFinishedLocked();
    }
    if (activeTaskCount < MAX_TASKS) {
        int idx = activeTaskCount++;
        activeTaskIds[idx] = localTaskId;
        reservedTaskIds[idx] = localTaskId;
        taskCancelled[idx] = false;
        taskErrorCodes[idx] = 0;
        CopyUtf8Safe(taskTitles[idx], sizeof(taskTitles[idx]), displayTitle);
        strncpy(taskTitleIds[idx], titleId, 15);
        taskTitleIds[idx][15] = '\0';
        strncpy(taskContentIds[idx], contentId, 47);
        taskContentIds[idx][47] = '\0';
        taskIcons[idx][0] = '\0';
        strncpy(taskCategories[idx], "gd", 7);
        taskCategories[idx][7] = '\0';
        taskTotalSizes[idx] = (fsize > 0) ? (uint64_t)fsize : 0;
        taskUrls[idx] = strdup(localPath);
        g_taskProgress[idx] = 0.0f;
        strncpy(g_taskStatus[idx], "Installing", 31);
        g_taskStatus[idx][31] = '\0';
        g_taskLastUpdate[idx] = (uint64_t)time(NULL);
        g_taskTransferredOffset[idx] = 0;
        g_taskLastTransferred[idx] = 0;
        g_taskSpeedEma[idx] = 0.0f;
        g_taskPrevBytes[idx] = 0;
        g_taskPrevTimeUs[idx] = 0;
    } else {
        pthread_mutex_unlock(&mutex);
        return -4;
    }
    pthread_mutex_unlock(&mutex);

    Log("InstallLocalPkg: installing %s (taskId=%d size=%lld)", localPath, localTaskId, (long long)fsize);
    pthread_mutex_lock(&s_appInstUtilMutex);
    bool appInstOk = InitAppInstUtilLocked();
    pthread_mutex_unlock(&s_appInstUtilMutex);
    int res = -5;
    if (appInstOk) {
        // Release s_appInstUtilMutex across sync() and multi-minute sceAppInstUtilAppInstallPkg so query endpoints never stall!
        s_appInstInFlight.fetch_add(1, std::memory_order_acq_rel);
        pthread_mutex_lock(&s_appInstInstallMutex);
        sync();
        res = sceAppInstUtilAppInstallPkg(localPath, NULL);
        pthread_mutex_unlock(&s_appInstInstallMutex);
        s_appInstInFlight.fetch_sub(1, std::memory_order_acq_rel);
    }
    if (!appInstOk) {
        pthread_mutex_lock(&mutex);
        for (int i = 0; i < activeTaskCount; i++) {
            if (activeTaskIds[i] == localTaskId) {
                taskErrorCodes[i] = -5;
                strncpy(g_taskStatus[i], "Err:AppInst", 31);
                g_taskLastUpdate[i] = (uint64_t)time(NULL);
                break;
            }
        }
        pthread_mutex_unlock(&mutex);
        return -5;
    }
    Log("InstallLocalPkg: sceAppInstUtilAppInstallPkg(%s) = 0x%08X", localPath, res);

    pthread_mutex_lock(&mutex);
    for (int i = 0; i < activeTaskCount; i++) {
        if (activeTaskIds[i] == localTaskId) {
            if (res >= 0) {
                strncpy(g_taskStatus[i], "Installed (Local)", 31);
                g_taskProgress[i] = 1.0f;
                taskErrorCodes[i] = 0;
            } else {
                taskErrorCodes[i] = res;
                snprintf(g_taskStatus[i], 31, "Err:0x%X", (unsigned int)res);
            }
            g_taskLastUpdate[i] = (uint64_t)time(NULL);
            break;
        }
    }
    pthread_mutex_unlock(&mutex);

    if (res < 0) {
        lastError = res;
        return res;
    }
    return localTaskId;
}

int Installer::RegisterTask(int taskId, const char* title, const char* titleId, const char* iconPath, uint64_t totalSize, const char* category, const char* url) {
    if (!initialized) return -1;
    pthread_mutex_lock(&mutex);
    if (activeTaskCount >= MAX_TASKS) {
        pthread_mutex_unlock(&mutex);
        return -1;
    }
    int idx = activeTaskCount++;
    activeTaskIds[idx] = taskId;
    reservedTaskIds[idx] = taskId;
    taskCancelled[idx] = false;
    CopyUtf8Safe(taskTitles[idx], sizeof(taskTitles[idx]), title ? title : "Unknown");
    strncpy(taskTitleIds[idx], titleId ? titleId : "Unknown", 15);
    taskTitleIds[idx][15] = '\0';
    taskContentIds[idx][0] = '\0';
    strncpy(taskIcons[idx], iconPath ? iconPath : "", 255);
    taskIcons[idx][255] = '\0';
    strncpy(taskCategories[idx], category ? category : "gd", 7);
    taskCategories[idx][7] = '\0';
    taskTotalSizes[idx] = totalSize;
    g_taskProgress[idx] = 0.0f;
    strncpy(g_taskStatus[idx], "Pending", 31);
    g_taskStatus[idx][31] = '\0';
    g_taskLastUpdate[idx] = (uint64_t)time(NULL);
    g_taskTransferredOffset[idx] = 0;
    g_taskLastTransferred[idx] = 0;
    g_taskSpeedEma[idx] = 0.0f;
    g_taskPrevBytes[idx] = 0;
    g_taskPrevTimeUs[idx] = 0;
    taskUrls[idx] = url ? strdup(url) : NULL;
    pthread_mutex_unlock(&mutex);
    return taskId;
}

int Installer::FindTaskByUrl(const char* url) {
    if (!url || !initialized) return -1;
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < activeTaskCount; i++) {
        if (taskUrls[i] && strcmp(taskUrls[i], url) == 0) {
            int tid = activeTaskIds[i];
            pthread_mutex_unlock(&mutex);
            return tid;
        }
    }
    pthread_mutex_unlock(&mutex);
    return -1;
}

int Installer::GetTasks(InstallTask* outTasks, int maxTasks) {
    if (!initialized || !outTasks || maxTasks <= 0) return 0;
    pthread_mutex_lock(&mutex);
    int count = 0;
    for (int i = 0; i < activeTaskCount && i < maxTasks; i++) {
        memset(&outTasks[i], 0, sizeof(InstallTask));
        outTasks[i].taskId = activeTaskIds[i];
        outTasks[i].reservedTaskId = reservedTaskIds[i];
        strncpy(outTasks[i].title, taskTitles[i], 127);
        strncpy(outTasks[i].titleId, taskTitleIds[i], 15);
        strncpy(outTasks[i].iconPath, taskIcons[i], 255);
        strncpy(outTasks[i].category, taskCategories[i], 7);
        outTasks[i].totalSize = taskTotalSizes[i];
        outTasks[i].speedBytesPerSec = 0;
        outTasks[i].etaSeconds = -1;
        outTasks[i].errorCode = taskErrorCodes[i];
        outTasks[i].progress = g_taskProgress[i];
        strncpy(outTasks[i].status, g_taskStatus[i], 31);
        count++;
    }
    pthread_mutex_unlock(&mutex);

    for (int i = 0; i < count; i++) {
        int tid = outTasks[i].taskId;
        if (tid >= 80000) continue; // Async preparing slot
        if (tid >= 10000 && tid < 80000) {
            continue; // Preserve stored local install state (Installing / Installed (Local) / Err)
        }
        GetTaskProgress(tid, &outTasks[i]);
    }
    return count;
}

int Installer::GetInstalledApps(AppInfo* outApps, int maxApps) {
    if (!outApps || maxApps <= 0) return 0;
    int count = 0;
    const char* metaDirs[2] = { "/user/appmeta", "/mnt/ext0/user/appmeta" };
    const char* storageNames[2] = { "internal", "external" };

    for (int m = 0; m < 2 && count < maxApps; m++) {
        DIR* dir = opendir(metaDirs[m]);
        if (!dir) continue;
        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL && count < maxApps) {
            if (entry->d_name[0] == '.') continue;
            // Include ALL installed titles (CUSA*, PPSA*, homebrew IDs), skip internal system dot/temp dirs
            if (strlen(entry->d_name) < 4 || strcmp(entry->d_name, "addcont") == 0) continue;

            // Avoid duplicates across internal & external
            bool dup = false;
            for (int k = 0; k < count; k++) {
                if (strcmp(outApps[k].titleId, entry->d_name) == 0) {
                    dup = true;
                    break;
                }
            }
            if (dup) continue;

            char sfoPath[256];
            snprintf(sfoPath, sizeof(sfoPath), "%s/%s/param.sfo", metaDirs[m], entry->d_name);
            char title[128] = {0};
            char tid[16] = {0};
            char cat[8] = {0};
            char ver[16] = {0};

            if (ReadAppMetaSfo(sfoPath, title, sizeof(title), tid, sizeof(tid), cat, sizeof(cat), ver, sizeof(ver))) {
                if (tid[0] == '\0') strncpy(tid, entry->d_name, 15);
                if (title[0] == '\0') strncpy(title, tid, 127);
                if (ver[0] == '\0') strcpy(ver, "1.00");
                if (cat[0] == '\0') strcpy(cat, "gd");

                memset(&outApps[count], 0, sizeof(AppInfo));
                strncpy(outApps[count].titleId, tid, 15);
                strncpy(outApps[count].title, title, 127);
                strncpy(outApps[count].version, ver, 15);
                strncpy(outApps[count].category, cat, 7);
                strncpy(outApps[count].storage, storageNames[m], 15);
                outApps[count].hasPatch = false;

                // Check for installed patch SFO and override version with patched APP_VER
                const char* patchMetaRoots[2] = { "/user/patch", "/mnt/ext0/user/patch" };
                for (int pm = 0; pm < 2; pm++) {
                    char patchSfo[256];
                    snprintf(patchSfo, sizeof(patchSfo), "%s/%s/sce_sys/param.sfo", patchMetaRoots[pm], tid);
                    char patchVer[16] = {0};
                    if (ReadAppMetaSfo(patchSfo, NULL, 0, NULL, 0, NULL, 0, patchVer, sizeof(patchVer))) {
                        if (patchVer[0] != '\0') {
                            strncpy(outApps[count].version, patchVer, 15);
                        }
                        outApps[count].hasPatch = true;
                        break;
                    }
                }

                int64_t sz = GetAppSize(tid);
                outApps[count].size = (sz > 0) ? (uint64_t)sz : 0;
                count++;
            }
        }
        closedir(dir);
    }
    Log("GetInstalledApps found %d apps", count);
    return count;
}

int Installer::BuildAppDetailsJson(const char* titleId, char* outBuf, size_t bufSize) {
    if (!outBuf || bufSize < 256) return -1;
    if (!Storm_IsValidTitleId(titleId)) {
        snprintf(outBuf, bufSize, "{\"status\":\"fail\",\"error\":\"Invalid titleId\"}\n");
        return -1;
    }
    char sfoPath[256];
    char title[128] = {0}, tid[16] = {0}, cat[8] = {0}, ver[16] = {0};
    snprintf(sfoPath, sizeof(sfoPath), "/user/appmeta/%s/param.sfo", titleId);
    if (!ReadAppMetaSfo(sfoPath, title, sizeof(title), tid, sizeof(tid), cat, sizeof(cat), ver, sizeof(ver))) {
        snprintf(sfoPath, sizeof(sfoPath), "/mnt/ext0/user/appmeta/%s/param.sfo", titleId);
        ReadAppMetaSfo(sfoPath, title, sizeof(title), tid, sizeof(tid), cat, sizeof(cat), ver, sizeof(ver));
    }
    if (tid[0] == '\0') strncpy(tid, titleId, 15);
    if (title[0] == '\0') strncpy(title, tid, 127);
    if (ver[0] == '\0') strcpy(ver, "1.00");

    char escTitle[256], escTid[48], escVer[48];
    Storm_JsonEscape(title, escTitle, sizeof(escTitle));
    Storm_JsonEscape(tid, escTid, sizeof(escTid));
    Storm_JsonEscape(ver, escVer, sizeof(escVer));
    int64_t appSize = GetAppSize(titleId);
    if (appSize < 0) appSize = 0;

    int pos = 0;
    const size_t bodyLimit = (bufSize > 32) ? (bufSize - 32) : bufSize;
    Storm_AppendSnprintf(outBuf, bodyLimit, &pos,
        "{\"revision\":\"" APP_VERSION "\",\"app\":{\"titleId\":\"%s\",\"title\":\"%s\",\"version\":\"%s\",\"sizeBytes\":%llu},\"components\":[",
        escTid, escTitle, escVer, (unsigned long long)appSize);

    // Base game
    Storm_AppendSnprintf(outBuf, bodyLimit, &pos,
        "{\"kind\":\"game\",\"componentId\":\"%s\",\"title\":\"%s\",\"version\":\"%s\",\"sizeBytes\":%llu}",
        escTid, escTitle, escVer, (unsigned long long)appSize);

    // Patch check
    char patchPath[256];
    char patchVer[16] = {0};
    struct stat st;
    snprintf(patchPath, sizeof(patchPath), "/user/patch/%s", tid);
    bool hasPatch = (stat(patchPath, &st) == 0);
    if (hasPatch) {
        char pSfo[280];
        snprintf(pSfo, sizeof(pSfo), "/user/patch/%s/sce_sys/param.sfo", tid);
        ReadAppMetaSfo(pSfo, NULL, 0, NULL, 0, NULL, 0, patchVer, sizeof(patchVer));
    } else {
        snprintf(patchPath, sizeof(patchPath), "/mnt/ext0/user/patch/%s", tid);
        hasPatch = (stat(patchPath, &st) == 0);
        if (hasPatch) {
            char pSfo[280];
            snprintf(pSfo, sizeof(pSfo), "/mnt/ext0/user/patch/%s/sce_sys/param.sfo", tid);
            ReadAppMetaSfo(pSfo, NULL, 0, NULL, 0, NULL, 0, patchVer, sizeof(patchVer));
        }
    }
    if (hasPatch && (size_t)pos + 320 < bodyLimit) {
        char escPv[64];
        Storm_JsonEscape(patchVer[0] ? patchVer : ver, escPv, sizeof(escPv));
        Storm_AppendSnprintf(outBuf, bodyLimit, &pos,
            ",{\"kind\":\"patch\",\"componentId\":\"%s-PATCH\",\"title\":\"Update %s\",\"version\":\"%s\",\"sizeBytes\":0}",
            escTid, escPv, escPv);
    }

    // DLCs scan
    const char* dlcRoots[2] = { "/user/addcont", "/mnt/ext0/user/addcont" };
    for (int r = 0; r < 2; r++) {
        char dlcDir[256];
        snprintf(dlcDir, sizeof(dlcDir), "%s/%s", dlcRoots[r], tid);
        DIR* d = opendir(dlcDir);
        if (!d) continue;
        struct dirent* e;
        while ((e = readdir(d)) != NULL && (size_t)pos + 600 < bodyLimit) {
            if (e->d_name[0] == '.') continue;
            char escDlc[256];
            Storm_JsonEscape(e->d_name, escDlc, sizeof(escDlc));
            Storm_AppendSnprintf(outBuf, bodyLimit, &pos,
                ",{\"kind\":\"dlc\",\"componentId\":\"%s\",\"title\":\"DLC %s\",\"sizeBytes\":0}",
                escDlc, escDlc);
        }
        closedir(d);
    }

    Storm_AppendSnprintf(outBuf, bufSize, &pos, "],\"next\":null}\n");
    return pos;
}

int Installer::BuildSavesListJson(char* outBuf, size_t bufSize) {
    if (!outBuf || bufSize < 256) return -1;
    int pos = 0;
    const size_t bodyLimit = (bufSize > 64) ? (bufSize - 64) : bufSize;
    Storm_AppendSnprintf(outBuf, bodyLimit, &pos, "{\"status\":\"success\",\"users\":[");
    bool firstUser = true;

    DIR* homeDir = opendir("/user/home");
    if (homeDir) {
        struct dirent* ue;
        while ((ue = readdir(homeDir)) != NULL && (size_t)pos + 1024 < bodyLimit) {
            if (ue->d_name[0] == '.') continue;
            char userPath[256];
            snprintf(userPath, sizeof(userPath), "/user/home/%s", ue->d_name);
            struct stat ust;
            if (stat(userPath, &ust) != 0 || !S_ISDIR(ust.st_mode)) continue;

            // Read username.dat
            char username[64] = {0};
            char unamePath[300];
            snprintf(unamePath, sizeof(unamePath), "%s/username.dat", userPath);
            FILE* uf = fopen(unamePath, "rb");
            if (uf) {
                size_t nr = fread(username, 1, sizeof(username) - 1, uf);
                username[nr] = '\0';
                fclose(uf);
                Storm_SanitizeTitle(username);
            }
            if (username[0] == '\0') strncpy(username, ue->d_name, sizeof(username) - 1);

            char escUser[128];
            Storm_JsonEscape(username, escUser, sizeof(escUser));
            char escUid[128];
            Storm_JsonEscape(ue->d_name, escUid, sizeof(escUid));

            // Read Account ID from /system_data/priv/home/<uid>/np/account.dat if accessible
            char accountIdHex[32] = {0};
            char accPath[300];
            snprintf(accPath, sizeof(accPath), "/system_data/priv/home/%s/np/account.dat", ue->d_name);
            FILE* af = fopen(accPath, "rb");
            if (af) {
                uint8_t accBuf[8] = {0};
                if (fread(accBuf, 1, 8, af) == 8) {
                    snprintf(accountIdHex, sizeof(accountIdHex), "%02X%02X%02X%02X%02X%02X%02X%02X",
                             accBuf[7], accBuf[6], accBuf[5], accBuf[4],
                             accBuf[3], accBuf[2], accBuf[1], accBuf[0]);
                }
                fclose(af);
            }

            if (!firstUser) Storm_AppendSnprintf(outBuf, bodyLimit, &pos, ",");
            firstUser = false;
            Storm_AppendSnprintf(outBuf, bodyLimit, &pos,
                "{\"userId\":\"%s\",\"username\":\"%s\",\"accountId\":\"%s\",\"saves\":[",
                escUid, escUser, accountIdHex);

            char saveRoot[300];
            snprintf(saveRoot, sizeof(saveRoot), "%s/savedata", userPath);
            DIR* sd = opendir(saveRoot);
            bool firstSave = true;
            if (sd) {
                struct dirent* se;
                while ((se = readdir(sd)) != NULL && (size_t)pos + 1152 < bodyLimit) {
                    if (se->d_name[0] == '.') continue;
                    char saveDir[512];
                    snprintf(saveDir, sizeof(saveDir), "%s/%s", saveRoot, se->d_name);
                    struct stat sst;
                    if (stat(saveDir, &sst) != 0 || !S_ISDIR(sst.st_mode)) continue;

                    char gameTitle[128] = {0};
                    char sfoPath[300];
                    snprintf(sfoPath, sizeof(sfoPath), "/user/appmeta/%s/param.sfo", se->d_name);
                    if (!ReadAppMetaSfo(sfoPath, gameTitle, sizeof(gameTitle), NULL, 0, NULL, 0, NULL, 0)) {
                        snprintf(sfoPath, sizeof(sfoPath), "/mnt/ext0/user/appmeta/%s/param.sfo", se->d_name);
                        ReadAppMetaSfo(sfoPath, gameTitle, sizeof(gameTitle), NULL, 0, NULL, 0, NULL, 0);
                    }
                    if (gameTitle[0] == '\0') strncpy(gameTitle, se->d_name, sizeof(gameTitle) - 1);

                    char escGame[256];
                    Storm_JsonEscape(gameTitle, escGame, sizeof(escGame));
                    char escSaveTid[128];
                    Storm_JsonEscape(se->d_name, escSaveTid, sizeof(escSaveTid));
                    char escSaveDir[640];
                    Storm_JsonEscape(saveDir, escSaveDir, sizeof(escSaveDir));
                    int fileCount = 0;
                    uint64_t bytes = GetDirSizeShallow(saveDir, &fileCount);

                    if (!firstSave) Storm_AppendSnprintf(outBuf, bodyLimit, &pos, ",");
                    firstSave = false;
                    Storm_AppendSnprintf(outBuf, bodyLimit, &pos,
                        "{\"titleId\":\"%s\",\"title\":\"%s\",\"path\":\"%s\",\"files\":%d,\"sizeBytes\":%llu,\"mtime\":%llu}",
                        escSaveTid, escGame, escSaveDir, fileCount,
                        (unsigned long long)bytes, (unsigned long long)sst.st_mtime);
                }
                closedir(sd);
            }
            Storm_AppendSnprintf(outBuf, bufSize, &pos, "]}");
        }
        closedir(homeDir);
    }

    Storm_AppendSnprintf(outBuf, bufSize, &pos, "]}\n");
    return pos;
}

bool Installer::IsAppInstalled(const char* titleId) {
    return AppExists(titleId);
}

int Installer::PauseTask(int taskId) {
    if (!initialized) return -1;
    pthread_mutex_lock(&mutex);
    int idx = ResolveSlotIndexLocked(taskId);
    int realId = (idx >= 0) ? activeTaskIds[idx] : taskId;
    pthread_mutex_unlock(&mutex);
    if (realId >= 10000) return -2;

    pthread_mutex_lock(&s_bgftMutex);
    int res = sceBgftServiceDownloadPauseTask(realId);
    pthread_mutex_unlock(&s_bgftMutex);
    if (res < 0) lastError = res;
    else {
        pthread_mutex_lock(&mutex);
        int upd = ResolveSlotIndexLocked(realId);
        if (upd >= 0) {
            strncpy(g_taskStatus[upd], "Paused", 31);
            g_taskStatus[upd][31] = '\0';
            g_taskSpeedEma[upd] = 0.0f;
            g_taskLastUpdate[upd] = (uint64_t)time(NULL);
            SavePersistedTasksAndUnlock();
        } else {
            pthread_mutex_unlock(&mutex);
        }
    }
    return res;
}

int Installer::ResumeTask(int taskId) {
    if (!initialized) return -1;
    pthread_mutex_lock(&mutex);
    int idx = ResolveSlotIndexLocked(taskId);
    int realId = (idx >= 0) ? activeTaskIds[idx] : taskId;
    pthread_mutex_unlock(&mutex);
    if (realId >= 10000) return -2;

    pthread_mutex_lock(&s_bgftMutex);
    int res = sceBgftServiceDownloadResumeTask(realId);
    pthread_mutex_unlock(&s_bgftMutex);
    if (res < 0) lastError = res;
    else {
        pthread_mutex_lock(&mutex);
        int upd = ResolveSlotIndexLocked(realId);
        if (upd >= 0) {
            strncpy(g_taskStatus[upd], "Downloading", 31);
            g_taskStatus[upd][31] = '\0';
            g_taskPrevTimeUs[upd] = sceKernelGetProcessTime();
            g_taskLastUpdate[upd] = (uint64_t)time(NULL);
            SavePersistedTasksAndUnlock();
        } else {
            pthread_mutex_unlock(&mutex);
        }
    }
    return res;
}

int Installer::StopTask(int taskId) {
    if (!initialized) return -1;
    pthread_mutex_lock(&mutex);
    int idx = ResolveSlotIndexLocked(taskId);
    int realId = (idx >= 0) ? activeTaskIds[idx] : taskId;
    if (idx >= 0 && realId >= 80000) {
        taskCancelled[idx] = true;
        strncpy(g_taskStatus[idx], "Stopped", 31);
        g_taskLastUpdate[idx] = (uint64_t)time(NULL);
        pthread_mutex_unlock(&mutex);
        return 0;
    }
    pthread_mutex_unlock(&mutex);
    if (realId >= 10000) return -2;

    pthread_mutex_lock(&s_bgftMutex);
    int res = sceBgftServiceDownloadStopTask(realId);
    pthread_mutex_unlock(&s_bgftMutex);
    if (res < 0) lastError = res;
    else {
        pthread_mutex_lock(&mutex);
        int upd = ResolveSlotIndexLocked(realId);
        if (upd >= 0) {
            strncpy(g_taskStatus[upd], "Stopped", 31);
            g_taskStatus[upd][31] = '\0';
            g_taskSpeedEma[upd] = 0.0f;
            g_taskLastUpdate[upd] = (uint64_t)time(NULL);
            SavePersistedTasksAndUnlock();
        } else {
            pthread_mutex_unlock(&mutex);
        }
    }
    return res;
}

int Installer::UnregisterTask(int taskId) {
    if (!initialized) return -1;
    pthread_mutex_lock(&mutex);
    int idx = ResolveSlotIndexLocked(taskId);
    int realId = (idx >= 0) ? activeTaskIds[idx] : taskId;
    if (idx >= 0 && realId >= 80000) {
        taskCancelled[idx] = true;
    }
    pthread_mutex_unlock(&mutex);

    int res = 0;
    if (realId < 10000) {
        pthread_mutex_lock(&s_bgftMutex);
        res = sceBgftServiceIntDownloadUnregisterTask(realId);
        pthread_mutex_unlock(&s_bgftMutex);
    }
    pthread_mutex_lock(&mutex);
    RemoveSlotLocked(realId);
    SavePersistedTasksAndUnlock();
    if (res < 0) lastError = res;
    return res;
}

int Installer::ClearFinishedTasks() {
    if (!initialized) return 0;
    int removed = 0;
    pthread_mutex_lock(&mutex);
    for (int i = activeTaskCount - 1; i >= 0; i--) {
        const char* st = g_taskStatus[i];
        if (strstr(st, "Completed") || strstr(st, "Installed") || strstr(st, "Err")) {
            RemoveSlotLocked(activeTaskIds[i]);
            removed++;
        }
    }
    if (removed > 0) SavePersistedTasksAndUnlock();
    else pthread_mutex_unlock(&mutex);
    Log("ClearFinishedTasks: removed %d slots", removed);
    return removed;
}

int Installer::LaunchApp(const char* titleId) {
    if (!titleId || !titleId[0]) return -1;
    if (!EnsureLncUtil() || !s_fnLncLaunchApp) {
        Log("LaunchApp: sceLncUtilLaunchApp unavailable");
        return -2;
    }
    LncAppParam param;
    memset(&param, 0, sizeof(param));
    param.size = sizeof(LncAppParam);
    param.userId = this->userId;
    int appId = s_fnLncLaunchApp(titleId, NULL, &param);
    Log("LaunchApp(%s, userId=%d) = 0x%08X", titleId, this->userId, appId);
    if (appId < 0) lastError = appId;
    return appId;
}

int Installer::KillApp(const char* titleId) {
    if (!titleId || !titleId[0]) return -1;
    if (!EnsureLncUtil() || !s_fnLncGetAppId) {
        Log("KillApp: sceLncUtilGetAppId unavailable");
        return -2;
    }
    int appId = s_fnLncGetAppId(titleId);
    Log("KillApp(%s): appId=0x%08X", titleId, appId);
    if (appId < 0) {
        lastError = appId;
        return appId;
    }
    int res = -3;
    if (s_fnLncKillApp) {
        res = s_fnLncKillApp(appId);
        Log("KillApp: sceLncUtilKillApp(0x%08X) = 0x%08X", appId, res);
    }
    if (res < 0 && s_fnLncForceKillApp) {
        res = s_fnLncForceKillApp(appId);
        Log("KillApp: sceLncUtilForceKillApp(0x%08X) = 0x%08X", appId, res);
    }
    if (res < 0) lastError = res;
    return res;
}

int Installer::FindTaskByContentId(const char* contentId) {
    if (!initialized || !contentId) return -1;
    int taskId = -1;
    pthread_mutex_lock(&s_bgftMutex);
    int res = sceBgftServiceDownloadFindTaskByContentId(contentId, (OrbisBgftTaskSubType)0, &taskId);
    pthread_mutex_unlock(&s_bgftMutex);
    if (res < 0) {
        lastError = res;
        return res;
    }
    return taskId;
}

bool Installer::GetTaskProgress(int taskId, InstallTask* outTask) {
    if (!initialized || !outTask) return false;
    int internalIndex = -1;
    int realId = -1;
    int resId = 0;
    int storedErrorCode = 0;
    uint64_t storedTotal = 0;
    float storedProgress = 0.0f;
    char storedStatus[32] = {0};
    char storedTitleId[16] = {0};
    char storedCat[8] = {0};

    pthread_mutex_lock(&mutex);
    internalIndex = ResolveSlotIndexLocked(taskId);
    if (internalIndex >= 0) {
        realId = activeTaskIds[internalIndex];
        resId = reservedTaskIds[internalIndex];
        storedErrorCode = taskErrorCodes[internalIndex];
        storedTotal = taskTotalSizes[internalIndex];
        storedProgress = g_taskProgress[internalIndex];
        strncpy(storedStatus, g_taskStatus[internalIndex], sizeof(storedStatus) - 1);
        strncpy(storedTitleId, taskTitleIds[internalIndex], sizeof(storedTitleId) - 1);
        strncpy(storedCat, taskCategories[internalIndex], sizeof(storedCat) - 1);
    }
    pthread_mutex_unlock(&mutex);
    if (internalIndex < 0) return false;

    if (realId >= 10000) {
        outTask->taskId = realId;
        outTask->reservedTaskId = resId;
        outTask->errorCode = storedErrorCode;
        outTask->totalSize = storedTotal;
        outTask->progress = storedProgress;
        outTask->speedBytesPerSec = 0;
        outTask->etaSeconds = -1;
        strncpy(outTask->status, storedStatus, sizeof(outTask->status) - 1);
        outTask->status[sizeof(outTask->status) - 1] = '\0';
        return true;
    }

    OrbisBgftTaskProgress progress;
    memset(&progress, 0, sizeof(progress));
    pthread_mutex_lock(&s_bgftMutex);
    int res = sceBgftServiceDownloadGetProgress(realId, &progress);
    pthread_mutex_unlock(&s_bgftMutex);
    if (res < 0) {
        bool hasRealTid = (storedTitleId[0] != '\0' &&
                           strcmp(storedTitleId, "Pending") != 0 &&
                           strcmp(storedTitleId, "Unknown") != 0 &&
                           strcmp(storedTitleId, "LOCAL") != 0 &&
                           Storm_IsValidTitleId(storedTitleId));
        bool completedByProgress = (storedProgress >= 0.90f);
        // Only treat AppExists() as completion for base games ("gd"); patches/DLC/themes must not match an installed base game
        bool completedByExists = (hasRealTid && strcasecmp(storedCat, "gd") == 0 && AppExists(storedTitleId));
        if (res == (int)0x80990088 && (completedByProgress || completedByExists)) {
            outTask->taskId = realId;
            outTask->reservedTaskId = resId;
            outTask->totalSize = storedTotal;
            outTask->progress = 1.0f;
            outTask->errorCode = 0;
            outTask->speedBytesPerSec = 0;
            outTask->etaSeconds = -1;
            strncpy(outTask->status, "Completed", sizeof(outTask->status) - 1);
            outTask->status[sizeof(outTask->status) - 1] = '\0';
            pthread_mutex_lock(&mutex);
            int upd = ResolveSlotIndexLocked(realId);
            if (upd >= 0) {
                bool wasAlreadyDone = (strcmp(g_taskStatus[upd], "Completed") == 0);
                g_taskProgress[upd] = 1.0f;
                taskErrorCodes[upd] = 0;
                g_taskSpeedEma[upd] = 0.0f;
                strncpy(g_taskStatus[upd], "Completed", 31);
                g_taskStatus[upd][31] = '\0';
                g_taskLastUpdate[upd] = (uint64_t)time(NULL);
                if (!wasAlreadyDone) SavePersistedTasksAndUnlock();
                else pthread_mutex_unlock(&mutex);
            } else {
                pthread_mutex_unlock(&mutex);
            }
            return true;
        }
        lastError = res;
        return false;
    }

    outTask->taskId = realId;
    outTask->reservedTaskId = resId;

    // Correctly read transferred bytes (transferredTotal / transferred) and total size (lengthTotal / length)
    uint64_t rawTransferred = progress.transferredTotal;
    if (rawTransferred == 0 && progress.transferred > 0) rawTransferred = progress.transferred;
    uint64_t bgftTotal = progress.lengthTotal;
    if (bgftTotal == 0 && progress.length > 0) bgftTotal = progress.length;

    uint64_t transferred = rawTransferred;
    uint64_t nowUs = sceKernelGetProcessTime();
    float emaSpeed = 0.0f;
    pthread_mutex_lock(&mutex);
    int idxNow = ResolveSlotIndexLocked(realId);
    if (idxNow >= 0) {
        if (bgftTotal > taskTotalSizes[idxNow]) {
            taskTotalSizes[idxNow] = bgftTotal;
        }
        storedTotal = taskTotalSizes[idxNow];
        if (rawTransferred < g_taskLastTransferred[idxNow] && (g_taskLastTransferred[idxNow] - rawTransferred) > 2000000000ULL) {
            g_taskTransferredOffset[idxNow] += 4294967296ULL;
        }
        g_taskLastTransferred[idxNow] = rawTransferred;
        transferred = rawTransferred + g_taskTransferredOffset[idxNow];

        if (g_taskPrevTimeUs[idxNow] == 0) {
            g_taskPrevTimeUs[idxNow] = nowUs;
            g_taskPrevBytes[idxNow] = transferred;
        } else if (nowUs > g_taskPrevTimeUs[idxNow]) {
            uint64_t dtUs = nowUs - g_taskPrevTimeUs[idxNow];
            if (dtUs >= 250000ULL) {
                uint64_t deltaBytes = (transferred >= g_taskPrevBytes[idxNow]) ? (transferred - g_taskPrevBytes[idxNow]) : 0ULL;
                float instSpeed = (float)((double)deltaBytes / ((double)dtUs / 1000000.0));
                if (g_taskSpeedEma[idxNow] <= 0.0f) {
                    g_taskSpeedEma[idxNow] = instSpeed;
                } else {
                    g_taskSpeedEma[idxNow] = g_taskSpeedEma[idxNow] * 0.7f + instSpeed * 0.3f;
                }
                g_taskPrevBytes[idxNow] = transferred;
                g_taskPrevTimeUs[idxNow] = nowUs;
            }
        }
        emaSpeed = g_taskSpeedEma[idxNow];
    }
    pthread_mutex_unlock(&mutex);

    uint64_t total = (bgftTotal > storedTotal) ? bgftTotal : storedTotal;
    outTask->totalSize = total;

    if (total > 0 && transferred > 0) {
        outTask->progress = (float)transferred / (float)total;
        if (outTask->progress > 1.0f) outTask->progress = 1.0f;
    } else if (progress.localCopyPercent > 0) {
        outTask->progress = (float)progress.localCopyPercent / 100.0f;
        if (outTask->progress > 1.0f) outTask->progress = 1.0f;
    } else {
        outTask->progress = 0.0f;
    }

    bool isCompleted = (outTask->progress >= 1.0f) ||
                       (bgftTotal > 0 && transferred >= bgftTotal) ||
                       (progress.localCopyPercent >= 100);
    bool wasPaused = (strcmp(storedStatus, "Paused") == 0);
    bool wasStopped = (strcmp(storedStatus, "Stopped") == 0);

    outTask->speedBytesPerSec = 0;
    outTask->etaSeconds = -1;

    if (isCompleted) {
        strncpy(outTask->status, "Completed", sizeof(outTask->status) - 1);
        outTask->progress = 1.0f;
        outTask->errorCode = 0;
    } else if (progress.errorResult != 0) {
        outTask->errorCode = (int)progress.errorResult;
        snprintf(outTask->status, sizeof(outTask->status) - 1, "Err:0x%X", progress.errorResult);
    } else if (wasStopped) {
        strncpy(outTask->status, "Stopped", sizeof(outTask->status) - 1);
    } else if (wasPaused) {
        strncpy(outTask->status, "Paused", sizeof(outTask->status) - 1);
    } else if (progress.localCopyPercent > 0 && progress.localCopyPercent < 100) {
        strncpy(outTask->status, "Installing", sizeof(outTask->status) - 1);
    } else if (total == 0 && transferred == 0) {
        strncpy(outTask->status, "Preparing", sizeof(outTask->status) - 1);
    } else {
        strncpy(outTask->status, "Downloading", sizeof(outTask->status) - 1);
        if (emaSpeed >= 1.0f) {
            outTask->speedBytesPerSec = (uint32_t)emaSpeed;
            if (total > transferred) {
                double remSec = (double)(total - transferred) / (double)emaSpeed;
                outTask->etaSeconds = (remSec > 8640000.0) ? -1 : (int32_t)remSec;
            } else {
                outTask->etaSeconds = 0;
            }
        }
    }
    outTask->status[sizeof(outTask->status) - 1] = '\0';

    pthread_mutex_lock(&mutex);
    int upd = ResolveSlotIndexLocked(realId);
    if (upd >= 0) {
        bool becameCompleted = (isCompleted && strcmp(g_taskStatus[upd], "Completed") != 0);
        g_taskProgress[upd] = outTask->progress;
        taskErrorCodes[upd] = outTask->errorCode;
        if (isCompleted || progress.errorResult != 0) g_taskSpeedEma[upd] = 0.0f;
        strncpy(g_taskStatus[upd], outTask->status, 31);
        g_taskStatus[upd][31] = '\0';
        g_taskLastUpdate[upd] = (uint64_t)time(NULL);
        if (becameCompleted) SavePersistedTasksAndUnlock();
        else pthread_mutex_unlock(&mutex);
    } else {
        pthread_mutex_unlock(&mutex);
    }
    return true;
}

int Installer::UninstallGame(const char* titleId) {
    if (!Storm_IsValidTitleId(titleId)) return -1;
    pthread_mutex_lock(&s_appInstUtilMutex);
    int res = InitAppInstUtilLocked() ? sceAppInstUtilAppUnInstall(titleId) : -2;
    pthread_mutex_unlock(&s_appInstUtilMutex);
    if (res < 0) lastError = res;
    return res;
}

int Installer::UninstallPatch(const char* titleId) {
    if (!Storm_IsValidTitleId(titleId)) return -1;
    pthread_mutex_lock(&s_appInstUtilMutex);
    int res = InitAppInstUtilLocked() ? sceAppInstUtilAppUnInstallPat(titleId) : -2;
    pthread_mutex_unlock(&s_appInstUtilMutex);
    if (res < 0) lastError = res;
    return res;
}

int Installer::UninstallAddcont(const char* titleId, const char* contentId) {
    if (!Storm_IsValidTitleId(titleId) || !contentId || !contentId[0]) return -1;
    pthread_mutex_lock(&s_appInstUtilMutex);
    int res = InitAppInstUtilLocked() ? sceAppInstUtilAppUnInstallAddcont(titleId, contentId) : -2;
    pthread_mutex_unlock(&s_appInstUtilMutex);
    if (res < 0) lastError = res;
    return res;
}

int Installer::UninstallTheme(const char* contentId) {
    if (!contentId || !contentId[0]) return -1;
    pthread_mutex_lock(&s_appInstUtilMutex);
    int res = InitAppInstUtilLocked() ? sceAppInstUtilAppUnInstallTheme(contentId) : -2;
    pthread_mutex_unlock(&s_appInstUtilMutex);
    if (res < 0) lastError = res;
    return res;
}

bool Installer::AppExists(const char* titleId) {
    if (!Storm_IsValidTitleId(titleId)) return false;
    int exists = 0;
    pthread_mutex_lock(&s_appInstUtilMutex);
    int res = InitAppInstUtilLocked() ? sceAppInstUtilAppExists(titleId, &exists) : -2;
    pthread_mutex_unlock(&s_appInstUtilMutex);
    return (res >= 0 && exists != 0);
}

int64_t Installer::GetAppSize(const char* titleId) {
    if (!Storm_IsValidTitleId(titleId)) return -1;
    uint64_t size = 0;
    pthread_mutex_lock(&s_appInstUtilMutex);
    int res = InitAppInstUtilLocked() ? sceAppInstUtilAppGetSize(titleId, &size) : -2;
    pthread_mutex_unlock(&s_appInstUtilMutex);
    if (res < 0) {
        lastError = res;
        return res;
    }
    return (int64_t)size;
}
