// STORM PS4 PKG INSTALLER - GoldHEN Background PRX Daemon (storm_bg_daemon.prx)
// Runs inside SceShellUI without VideoOut or Pad dependencies, keeping LAN ports 12813/12800/12801 + UDP 12814 alive in background.

#include "../../include/Common.h"
#include "../../include/Installer.h"
#include "../../include/WebServer.h"
#include "../../include/HttpHelper.h"
#include "../../include/SystemInfo.h"
#include "../../include/Localization.h"
#include "../../include/ThreadHelper.h"

#include <orbis/libkernel.h>
#include <orbis/Sysmodule.h>
#include <orbis/_types/sysmodule.h>
#include <orbis/Net.h>
#include <orbis/NetCtl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <atomic>

#define DAEMON_PORT_PRIMARY 12813
#define DAEMON_PORT_RPI     12800
#define DAEMON_PORT_PKGFLOW 12801
#define DAEMON_LOG_PATH     "/data/sppi_daemon.log"
#define DAEMON_LOCK_PATH    "/data/sppi_daemon.lock"
#define DAEMON_LOG_MAX_SIZE (1024 * 1024)

static int s_logFd = -1;
static size_t s_logBytes = 0;
static pthread_mutex_t s_logMutex = PTHREAD_MUTEX_INITIALIZER;

static std::atomic<bool> s_daemonStarted(false);
static std::atomic<bool> s_daemonRunning(false);
static std::atomic<bool> s_ownsLockFile(false);
static bool s_hasMainThread = false;

static int s_netPoolId = -1;
static Installer* s_daemonInstaller = nullptr;
static pthread_t s_mainThread;

extern "C" void Log(const char* fmt, ...) {
    if (!fmt) return;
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
    if (s_logFd < 0) {
        s_logFd = open(DAEMON_LOG_PATH, O_WRONLY | O_CREAT | O_APPEND, 0666);
        if (s_logFd >= 0) {
            struct stat st;
            if (fstat(s_logFd, &st) == 0 && st.st_size > 0) {
                s_logBytes = (size_t)st.st_size;
            } else {
                s_logBytes = 0;
            }
        }
    }
    if (s_logFd >= 0) {
        if (s_logBytes + len > DAEMON_LOG_MAX_SIZE) {
            close(s_logFd);
            s_logFd = open(DAEMON_LOG_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0666);
            s_logBytes = 0;
        }
        if (s_logFd >= 0) {
            ssize_t written = write(s_logFd, buf, len);
            if (written > 0) {
                s_logBytes += (size_t)written;
            }
        }
    }
    pthread_mutex_unlock(&s_logMutex);
}

static void QueryLocalIp(char* outIp, size_t outSize) {
    if (!outIp || outSize < 8) return;
    strncpy(outIp, "0.0.0.0", outSize - 1);
    outIp[outSize - 1] = '\0';

    OrbisNetCtlInfo info;
    memset(&info, 0, sizeof(info));
    if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &info) >= 0 && info.ip_address[0] != '\0') {
        strncpy(outIp, info.ip_address, outSize - 1);
        outIp[outSize - 1] = '\0';
    }
}

