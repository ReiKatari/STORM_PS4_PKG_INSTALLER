// libjbc.cpp - GoldHEN SDK syscall 500 jailbreak (FW 5.05-14.05+) + legacy libjbc.prx fallback
#include "../include/libjbc.h"
#include "../include/Common.h"
#include <orbis/libkernel.h>
#include <dlfcn.h>
#include <pthread.h>
#include <string.h>
#include <dirent.h>
#include <signal.h>
#include <setjmp.h>
#include <sys/stat.h>

// Global function pointers for legacy libjbc.prx
jbc_get_cred_t jbc_get_cred = nullptr;
jbc_jailbreak_cred_t jbc_jailbreak_cred = nullptr;
jbc_set_cred_t jbc_set_cred = nullptr;

// Exact GoldHEN_Plugins_SDK ABI (GoldHEN/GoldHEN_Plugins_SDK include/GoldHEN.h)
struct goldhen_jailbreak_backup {
    uint32_t cr_uid;
    uint32_t cr_ruid;
    uint32_t cr_rgid;
    uint32_t cr_groups;
    uint64_t cr_paid;
    uint64_t cr_caps[2];
    void* cr_prison;
    void* fd_cdir;
    void* fd_jdir;
    void* fd_rdir;
};

#define GOLDHEN_SYSCALL_SDK_CMD      500
#define GOLDHEN_SDK_CMD_VERSION      0
#define GOLDHEN_SDK_CMD_JAILBREAK    2
#define GOLDHEN_SDK_CMD_UNJAILBREAK  3

static int libjbc_handle = -1;
static pthread_mutex_t s_jbcMutex = PTHREAD_MUTEX_INITIALIZER;
static struct goldhen_jailbreak_backup s_ghBackup;
static bool s_ghElevated = false;
static struct jbc_cred s_jbcOrigCred;
static bool s_jbcElevated = false;
static const char* s_escapeMethod = "sandboxed";

typedef int64_t (*orbis_syscall_fn_t)(int64_t, ...);
static orbis_syscall_fn_t s_libkernelSyscall = nullptr;
static bool s_libkernelSyscallResolved = false;

static orbis_syscall_fn_t ResolveLibkernelSyscall() {
    if (s_libkernelSyscallResolved) return s_libkernelSyscall;
    s_libkernelSyscallResolved = true;
    void* sym = dlsym(RTLD_DEFAULT, "syscall");
    if (!sym) {
        int h = sceKernelLoadStartModule("/system/common/lib/libkernel.sprx", 0, nullptr, 0, nullptr, nullptr);
        if (h >= 0) {
            sceKernelDlsym(h, "syscall", &sym);
        }
    }
    s_libkernelSyscall = (orbis_syscall_fn_t)sym;
    return s_libkernelSyscall;
}

static sigjmp_buf s_jbcSigsysJmp;
static volatile sig_atomic_t s_jbcInSigsysProbe = 0;

static void JbcSigsysHandler(int sig) {
    (void)sig;
    if (s_jbcInSigsysProbe) {
        siglongjmp(s_jbcSigsysJmp, 1);
    }
}

// Route syscalls through libkernel.sprx with SIGSYS guard so non-GoldHEN environments (PS4HEN/Mira/HenVTX) never trap.
static int64_t StormOrbisSyscall3(int64_t num, int64_t a1, int64_t a2, int64_t a3) {
    orbis_syscall_fn_t fn = ResolveLibkernelSyscall();
    if (!fn) return -ENOSYS;
    struct sigaction saNew, saOld;
    memset(&saNew, 0, sizeof(saNew));
    saNew.sa_handler = JbcSigsysHandler;
    sigemptyset(&saNew.sa_mask);
    int saInstalled = (sigaction(SIGSYS, &saNew, &saOld) == 0);
    int64_t res = -ENOSYS;
    if (saInstalled) {
        s_jbcInSigsysProbe = 1;
        if (sigsetjmp(s_jbcSigsysJmp, 1) == 0) {
            res = fn(num, a1, a2, a3);
        } else {
            res = -ENOSYS;
        }
        s_jbcInSigsysProbe = 0;
        sigaction(SIGSYS, &saOld, nullptr);
    } else {
        res = fn(num, a1, a2, a3);
    }
    return res;
}

static bool ProbeRealUserFs() {
    struct stat st;
    if (stat("/user/appmeta", &st) == 0 && S_ISDIR(st.st_mode)) return true;
    if (stat("/user/home", &st) == 0 && S_ISDIR(st.st_mode)) return true;
    return false;
}

static void jbc_cleanup_locked() {
    jbc_get_cred = nullptr;
    jbc_jailbreak_cred = nullptr;
    jbc_set_cred = nullptr;
    if (libjbc_handle >= 0) {
        sceKernelStopUnloadModule(libjbc_handle, 0, nullptr, 0, nullptr, nullptr);
        libjbc_handle = -1;
    }
}

int jbc_init() {
    pthread_mutex_lock(&s_jbcMutex);
    if (libjbc_handle >= 0 && jbc_get_cred && jbc_jailbreak_cred && jbc_set_cred) {
        pthread_mutex_unlock(&s_jbcMutex);
        return 0;
    }

    int h = sceKernelLoadStartModule("/app0/sce_module/libjbc.prx", 0, nullptr, 0, nullptr, nullptr);
    if (h < 0) {
        jbc_cleanup_locked();
        pthread_mutex_unlock(&s_jbcMutex);
        return h;
    }
    libjbc_handle = h;

    int ret = sceKernelDlsym(libjbc_handle, "jbc_get_cred", (void**)&jbc_get_cred);
    if (ret < 0 || !jbc_get_cred) {
        jbc_cleanup_locked();
        pthread_mutex_unlock(&s_jbcMutex);
        return ret < 0 ? ret : -1;
    }

    ret = sceKernelDlsym(libjbc_handle, "jbc_jailbreak_cred", (void**)&jbc_jailbreak_cred);
    if (ret < 0 || !jbc_jailbreak_cred) {
        jbc_cleanup_locked();
        pthread_mutex_unlock(&s_jbcMutex);
        return ret < 0 ? ret : -1;
    }

    ret = sceKernelDlsym(libjbc_handle, "jbc_set_cred", (void**)&jbc_set_cred);
    if (ret < 0 || !jbc_set_cred) {
        jbc_cleanup_locked();
        pthread_mutex_unlock(&s_jbcMutex);
        return ret < 0 ? ret : -1;
    }

    pthread_mutex_unlock(&s_jbcMutex);
    return 0;
}

