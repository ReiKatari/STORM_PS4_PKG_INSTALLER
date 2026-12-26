// libjbc.cpp - Dynamic loading of libjbc.prx
#include "../include/libjbc.h"
#include <orbis/libkernel.h>
#include <pthread.h>
#include <string.h>

// Global function pointers
jbc_get_cred_t jbc_get_cred = nullptr;
jbc_jailbreak_cred_t jbc_jailbreak_cred = nullptr;
jbc_set_cred_t jbc_set_cred = nullptr;

static int libjbc_handle = -1;
static pthread_mutex_t s_jbcMutex = PTHREAD_MUTEX_INITIALIZER;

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
        return 0;  // Already loaded and resolved
    }

    // Load libjbc.prx once from sce_module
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