static void WritePidLockFile() {
    int fd = open(DAEMON_LOCK_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return;
    char pidBuf[32];
    int len = snprintf(pidBuf, sizeof(pidBuf), "%d\n", (int)getpid());
    if (len > 0) {
        ssize_t w = write(fd, pidBuf, (size_t)len);
        (void)w;
    }
    close(fd);
}

static void* DaemonWebServerThread(void* arg) {
    (void)arg;
    Log("DaemonWebServerThread started");
    while (s_daemonRunning.load(std::memory_order_acquire)) {
        WebServer_Process();
        Thread_Sleep(1);
    }
    Log("DaemonWebServerThread exiting");
    return nullptr;
}

static void* DaemonInstallWorkerThread(void* arg) {
    (void)arg;
    Log("DaemonInstallWorkerThread started");
    while (s_daemonRunning.load(std::memory_order_acquire)) {
        WebServer_ProcessInstallQueue();
        Thread_Sleep(50);
    }
    Log("DaemonInstallWorkerThread exiting");
    return nullptr;
}

static void* DaemonMainThread(void* arg) {
    (void)arg;
    Log("=== STORM BG DAEMON " APP_VERSION " starting in pid=%d ===", (int)getpid());

    if (WebServer_ProbeLocalDaemon(DAEMON_PORT_PRIMARY)) {
        Log("Daemon: port %d already served by active PRX daemon, skipping duplicate start", DAEMON_PORT_PRIMARY);
        return nullptr;
    }

    if (!s_daemonRunning.load(std::memory_order_acquire)) {
        return nullptr;
    }

    WritePidLockFile();
    s_ownsLockFile.store(true, std::memory_order_release);

    // Load only non-GUI sysmodules (no VideoOut, no Pad)
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_BGFT);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
#ifdef ORBIS_SYSMODULE_INTERNAL_NET_CTL
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET_CTL);
#endif
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);

    if (!s_daemonRunning.load(std::memory_order_acquire)) {
        return nullptr;
    }

    sceNetInit();
    s_netPoolId = sceNetPoolCreate("storm_bg_net", 2 * 1024 * 1024, 0);
    Log("Daemon: sceNetPoolCreate = %d", s_netPoolId);
    sceNetCtlInit();
    int httpRet = HttpHelper_Init(s_netPoolId);
    Log("Daemon: HttpHelper_Init = 0x%08X", httpRet);

    // Wait briefly (up to 2s) for network IP if SceShellUI is still booting, without blocking module_start
    char ipAddr[32] = "0.0.0.0";
    for (int i = 0; i < 8 && s_daemonRunning.load(std::memory_order_acquire); i++) {
        QueryLocalIp(ipAddr, sizeof(ipAddr));
        if (strcmp(ipAddr, "0.0.0.0") != 0) break;
        Thread_Sleep(250);
    }

    if (!s_daemonRunning.load(std::memory_order_acquire)) {
        return nullptr;
    }

    Localization_Init();
    SystemInfo_Init();

    s_daemonInstaller = new Installer();
    bool hasInst = s_daemonInstaller && s_daemonInstaller->Init();
    Log("Daemon: Installer::Init = %s", hasInst ? "OK" : "FAIL");

    WebServer_SetDaemonMode(true);
    WebServer_SetInstaller(s_daemonInstaller);
    WebServer_SetLocalIp(ipAddr);

    int srvRet = -1;
    while (s_daemonRunning.load(std::memory_order_acquire)) {
        srvRet = WebServer_Start(DAEMON_PORT_PRIMARY, DAEMON_PORT_RPI, DAEMON_PORT_PKGFLOW);
        if (srvRet == 0 && WebServer_IsPrimaryPortActive()) break;
        if (srvRet == 0) {
            // Release partial listeners so retry can bind primary :12813 cleanly
            WebServer_Stop();
            srvRet = -1;
        }
        Log("Daemon: primary port %d unavailable (%d), retrying in 2s while foreground app holds port...", DAEMON_PORT_PRIMARY, srvRet);
        for (int s = 0; s < 20 && s_daemonRunning.load(std::memory_order_acquire); s++) {
            Thread_Sleep(100);
        }
    }
    Log("Daemon: WebServer_Start = %d (ip=%s)", srvRet, ipAddr);
    if (srvRet != 0) {
        // Leave cleanup & s_daemonStarted reset solely to module_stop() to avoid unload race
        Log("Daemon: WebServer_Start stopped before primary bind (%d), exiting DaemonMainThread", srvRet);
        s_daemonRunning.store(false, std::memory_order_release);
        return nullptr;
    }

    pthread_t wsThread;
    pthread_t wkThread;
    bool wsSpawned = false;
    bool wkSpawned = false;

    if (s_daemonRunning.load(std::memory_order_acquire)) {
        pthread_attr_t wsAttr;
        pthread_attr_init(&wsAttr);
        pthread_attr_setstacksize(&wsAttr, 256 * 1024);
        if (pthread_create(&wsThread, &wsAttr, DaemonWebServerThread, nullptr) == 0) {
            wsSpawned = true;
        }
        pthread_attr_destroy(&wsAttr);

        pthread_attr_t wkAttr;
        pthread_attr_init(&wkAttr);
        pthread_attr_setstacksize(&wkAttr, 512 * 1024);
        if (pthread_create(&wkThread, &wkAttr, DaemonInstallWorkerThread, nullptr) == 0) {
            wkSpawned = true;
        }
        pthread_attr_destroy(&wkAttr);

        char notifyMsg[160];
        snprintf(notifyMsg, sizeof(notifyMsg), "STORM BG Daemon " APP_VERSION " - %s:%d", ipAddr, DAEMON_PORT_PRIMARY);
        Storm_ShowNotification(notifyMsg);
    }

    int ipRefreshTicks = 0;
    while (s_daemonRunning.load(std::memory_order_acquire)) {
        Thread_Sleep(100);
        ipRefreshTicks++;
        // Refresh IP periodically (every 2s while 0.0.0.0, every 10s once acquired)
        bool isUnassigned = (strcmp(ipAddr, "0.0.0.0") == 0);
        if ((isUnassigned && (ipRefreshTicks % 20) == 0) || (ipRefreshTicks % 100) == 0) {
            char newIp[32];
            QueryLocalIp(newIp, sizeof(newIp));
            if (strcmp(newIp, ipAddr) != 0) {
                strncpy(ipAddr, newIp, sizeof(ipAddr) - 1);
                ipAddr[sizeof(ipAddr) - 1] = '\0';
                WebServer_SetLocalIp(ipAddr);
                Log("Daemon: updated local IP -> %s", ipAddr);
            }
        }
    }

    WebServer_RequestStop();
    if (wsSpawned) pthread_join(wsThread, nullptr);
    if (wkSpawned) pthread_join(wkThread, nullptr);
    WebServer_Stop();

    Log("DaemonMainThread stopped cleanly");
    return nullptr;
}