int jbc_escape_sandbox() {
    pthread_mutex_lock(&s_jbcMutex);

    if (s_ghElevated || s_jbcElevated) {
        pthread_mutex_unlock(&s_jbcMutex);
        return 0;
    }

    // 1. Check if process already has full root filesystem visibility
    if (ProbeRealUserFs()) {
        s_escapeMethod = "pre_escaped";
        pthread_mutex_unlock(&s_jbcMutex);
        Log("Sandbox: already escaped (/user/appmeta accessible)");
        return 0;
    }

    // 2. Primary: GoldHEN SDK syscall 500 (ONLY probe if /data/GoldHEN exists to avoid SIGSYS on non-GoldHEN HENs)
    DIR* ghDir = opendir("/data/GoldHEN");
    if (ghDir) {
        closedir(ghDir);
        int64_t ghVer = StormOrbisSyscall3(GOLDHEN_SYSCALL_SDK_CMD, GOLDHEN_SDK_CMD_VERSION, 0, 0);
        Log("Sandbox: GoldHEN sys_sdk_version() = 0x%llX", (unsigned long long)ghVer);
        if (ghVer >= 0x100 && ghVer < 0x1000000) {
            memset(&s_ghBackup, 0, sizeof(s_ghBackup));
            int64_t jbRet = StormOrbisSyscall3(
                GOLDHEN_SYSCALL_SDK_CMD,
                GOLDHEN_SDK_CMD_JAILBREAK,
                (int64_t)(uintptr_t)&s_ghBackup,
                0);
            Log("Sandbox: GoldHEN sys_sdk_jailbreak() = %lld (fsOk=%d)",
                (long long)jbRet, ProbeRealUserFs() ? 1 : 0);
            if (jbRet == 0) {
                s_ghElevated = true;
                s_escapeMethod = "goldhen_sdk";
                pthread_mutex_unlock(&s_jbcMutex);
                return 0;
            }
        }
    }
    pthread_mutex_unlock(&s_jbcMutex);

    // 3. Fallback: legacy libjbc.prx for non-GoldHEN environments (PS4HEN / Mira / older FW)
    int initRet = jbc_init();
    Log("Sandbox: legacy jbc_init() = %d", initRet);
    if (initRet >= 0 && jbc_get_cred && jbc_jailbreak_cred && jbc_set_cred) {
        struct jbc_cred cred, orig_cred;
        memset(&cred, 0, sizeof(cred));
        int gc = jbc_get_cred(&cred);
        if (gc == 0) {
            orig_cred = cred;
            int jb = jbc_jailbreak_cred(&cred);
            if (jb == 0) {
                int sc = jbc_set_cred(&cred);
                if (sc == 0) {
                    pthread_mutex_lock(&s_jbcMutex);
                    s_jbcOrigCred = orig_cred;
                    s_jbcElevated = true;
                    s_escapeMethod = "libjbc";
                    pthread_mutex_unlock(&s_jbcMutex);
                    Log("Sandbox: legacy libjbc jailbreak applied (fsOk=%d)", ProbeRealUserFs() ? 1 : 0);
                    return 0;
                }
                jbc_set_cred(&orig_cred);
                Log("Sandbox: legacy jbc_set_cred failed (%d) - rolled back", sc);
                return sc;
            }
            Log("Sandbox: legacy jbc_jailbreak_cred failed (%d)", jb);
            return jb;
        }
        Log("Sandbox: legacy jbc_get_cred failed (%d)", gc);
        return gc;
    }

    pthread_mutex_lock(&s_jbcMutex);
    s_escapeMethod = ProbeRealUserFs() ? "pre_escaped" : "sandboxed";
    pthread_mutex_unlock(&s_jbcMutex);
    return initRet < 0 ? initRet : -1;
}

void jbc_restore_sandbox() {
    pthread_mutex_lock(&s_jbcMutex);
    if (s_ghElevated) {
        int64_t ret = StormOrbisSyscall3(
            GOLDHEN_SYSCALL_SDK_CMD,
            GOLDHEN_SDK_CMD_UNJAILBREAK,
            (int64_t)(uintptr_t)&s_ghBackup,
            0);
        Log("Sandbox: GoldHEN sys_sdk_unjailbreak() = %lld", (long long)ret);
        s_ghElevated = false;
    } else if (s_jbcElevated && jbc_set_cred) {
        jbc_set_cred(&s_jbcOrigCred);
        s_jbcElevated = false;
        Log("Sandbox: legacy libjbc credentials restored");
    }
    s_escapeMethod = "sandboxed";
    pthread_mutex_unlock(&s_jbcMutex);
}

bool jbc_is_sandbox_escaped() {
    return ProbeRealUserFs();
}

const char* jbc_get_method() {
    pthread_mutex_lock(&s_jbcMutex);
    const char* m = s_escapeMethod ? s_escapeMethod : "sandboxed";
    pthread_mutex_unlock(&s_jbcMutex);
    return m;
}
