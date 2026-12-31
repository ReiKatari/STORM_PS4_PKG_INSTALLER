#pragma once

// Fix for OpenOrbis/FreeBSD headers on Windows/clang environment
#define _BSD_SOURCE
#include <sys/types.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifndef APP_VERSION
#define APP_VERSION "2.2.0"
#endif

// External log & shared deduplicated utility helpers
#ifdef __cplusplus
extern "C" {
#endif
    void Log(const char* fmt, ...);
    void Storm_ShowNotification(const char* text);
    void Storm_JsonEscape(const char* src, char* dst, size_t dstSize);
    void Storm_AppendSnprintf(char* buf, size_t cap, int* pos, const char* fmt, ...);
    void Storm_SanitizeTitle(char* str);
    void Storm_SanitizeTitleCopy(const char* src, char* dst, size_t dstSize);
    bool Storm_IsValidTitleId(const char* tid);
    bool Storm_IsValidContentId(const char* cid);
    bool Storm_IsValidHttpUrl(const char* url);
#ifdef __cplusplus
}
#endif

// Manually define BSD types if likely missing
#ifndef _USHORT_DECLARED
typedef unsigned short u_short;
#define _USHORT_DECLARED
#endif

#ifndef _UINT_DECLARED
typedef unsigned int u_int;
#define _UINT_DECLARED
#endif

// Forward declare nanosleep if needed to satisfy libc++
#ifdef __cplusplus
extern "C" {
#endif
    int nanosleep(const struct timespec *req, struct timespec *rem);
#ifdef __cplusplus
}
#endif
