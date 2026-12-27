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

static void JsonEscape(const char* src, char* dst, size_t dstSize) {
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
        } else if (c < 0x20) {
            continue;
        } else {
            dst[o++] = (char)c;
        }
    }
    dst[o] = '\0';
}

static float g_taskProgress[MAX_TASKS];
static char g_taskStatus[MAX_TASKS][32];
static uint64_t g_taskLastUpdate[MAX_TASKS];
static uint64_t g_taskTransferredOffset[MAX_TASKS];
static uint64_t g_taskLastTransferred[MAX_TASKS];
static int s_pendingCounter = 0;
static int s_iconCounter = 0;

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

static bool InitAppInstUtil() {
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

static void SanitizeTitle(char* str) {
    if (!str) return;
    int len = (int)strlen(str);
    for (int i = 0; i < len; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c < 32 && c != 0) str[i] = ' ';
    }
    while (len > 0 && str[len - 1] == ' ') {
        str[--len] = '\0';
    }
}

static uint64_t GetDirSizeShallow(const char* path, int* outFileCount) {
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
        if (stat(child, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                int subFiles = 0;
                total += GetDirSizeShallow(child, &subFiles);
                files += subFiles;
            } else {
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

    memset(activeTaskIds, 0, sizeof(activeTaskIds));
    memset(reservedTaskIds, 0, sizeof(reservedTaskIds));
    memset(taskCancelled, 0, sizeof(taskCancelled));
    memset(taskTitles, 0, sizeof(taskTitles));
    memset(taskTitleIds, 0, sizeof(taskTitleIds));
    memset(taskIcons, 0, sizeof(taskIcons));
    memset(taskCategories, 0, sizeof(taskCategories));
    memset(taskUrls, 0, sizeof(taskUrls));
    memset(taskTotalSizes, 0, sizeof(taskTotalSizes));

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

static pthread_mutex_t s_appInstUtilMutex = PTHREAD_MUTEX_INITIALIZER;

static void AppendSnprintf(char* buf, size_t cap, int* pos, const char* fmt, ...) {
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

bool Installer::Init() {
    int rc;
    Log("Installer::Init() starting (STORM PS4 PKG INSTALLER 2.1.4)...");

    // Non-fatal libjbc jailbreak: works smoothly on FW 5.05-11.00 and falls back gracefully
    // to GoldHEN / HEN already-elevated privileges on FW 12.00-14.05+.
    jbcResult = jbc_init();
    Log("jbc_init() = %d", jbcResult);
    if (jbcResult >= 0 && jbc_get_cred && jbc_jailbreak_cred && jbc_set_cred) {
        struct jbc_cred cred, orig_cred;
        memset(&cred, 0, sizeof(cred));
        int gc = jbc_get_cred(&cred);
        if (gc == 0) {
            orig_cred = cred;
            int jb = jbc_jailbreak_cred(&cred);
            if (jb == 0) {
                int sc = jbc_set_cred(&cred);
                if (sc != 0) {
                    jbc_set_cred(&orig_cred);
                }
                Log("jbc jailbreak applied (jb=%d, set=%d)", jb, sc);
            } else {
                Log("jbc_jailbreak_cred failed (ret=%d) - continuing with HEN privileges", jb);
            }
        } else {
            Log("jbc_get_cred skipped (ret=%d) - continuing with HEN privileges", gc);
        }
    } else {
        Log("libjbc unavailable - continuing with GoldHEN/HEN privileges");
    }

    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal((OrbisSysModuleInternal)0x0096); // AppInstUtil
    rc = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_BGFT);
    moduleLoadResult = rc;
    Log("BGFT module = 0x%08X", rc);

    InitAppInstUtil();

    rc = sceUserServiceInitialize(NULL);
    Log("UserService = 0x%08X", rc);

    userId = 1;
    rc = sceUserServiceGetInitialUser(&userId);
    if (rc < 0 || userId < 0) {
        userId = 1;
    }

    OrbisBgftInitParams bgftInit;
    memset(&bgftInit, 0, sizeof(bgftInit));
    static char bgftHeap[8 * 1024 * 1024];
    bgftInit.heap = bgftHeap;
    bgftInit.heapSize = sizeof(bgftHeap);

    rc = sceBgftServiceIntInit(&bgftInit);
    Log("BGFT IntInit = 0x%08X", rc);
    if (rc < 0) {
        lastError = rc;
        return false;
    }

    initialized = true;
    CleanupOrphanedTempFiles("/user/app/sppi_temp");
    Log("Installer::Init() complete (userId=%d)", userId);
    return true;
}

void Installer::Term() {
    if (initialized) {
        sceBgftServiceIntTerm();
        sceUserServiceTerminate();
        initialized = false;
    }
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
        strncpy(taskTitles[j], taskTitles[j + 1], 63);
        strncpy(taskTitleIds[j], taskTitleIds[j + 1], 15);
        strncpy(taskIcons[j], taskIcons[j + 1], 255);
        taskTotalSizes[j] = taskTotalSizes[j + 1];
        taskUrls[j] = taskUrls[j + 1];
        strncpy(taskCategories[j], taskCategories[j + 1], 7);
        g_taskProgress[j] = g_taskProgress[j + 1];
        strncpy(g_taskStatus[j], g_taskStatus[j + 1], 31);
        g_taskLastUpdate[j] = g_taskLastUpdate[j + 1];
        g_taskTransferredOffset[j] = g_taskTransferredOffset[j + 1];
        g_taskLastTransferred[j] = g_taskLastTransferred[j + 1];
    }
    int last = activeTaskCount - 1;
    activeTaskIds[last] = 0;
    reservedTaskIds[last] = 0;
    taskCancelled[last] = false;
    taskUrls[last] = NULL;
    taskTotalSizes[last] = 0;
    g_taskProgress[last] = 0.0f;
    g_taskStatus[last][0] = '\0';
    g_taskLastUpdate[last] = 0;
    g_taskTransferredOffset[last] = 0;
    g_taskLastTransferred[last] = 0;
    activeTaskCount--;
}

int Installer::ReserveInstallSlot(const char* url, const char* defaultTitle, uint64_t senderSize, bool overwrite) {
    if (!url || !initialized || strlen(url) > 2040) return -1;

    pthread_mutex_lock(&mutex);
    if (activeTaskCount >= MAX_TASKS) {
        pthread_mutex_unlock(&mutex);
        return -2;
    }

    if (!overwrite) {
        for (int i = 0; i < activeTaskCount; i++) {
            if (taskUrls[i] && strcmp(taskUrls[i], url) == 0) {
                int existingId = activeTaskIds[i];
                pthread_mutex_unlock(&mutex);
                return existingId;
            }
        }
    }

    int reservedTaskId = 80000 + (++s_pendingCounter);
    int idx = activeTaskCount;
    activeTaskIds[idx] = reservedTaskId;
    reservedTaskIds[idx] = reservedTaskId;
    taskCancelled[idx] = false;
    strncpy(taskTitles[idx], (defaultTitle && defaultTitle[0]) ? defaultTitle : "Preparing...", 63);
    taskTitles[idx][63] = '\0';
    strncpy(taskTitleIds[idx], "Pending", 15);
    taskIcons[idx][0] = '\0';
    strncpy(taskCategories[idx], "gd", 7);
    taskTotalSizes[idx] = senderSize;
    taskUrls[idx] = strdup(url);

    g_taskProgress[idx] = 0.0f;
    strncpy(g_taskStatus[idx], "Preparing...", 31);
    g_taskLastUpdate[idx] = (uint64_t)time(NULL);
    g_taskTransferredOffset[idx] = 0;
    g_taskLastTransferred[idx] = 0;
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
    char probeTitle[64] = {0};
    char probeCid[48] = {0};
    int64_t headSize = 0;

    if (HttpHelper_ExtractPkgInfo(url, probeCid, sizeof(probeCid), probeTitle, sizeof(probeTitle), (senderSize > 0) ? NULL : &headSize)) {
        if (probeSize == 0 && headSize > 0) probeSize = headSize;
    }

    bool smallFile = (probeSize > 0 && probeSize < 1024);

    char realContentId[48] = {0};
    char realTitle[64] = {0};
    char iconPath[256] = {0};
    char titleId[16] = {0};
    char category[8] = {0};
    int64_t fileSize = probeSize;

    if (strlen(probeTitle) > 0) strncpy(realTitle, probeTitle, 63);

    pthread_mutex_lock(&mutex);
    int myIconId = 90000 + (++s_iconCounter);
    pthread_mutex_unlock(&mutex);

    bool infoOk = false;
    if (fileSize == 0 || fileSize >= 1024) {
        infoOk = PkgUtils::GetTitleAndIcon(url, realTitle, 63, iconPath, 255, titleId, 15, category, 4, realContentId, 47, myIconId);
    }

    if (strlen(realTitle) == 0) {
        if (strlen(probeTitle) > 0) strncpy(realTitle, probeTitle, 63);
        else if (defaultTitle && strlen(defaultTitle) > 0) strncpy(realTitle, defaultTitle, 63);
        else strncpy(realTitle, "Package", 63);
    }
    if (strlen(category) == 0) {
        strcpy(category, smallFile ? "ac" : "gd");
    }
    if (strcasestr_custom(url, "THEME") || (realTitle[0] && strcasestr_custom(realTitle, "THEME"))) {
        strcpy(category, "THEME");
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

    // Properly release reserved slot if already installed (unless overwrite is requested)
    if (!smallFile && infoOk && isValidTitleId && !allowReinstall && !overwrite && AppExists(titleId)) {
        Log("App %s already installed (%s) - freeing slot %d", titleId, category, reservedTaskId);
        pthread_mutex_lock(&mutex);
        RemoveSlotLocked(reservedTaskId);
        pthread_mutex_unlock(&mutex);
        return -10;
    }
    if (overwrite && isValidTitleId && AppExists(titleId)) {
        Log("Overwrite enabled for installed app %s (%s) - continuing", titleId, category);
    }

    SanitizeTitle(realTitle);
    if (strlen(probeTitle) > 0) SanitizeTitle(probeTitle);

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
        strncpy(taskTitles[myIndex], finalTitle, 63);
        taskTitles[myIndex][63] = '\0';
        strncpy(taskTitleIds[myIndex], titleId, 15);
        strncpy(taskIcons[myIndex], iconPath, 255);
        strncpy(taskCategories[myIndex], category, 7);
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

        if (fileSize > 0 && (uint64_t)fileSize < 0xFFFFFFFFULL) {
            param.packageSize = (uint32_t)fileSize;
        } else {
            param.packageSize = 0;
        }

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
    }

    if (res >= 0 && bgftUsed) {
        int startRes = sceBgftServiceDownloadStartTask(taskId);
        if (startRes >= 0) {
            pthread_mutex_lock(&mutex);
            int idx = ResolveSlotIndexLocked(reservedTaskId);
            if (idx >= 0) {
                activeTaskIds[idx] = taskId;
                // Preserve reservedTaskIds[idx] so SENDER's original ID stays resolvable!
                strncpy(g_taskStatus[idx], "Downloading", 31);
                g_taskLastUpdate[idx] = (uint64_t)time(NULL);
            }
            pthread_mutex_unlock(&mutex);
            return taskId;
        } else {
            sceBgftServiceIntDownloadUnregisterTask(taskId);
            res = startRes;
        }
    }

    // Fallback: direct local download + sceAppInstUtilAppInstallPkg (requires known fileSize <= 256 MB + pre-flight free space)
    bool allowLocalFallback = fileSize > 0
        && (uint64_t)fileSize <= (256ULL * 1024 * 1024)
        && SystemInfo_CheckHasEnoughSpace((uint64_t)fileSize, 256ULL * 1024 * 1024);
    if (allowLocalFallback && (smallFile || res < 0)) {
        const char* tempDir = "/user/app/sppi_temp";
        mkdir(tempDir, 0777);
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
                bool appInstReady = InitAppInstUtil();
                if (appInstReady) {
                    sync();
                    res = sceAppInstUtilAppInstallPkg(localPath, NULL);
                }
                pthread_mutex_unlock(&s_appInstUtilMutex);
                if (appInstReady && res >= 0) {
                    int fakeId = 10000 + myIconId;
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
            snprintf(g_taskStatus[i], 31, "Err:0x%X", (unsigned int)res);
            g_taskLastUpdate[i] = (uint64_t)time(NULL);
            break;
        }
    }
    pthread_mutex_unlock(&mutex);
    return res;
}

int Installer::Install(const char* url, const char* defaultTitle, uint64_t senderSize, bool overwrite) {
    int slot = ReserveInstallSlot(url, defaultTitle, senderSize, overwrite);
    if (slot < 0) return slot;
    if (slot < 80000) return slot; // Duplicate existing task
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
    char displayTitle[64];
    strncpy(displayTitle, baseName, sizeof(displayTitle) - 1);
    displayTitle[sizeof(displayTitle) - 1] = '\0';
    SanitizeTitle(displayTitle);

    pthread_mutex_lock(&mutex);
    int localTaskId = 20000 + (++s_iconCounter);
    if (activeTaskCount < MAX_TASKS) {
        int idx = activeTaskCount++;
        activeTaskIds[idx] = localTaskId;
        reservedTaskIds[idx] = localTaskId;
        taskCancelled[idx] = false;
        strncpy(taskTitles[idx], displayTitle, 63);
        taskTitles[idx][63] = '\0';
        strncpy(taskTitleIds[idx], titleId, 15);
        taskTitleIds[idx][15] = '\0';
        taskIcons[idx][0] = '\0';
        strncpy(taskCategories[idx], "gd", 7);
        taskCategories[idx][7] = '\0';
        taskTotalSizes[idx] = (fsize > 0) ? (uint64_t)fsize : 0;
        taskUrls[idx] = strdup(localPath);
        g_taskProgress[idx] = 0.0f;
        strncpy(g_taskStatus[idx], "Installing", 31);
        g_taskLastUpdate[idx] = (uint64_t)time(NULL);
        g_taskTransferredOffset[idx] = 0;
        g_taskLastTransferred[idx] = 0;
    } else {
        pthread_mutex_unlock(&mutex);
        return -4;
    }
    pthread_mutex_unlock(&mutex);

    Log("InstallLocalPkg: installing %s (taskId=%d size=%lld)", localPath, localTaskId, (long long)fsize);
    if (!InitAppInstUtil()) {
        pthread_mutex_lock(&mutex);
        for (int i = 0; i < activeTaskCount; i++) {
            if (activeTaskIds[i] == localTaskId) {
                strncpy(g_taskStatus[i], "Err:AppInst", 31);
                g_taskLastUpdate[i] = (uint64_t)time(NULL);
                break;
            }
        }
        pthread_mutex_unlock(&mutex);
        return -5;
    }

    sync();
    pthread_mutex_lock(&s_appInstUtilMutex);
    int res = sceAppInstUtilAppInstallPkg(localPath, NULL);
    pthread_mutex_unlock(&s_appInstUtilMutex);
    Log("InstallLocalPkg: sceAppInstUtilAppInstallPkg(%s) = 0x%08X", localPath, res);

    pthread_mutex_lock(&mutex);
    for (int i = 0; i < activeTaskCount; i++) {
        if (activeTaskIds[i] == localTaskId) {
            if (res >= 0) {
                strncpy(g_taskStatus[i], "Installed (Local)", 31);
                g_taskProgress[i] = 1.0f;
            } else {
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
    strncpy(taskTitles[idx], title ? title : "Unknown", 63);
    taskTitles[idx][63] = '\0';
    strncpy(taskTitleIds[idx], titleId ? titleId : "Unknown", 15);
    taskTitleIds[idx][15] = '\0';
    strncpy(taskIcons[idx], iconPath ? iconPath : "", 255);
    taskIcons[idx][255] = '\0';
    strncpy(taskCategories[idx], category ? category : "gd", 7);
    taskCategories[idx][7] = '\0';
    taskTotalSizes[idx] = totalSize;
    g_taskProgress[idx] = 0.0f;
    strncpy(g_taskStatus[idx], "Pending", 31);
    g_taskLastUpdate[idx] = (uint64_t)time(NULL);
    g_taskTransferredOffset[idx] = 0;
    g_taskLastTransferred[idx] = 0;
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
    if (!titleId || !outBuf || bufSize < 256) return -1;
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

    char escTitle[256];
    JsonEscape(title, escTitle, sizeof(escTitle));
    int64_t appSize = GetAppSize(titleId);
    if (appSize < 0) appSize = 0;

    int pos = 0;
    const size_t bodyLimit = (bufSize > 32) ? (bufSize - 32) : bufSize;
    AppendSnprintf(outBuf, bodyLimit, &pos,
        "{\"revision\":\"2.1.4\",\"app\":{\"titleId\":\"%s\",\"title\":\"%s\",\"version\":\"%s\",\"sizeBytes\":%llu},\"components\":[",
        tid, escTitle, ver, (unsigned long long)appSize);

    // Base game
    AppendSnprintf(outBuf, bodyLimit, &pos,
        "{\"kind\":\"game\",\"componentId\":\"%s\",\"title\":\"%s\",\"version\":\"%s\",\"sizeBytes\":%llu}",
        tid, escTitle, ver, (unsigned long long)appSize);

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
    if (hasPatch && (size_t)pos + 160 < bodyLimit) {
        const char* pv = patchVer[0] ? patchVer : ver;
        AppendSnprintf(outBuf, bodyLimit, &pos,
            ",{\"kind\":\"patch\",\"componentId\":\"%s-PATCH\",\"title\":\"Update %s\",\"version\":\"%s\",\"sizeBytes\":0}",
            tid, pv, pv);
    }

    // DLCs scan
    const char* dlcRoots[2] = { "/user/addcont", "/mnt/ext0/user/addcont" };
    for (int r = 0; r < 2; r++) {
        char dlcDir[256];
        snprintf(dlcDir, sizeof(dlcDir), "%s/%s", dlcRoots[r], tid);
        DIR* d = opendir(dlcDir);
        if (!d) continue;
        struct dirent* e;
        while ((e = readdir(d)) != NULL && (size_t)pos + 180 < bodyLimit) {
            if (e->d_name[0] == '.') continue;
            AppendSnprintf(outBuf, bodyLimit, &pos,
                ",{\"kind\":\"dlc\",\"componentId\":\"%s\",\"title\":\"DLC %s\",\"sizeBytes\":0}",
                e->d_name, e->d_name);
        }
        closedir(d);
    }

    AppendSnprintf(outBuf, bufSize, &pos, "],\"next\":null}\n");
    return pos;
}

int Installer::BuildSavesListJson(char* outBuf, size_t bufSize) {
    if (!outBuf || bufSize < 256) return -1;
    int pos = 0;
    const size_t bodyLimit = (bufSize > 32) ? (bufSize - 32) : bufSize;
    AppendSnprintf(outBuf, bodyLimit, &pos, "{\"status\":\"success\",\"users\":[");
    bool firstUser = true;

    DIR* homeDir = opendir("/user/home");
    if (homeDir) {
        struct dirent* ue;
        while ((ue = readdir(homeDir)) != NULL && (size_t)pos + 512 < bodyLimit) {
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
                SanitizeTitle(username);
            }
            if (username[0] == '\0') strncpy(username, ue->d_name, sizeof(username) - 1);

            char escUser[128];
            JsonEscape(username, escUser, sizeof(escUser));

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

            if (!firstUser) AppendSnprintf(outBuf, bodyLimit, &pos, ",");
            firstUser = false;
            AppendSnprintf(outBuf, bodyLimit, &pos,
                "{\"userId\":\"%s\",\"username\":\"%s\",\"accountId\":\"%s\",\"saves\":[",
                ue->d_name, escUser, accountIdHex);

            char saveRoot[300];
            snprintf(saveRoot, sizeof(saveRoot), "%s/savedata", userPath);
            DIR* sd = opendir(saveRoot);
            bool firstSave = true;
            if (sd) {
                struct dirent* se;
                while ((se = readdir(sd)) != NULL && (size_t)pos + 384 < bodyLimit) {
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
                    JsonEscape(gameTitle, escGame, sizeof(escGame));
                    int fileCount = 0;
                    uint64_t bytes = GetDirSizeShallow(saveDir, &fileCount);

                    if (!firstSave) AppendSnprintf(outBuf, bodyLimit, &pos, ",");
                    firstSave = false;
                    AppendSnprintf(outBuf, bodyLimit, &pos,
                        "{\"titleId\":\"%s\",\"title\":\"%s\",\"path\":\"%s\",\"files\":%d,\"sizeBytes\":%llu,\"mtime\":%llu}",
                        se->d_name, escGame, saveDir, fileCount,
                        (unsigned long long)bytes, (unsigned long long)sst.st_mtime);
                }
                closedir(sd);
            }
            AppendSnprintf(outBuf, bufSize, &pos, "]}");
        }
        closedir(homeDir);
    }

    AppendSnprintf(outBuf, bufSize, &pos, "]}\n");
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

    int res = sceBgftServiceDownloadPauseTask(realId);
    if (res < 0) lastError = res;
    else {
        pthread_mutex_lock(&mutex);
        int upd = ResolveSlotIndexLocked(realId);
        if (upd >= 0) {
            strncpy(g_taskStatus[upd], "Paused", 31);
            g_taskLastUpdate[upd] = (uint64_t)time(NULL);
        }
        pthread_mutex_unlock(&mutex);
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

    int res = sceBgftServiceDownloadResumeTask(realId);
    if (res < 0) lastError = res;
    else {
        pthread_mutex_lock(&mutex);
        int upd = ResolveSlotIndexLocked(realId);
        if (upd >= 0) {
            strncpy(g_taskStatus[upd], "Downloading", 31);
            g_taskLastUpdate[upd] = (uint64_t)time(NULL);
        }
        pthread_mutex_unlock(&mutex);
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

    int res = sceBgftServiceDownloadStopTask(realId);
    if (res < 0) lastError = res;
    else {
        pthread_mutex_lock(&mutex);
        int upd = ResolveSlotIndexLocked(realId);
        if (upd >= 0) {
            strncpy(g_taskStatus[upd], "Stopped", 31);
            g_taskLastUpdate[upd] = (uint64_t)time(NULL);
        }
        pthread_mutex_unlock(&mutex);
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
        res = sceBgftServiceIntDownloadUnregisterTask(realId);
    }
    pthread_mutex_lock(&mutex);
    RemoveSlotLocked(realId);
    pthread_mutex_unlock(&mutex);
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
    pthread_mutex_unlock(&mutex);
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
    int res = sceBgftServiceDownloadFindTaskByContentId(contentId, (OrbisBgftTaskSubType)0, &taskId);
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
    uint64_t storedTotal = 0;
    float storedProgress = 0.0f;
    char storedStatus[32] = {0};

    pthread_mutex_lock(&mutex);
    internalIndex = ResolveSlotIndexLocked(taskId);
    if (internalIndex >= 0) {
        realId = activeTaskIds[internalIndex];
        resId = reservedTaskIds[internalIndex];
        storedTotal = taskTotalSizes[internalIndex];
        storedProgress = g_taskProgress[internalIndex];
        strncpy(storedStatus, g_taskStatus[internalIndex], sizeof(storedStatus) - 1);
    }
    pthread_mutex_unlock(&mutex);
    if (internalIndex < 0) return false;

    if (realId >= 10000) {
        outTask->taskId = realId;
        outTask->reservedTaskId = resId;
        outTask->totalSize = storedTotal;
        outTask->progress = storedProgress;
        strncpy(outTask->status, storedStatus, sizeof(outTask->status) - 1);
        outTask->status[sizeof(outTask->status) - 1] = '\0';
        return true;
    }

    OrbisBgftTaskProgress progress;
    memset(&progress, 0, sizeof(progress));
    int res = sceBgftServiceDownloadGetProgress(realId, &progress);
    if (res < 0) {
        if (res == (int)0x80990088 && storedProgress >= 0.95f) {
            outTask->taskId = realId;
            outTask->reservedTaskId = resId;
            outTask->totalSize = storedTotal;
            outTask->progress = 1.0f;
            strncpy(outTask->status, "Completed", sizeof(outTask->status) - 1);
            outTask->status[sizeof(outTask->status) - 1] = '\0';
            pthread_mutex_lock(&mutex);
            int upd = ResolveSlotIndexLocked(realId);
            if (upd >= 0) {
                g_taskProgress[upd] = 1.0f;
                strncpy(g_taskStatus[upd], "Completed", 31);
                g_taskLastUpdate[upd] = (uint64_t)time(NULL);
            }
            pthread_mutex_unlock(&mutex);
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

    if (isCompleted) {
        strncpy(outTask->status, "Completed", sizeof(outTask->status) - 1);
        outTask->progress = 1.0f;
    } else if (progress.errorResult != 0) {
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
    }
    outTask->status[sizeof(outTask->status) - 1] = '\0';

    pthread_mutex_lock(&mutex);
    int upd = ResolveSlotIndexLocked(realId);
    if (upd >= 0) {
        g_taskProgress[upd] = outTask->progress;
        strncpy(g_taskStatus[upd], outTask->status, 31);
        g_taskLastUpdate[upd] = (uint64_t)time(NULL);
    }
    pthread_mutex_unlock(&mutex);
    return true;
}

int Installer::UninstallGame(const char* titleId) {
    if (!titleId || !InitAppInstUtil()) return -2;
    int res = sceAppInstUtilAppUnInstall(titleId);
    if (res < 0) lastError = res;
    return res;
}

int Installer::UninstallPatch(const char* titleId) {
    if (!titleId || !InitAppInstUtil()) return -2;
    int res = sceAppInstUtilAppUnInstallPat(titleId);
    if (res < 0) lastError = res;
    return res;
}

int Installer::UninstallAddcont(const char* titleId, const char* contentId) {
    if (!titleId || !contentId || !InitAppInstUtil()) return -2;
    int res = sceAppInstUtilAppUnInstallAddcont(titleId, contentId);
    if (res < 0) lastError = res;
    return res;
}

int Installer::UninstallTheme(const char* contentId) {
    if (!contentId || !InitAppInstUtil()) return -2;
    int res = sceAppInstUtilAppUnInstallTheme(contentId);
    if (res < 0) lastError = res;
    return res;
}

bool Installer::AppExists(const char* titleId) {
    if (!titleId || !InitAppInstUtil()) return false;
    int exists = 0;
    int res = sceAppInstUtilAppExists(titleId, &exists);
    return (res >= 0 && exists != 0);
}

int64_t Installer::GetAppSize(const char* titleId) {
    if (!titleId || !InitAppInstUtil()) return -2;
    uint64_t size = 0;
    int res = sceAppInstUtilAppGetSize(titleId, &size);
    if (res < 0) {
        lastError = res;
        return res;
    }
    return (int64_t)size;
}