extern "C" __attribute__((visibility("default")))
int32_t module_start(size_t argc, const void* args) {
    (void)argc;
    (void)args;

    bool expected = false;
    if (!s_daemonStarted.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return 0;
    }

    s_ownsLockFile.store(false, std::memory_order_release);
    s_daemonRunning.store(true, std::memory_order_release);
    s_hasMainThread = false;

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);
    pthread_attr_setstacksize(&attr, 256 * 1024);
    if (pthread_create(&s_mainThread, &attr, DaemonMainThread, nullptr) == 0) {
        s_hasMainThread = true;
    } else {
        s_daemonRunning.store(false, std::memory_order_release);
        s_daemonStarted.store(false, std::memory_order_release);
    }
    pthread_attr_destroy(&attr);
    return 0;
}

extern "C" __attribute__((visibility("default")))
int32_t module_stop(size_t argc, const void* args) {
    (void)argc;
    (void)args;

    if (!s_daemonStarted.load(std::memory_order_acquire)) {
        return 0;
    }

    s_daemonRunning.store(false, std::memory_order_release);
    WebServer_SetInstaller(nullptr);
    WebServer_RequestStop();
    WebServer_Stop();

    if (s_hasMainThread) {
        pthread_join(s_mainThread, nullptr);
        s_hasMainThread = false;
    }

    bool drained = WebServer_WaitForDrain(5000);
    if (drained && s_daemonInstaller) {
        delete s_daemonInstaller;
        s_daemonInstaller = nullptr;
    } else if (!drained) {
        Log("Daemon: WebServer_WaitForDrain timed out; skipping Installer delete to avoid UAF");
    }

    HttpHelper_Term();
    if (s_netPoolId >= 0) {
        sceNetPoolDestroy(s_netPoolId);
        s_netPoolId = -1;
    }

    if (s_ownsLockFile.exchange(false, std::memory_order_acq_rel)) {
        unlink(DAEMON_LOCK_PATH);
    }

    pthread_mutex_lock(&s_logMutex);
    if (s_logFd >= 0) {
        close(s_logFd);
        s_logFd = -1;
        s_logBytes = 0;
    }
    pthread_mutex_unlock(&s_logMutex);

    s_daemonStarted.store(false, std::memory_order_release);
    return 0;
}
