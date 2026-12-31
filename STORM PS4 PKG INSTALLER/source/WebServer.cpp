#include "../include/WebServer.h"
#include "../include/Common.h"
#include "../include/Installer.h"
#include "../include/SystemInfo.h"
#include "../include/HttpHelper.h"
#include "../include/libjbc.h"
#include "../include/Localization.h"
#include "../include/ThreadHelper.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <pthread.h>
#include <orbis/libkernel.h>
#include <orbis/Net.h>
#include <sys/socket.h>
#include <poll.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <atomic>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#define MAX_HTTP_BUF (64 * 1024)
#define INSTALL_QUEUE_MAX 64
#ifdef STORM_PRX_DAEMON
#define MAX_ACTIVE_CONNS 4
#else
#define MAX_ACTIVE_CONNS 8
#endif

static int s_serverSocketPrimary = -1;
static int s_serverSocketRpi = -1;
static int s_serverSocketPkgFlow = -1;
static int s_udpDiscoverySocket = -1;
static int s_primaryPort = 12813;
static int s_rpiPort = 12800;
static int s_pkgFlowPort = 12801;
static int s_discoveryPort = STORM_DISCOVERY_UDP_PORT;
static std::atomic<bool> s_running(false);
static std::atomic<bool> s_daemonMode(false);
static std::atomic<bool> s_primaryActive(false);
static std::atomic<bool> s_rpiActive(false);
static std::atomic<bool> s_pkgFlowActive(false);
static char s_localIp[32] = "0.0.0.0";
static char s_lastError[256] = {0};
static std::atomic<Installer*> s_installer(nullptr);
static pthread_mutex_t s_sockMutex = PTHREAD_MUTEX_INITIALIZER;

static pthread_mutex_t s_connMutex = PTHREAD_MUTEX_INITIALIZER;
static volatile int s_activeConns = 0;
#ifdef STORM_PRX_DAEMON
static int s_activeSocks[MAX_ACTIVE_CONNS] = { -1, -1, -1, -1 };
#else
static int s_activeSocks[MAX_ACTIVE_CONNS] = { -1, -1, -1, -1, -1, -1, -1, -1 };
#endif
static std::atomic<int> s_installerRefs(0);

static pthread_mutex_t s_senderMutex = PTHREAD_MUTEX_INITIALIZER;
static char s_lastSenderIp[32] = {0};
static int s_lastSenderHttpPort = 0;

static pthread_mutex_t s_diagMutex = PTHREAD_MUTEX_INITIALIZER;
static bool s_diagHasGraphics = false;
static int s_diagGraphicsError = 0;
static bool s_diagFirstFlipDone = false;
static uint32_t s_diagFrameCount = 0;
static int s_diagSplashRet = 0;

void WebServer_SetDiagState(bool hasGraphics, int graphicsError, bool firstFlipDone, uint32_t frameCount, int splashRet) {
    pthread_mutex_lock(&s_diagMutex);
    s_diagHasGraphics = hasGraphics;
    s_diagGraphicsError = graphicsError;
    s_diagFirstFlipDone = firstFlipDone;
    s_diagFrameCount = frameCount;
    s_diagSplashRet = splashRet;
    pthread_mutex_unlock(&s_diagMutex);
}

struct ConnCtx {
    int sock;
    int sockSlot;
    char peerIp[32];
};

struct PendingInstallJob {
    int reservedTaskId;
    uint64_t fileSize;
    bool overwrite;
    char url[2048];
    char title[128];
};

static PendingInstallJob s_installQueue[INSTALL_QUEUE_MAX];
static int s_qHead = 0;
static int s_qTail = 0;
static int s_qCount = 0;
static pthread_mutex_t s_qMutex = PTHREAD_MUTEX_INITIALIZER;

static void UpdateLastSender(const char* ip, int port) {
    if (!ip || !ip[0] || strcmp(ip, "0.0.0.0") == 0 || strcmp(ip, "127.0.0.1") == 0) {
        if (port > 0 && port <= 65535) {
            pthread_mutex_lock(&s_senderMutex);
            bool changed = (s_lastSenderHttpPort != port);
            s_lastSenderHttpPort = port;
            char savedIp[32];
            strncpy(savedIp, s_lastSenderIp, sizeof(savedIp) - 1);
            savedIp[sizeof(savedIp) - 1] = '\0';
            if (changed && savedIp[0]) {
                FILE* sf = fopen("/data/sppi_sender.ini.tmp", "w");
                if (sf) {
                    fprintf(sf, "ip=%s\nport=%d\n", savedIp, port);
                    fflush(sf);
                    fclose(sf);
                    rename("/data/sppi_sender.ini.tmp", "/data/sppi_sender.ini");
                }
            }
            pthread_mutex_unlock(&s_senderMutex);
        }
        return;
    }
    pthread_mutex_lock(&s_senderMutex);
    bool changed = (strcmp(s_lastSenderIp, ip) != 0);
    strncpy(s_lastSenderIp, ip, sizeof(s_lastSenderIp) - 1);
    s_lastSenderIp[sizeof(s_lastSenderIp) - 1] = '\0';
    if (port > 0 && port <= 65535 && s_lastSenderHttpPort != port) {
        s_lastSenderHttpPort = port;
        changed = true;
    }
    int savedPort = s_lastSenderHttpPort;
    if (changed) {
        // Persist atomically under s_senderMutex only when IP or port changed
        FILE* sf = fopen("/data/sppi_sender.ini.tmp", "w");
        if (sf) {
            fprintf(sf, "ip=%s\nport=%d\n", s_lastSenderIp, savedPort);
            fflush(sf);
            fclose(sf);
            rename("/data/sppi_sender.ini.tmp", "/data/sppi_sender.ini");
        }
    }
    pthread_mutex_unlock(&s_senderMutex);
}

bool WebServer_GetLastSender(char* ip, size_t len, int* port) {
    pthread_mutex_lock(&s_senderMutex);
    bool has = (s_lastSenderIp[0] != '\0');
    if (ip && len > 0) {
        if (has) {
            strncpy(ip, s_lastSenderIp, len - 1);
            ip[len - 1] = '\0';
        } else {
            ip[0] = '\0';
        }
    }
    if (port) *port = s_lastSenderHttpPort;
    pthread_mutex_unlock(&s_senderMutex);
    return has;
}

static int ExtractPortFromUrl(const char* url) {
    if (!url) return 0;
    const char* scheme = strstr(url, "://");
    const char* host = scheme ? (scheme + 3) : url;
    const char* slash = strchr(host, '/');
    const char* colon = strchr(host, ':');
    if (colon && (!slash || colon < slash)) {
        int p = atoi(colon + 1);
        if (p > 0 && p <= 65535) return p;
    }
    if (strncmp(url, "https://", 8) == 0) return 443;
    if (strncmp(url, "http://", 7) == 0) return 80;
    return 0;
}

static bool ExtractQueryString(const char* endpoint, const char* key, char* out, size_t outSize) {
    if (!endpoint || !key || !out || outSize == 0) return false;
    out[0] = '\0';
    const char* q = strchr(endpoint, '?');
    if (!q) return false;
    q++;
    size_t klen = strlen(key);
    while (*q) {
        if (strncmp(q, key, klen) == 0 && q[klen] == '=') {
            const char* v = q + klen + 1;
            size_t o = 0;
            while (*v && *v != '&' && *v != '#' && o + 1 < outSize) {
                if (*v == '%' && isxdigit((unsigned char)v[1]) && isxdigit((unsigned char)v[2])) {
                    char hex[3] = { v[1], v[2], 0 };
                    char dec = (char)strtol(hex, NULL, 16);
                    if (dec >= 0x20 && dec != 0x7F) out[o++] = dec;
                    v += 3;
                } else {
                    out[o++] = (*v == '+') ? ' ' : *v;
                    v++;
                }
            }
            out[o] = '\0';
            return o > 0;
        }
        const char* amp = strchr(q, '&');
        if (!amp) break;
        q = amp + 1;
    }
    return false;
}

static bool ExtractQueryInt(const char* endpoint, const char* key, int* outVal) {
    if (!endpoint || !key || !outVal) return false;
    const char* q = strchr(endpoint, '?');
    if (!q) return false;
    q++;
    size_t klen = strlen(key);
    while (*q) {
        if (strncmp(q, key, klen) == 0 && q[klen] == '=') {
            const char* v = q + klen + 1;
            if (*v >= '0' && *v <= '9') {
                *outVal = atoi(v);
                return true;
            }
            return false;
        }
        const char* amp = strchr(q, '&');
        if (!amp) break;
        q = amp + 1;
    }
    return false;
}

static bool EnqueueInstallJob(int reservedTaskId, const char* url, const char* title, uint64_t fileSize, bool overwrite) {
    pthread_mutex_lock(&s_qMutex);
    if (s_qCount >= INSTALL_QUEUE_MAX) {
        pthread_mutex_unlock(&s_qMutex);
        return false;
    }
    PendingInstallJob* job = &s_installQueue[s_qTail];
    job->reservedTaskId = reservedTaskId;
    job->fileSize = fileSize;
    job->overwrite = overwrite;
    strncpy(job->url, url ? url : "", sizeof(job->url) - 1);
    job->url[sizeof(job->url) - 1] = '\0';
    strncpy(job->title, title ? title : "Package", sizeof(job->title) - 1);
    job->title[sizeof(job->title) - 1] = '\0';
    s_qTail = (s_qTail + 1) % INSTALL_QUEUE_MAX;
    s_qCount++;
    pthread_mutex_unlock(&s_qMutex);
    return true;
}

static bool DequeueInstallJob(PendingInstallJob* outJob) {
    pthread_mutex_lock(&s_qMutex);
    if (s_qCount <= 0) {
        pthread_mutex_unlock(&s_qMutex);
        return false;
    }
    *outJob = s_installQueue[s_qHead];
    s_qHead = (s_qHead + 1) % INSTALL_QUEUE_MAX;
    s_qCount--;
    pthread_mutex_unlock(&s_qMutex);
    return true;
}

void WebServer_ProcessInstallQueue() {
    PendingInstallJob job;
    while (DequeueInstallJob(&job)) {
        Installer* inst = s_installer.load(std::memory_order_acquire);
        if (!inst) continue;
        Log("InstallWorker: processing slot=%d overwrite=%d url=%s", job.reservedTaskId, job.overwrite ? 1 : 0, job.url);
        inst->ProcessReservedInstall(job.reservedTaskId, job.url, job.title, job.fileSize, job.overwrite);
    }
}

void WebServer_SetInstaller(Installer* inst) { s_installer.store(inst, std::memory_order_release); }
void WebServer_SetLocalIp(const char* ip) {
    if (ip && ip[0]) {
        pthread_mutex_lock(&s_senderMutex);
        strncpy(s_localIp, ip, sizeof(s_localIp) - 1);
        s_localIp[sizeof(s_localIp) - 1] = '\0';
        pthread_mutex_unlock(&s_senderMutex);
    }
}

static void CopyLocalIp(char* dst, size_t dstSize) {
    pthread_mutex_lock(&s_senderMutex);
    strncpy(dst, s_localIp, dstSize - 1);
    dst[dstSize - 1] = '\0';
    pthread_mutex_unlock(&s_senderMutex);
}

static const char* FindHeaderCaseInsensitive(const char* headers, size_t hdrLen, const char* name) {
    size_t nameLen = strlen(name);
    for (size_t i = 0; i + nameLen < hdrLen; i++) {
        if (i == 0 || headers[i - 1] == '\n') {
            bool match = true;
            for (size_t j = 0; j < nameLen; j++) {
                if (tolower((unsigned char)headers[i + j]) != tolower((unsigned char)name[j])) {
                    match = false;
                    break;
                }
            }
            if (match && headers[i + nameLen] == ':') {
                return headers + i + nameLen + 1;
            }
        }
    }
    return NULL;
}

static bool HeaderValueContainsCaseInsensitive(const char* val, const char* needle) {
    if (!val || !needle || !*needle) return false;
    size_t nlen = strlen(needle);
    while (*val && *val != '\r' && *val != '\n') {
        size_t i = 0;
        while (i < nlen && val[i] && val[i] != '\r' && val[i] != '\n' &&
               tolower((unsigned char)val[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) return true;
        val++;
    }
    return false;
}

static bool HeaderValueEqualsTokenCaseInsensitive(const char* val, const char* token) {
    if (!val || !token) return false;
    while (*val == ' ' || *val == '\t') val++;
    size_t tlen = strlen(token);
    for (size_t i = 0; i < tlen; i++) {
        if (!val[i] || tolower((unsigned char)val[i]) != tolower((unsigned char)token[i])) return false;
    }
    const char* after = val + tlen;
    while (*after == ' ' || *after == '\t') after++;
    return (*after == '\r' || *after == '\n' || *after == '\0');
}

// Complete HTTP request reader: handles split TCP packets, rejects chunked (-501), malformed (-400), oversized (-413)
static int ReadFullHttpRequest(int conn, char* buffer, int maxLen, int* outHeaderEnd, int* outContentLength) {
    if (outHeaderEnd) *outHeaderEnd = 0;
    if (outContentLength) *outContentLength = 0;

    struct timeval tv;
    tv.tv_sec = 4;
    tv.tv_usec = 0;
    setsockopt(conn, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    int total = 0;
    int headerEnd = -1;
    int contentLength = -1;
    const uint64_t deadlineUs = sceKernelGetProcessTime() + 8000000ULL;

    while (total < maxLen - 1) {
        if (sceKernelGetProcessTime() >= deadlineUs) {
            return -408;
        }
        ssize_t n = read(conn, buffer + total, (size_t)(maxLen - 1 - total));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        total += (int)n;
        buffer[total] = '\0';

        if (headerEnd < 0) {
            char* sep = strstr(buffer, "\r\n\r\n");
            if (sep) {
                headerEnd = (int)(sep - buffer) + 4;
                if (FindHeaderCaseInsensitive(buffer, (size_t)headerEnd, "Transfer-Encoding")) {
                    return -501;
                }
                const char* cl = FindHeaderCaseInsensitive(buffer, (size_t)headerEnd, "Content-Length");
                if (cl) {
                    while (*cl == ' ' || *cl == '\t') cl++;
                    if (*cl < '0' || *cl > '9') return -400;
                    errno = 0;
                    char* endp = NULL;
                    long long parsed = strtoll(cl, &endp, 10);
                    if (errno == ERANGE || endp == cl || parsed < 0) return -413;
                    while (endp && (*endp == ' ' || *endp == '\t')) endp++;
                    if (endp && *endp != '\r' && *endp != '\n' && *endp != '\0') return -400;
                    int maxBody = maxLen - 1 - headerEnd;
                    if (parsed > (long long)maxBody) return -413;
                    contentLength = (int)parsed;
                } else {
                    contentLength = 0;
                }
            }
        }

        if (headerEnd >= 0) {
            int bodyHave = total - headerEnd;
            if (bodyHave >= contentLength) break;
        }
    }
    if (headerEnd < 0) {
        if (total <= 0) return 0;
        if (total >= maxLen - 1) return -413;
        return -400;
    }
    if (outHeaderEnd) *outHeaderEnd = headerEnd;
    if (outContentLength) *outContentLength = (contentLength >= 0) ? contentLength : 0;
    return total;
}

// Quote-aware JSON key finder: skips string value interiors so values containing "key": cannot spoof keys
static const char* FindJsonKeyValue(const char* json, const char* key) {
    if (!json || !key) return NULL;
    size_t klen = strlen(key);
    const char* p = json;
    while (*p) {
        if (*p == '"') {
            const char* ks = p + 1;
            const char* ke = ks;
            while (*ke && *ke != '"') {
                if (*ke == '\\' && ke[1] != '\0') ke += 2;
                else ke++;
            }
            if (!*ke) break;
            size_t tokLen = (size_t)(ke - ks);
            const char* after = ke + 1;
            while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
            if (*after == ':' && tokLen == klen && memcmp(ks, key, klen) == 0) {
                after++;
                while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
                return after;
            }
            p = ke + 1;
        } else {
            p++;
        }
    }
    return NULL;
}

static bool ExtractJsonString(const char* json, const char* key, char* out, int maxLen) {
    if (!json || !key || !out || maxLen <= 1) return false;
    out[0] = '\0';
    const char* val = FindJsonKeyValue(json, key);
    if (!val || *val != '"') return false;
    val++;
    int i = 0;
    while (*val && *val != '"' && i < maxLen - 1) {
        if (*val == '\\' && val[1] == '/') {
            out[i++] = '/';
            val += 2;
        } else if (*val == '\\' && val[1] == 'n') {
            out[i++] = '\n';
            val += 2;
        } else if (*val == '\\' && val[1] == 'r') {
            out[i++] = '\r';
            val += 2;
        } else if (*val == '\\' && val[1] == 't') {
            out[i++] = '\t';
            val += 2;
        } else if (*val == '\\' && val[1] == 'u' &&
                   isxdigit((unsigned char)val[2]) && isxdigit((unsigned char)val[3]) &&
                   isxdigit((unsigned char)val[4]) && isxdigit((unsigned char)val[5])) {
            char hex[5] = { val[2], val[3], val[4], val[5], '\0' };
            unsigned int cp = (unsigned int)strtoul(hex, NULL, 16);
            if (cp >= 0x20 && cp < 0x80) {
                out[i++] = (char)cp;
            } else if (cp >= 0x80 && cp < 0x800 && i + 2 < maxLen) {
                out[i++] = (char)(0xC0 | (cp >> 6));
                out[i++] = (char)(0x80 | (cp & 0x3F));
            } else if (cp >= 0x800 && i + 3 < maxLen) {
                out[i++] = (char)(0xE0 | (cp >> 12));
                out[i++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                out[i++] = (char)(0x80 | (cp & 0x3F));
            }
            val += 6;
        } else if (*val == '\\' && val[1] != '\0') {
            out[i++] = val[1];
            val += 2;
        } else {
            out[i++] = *val++;
        }
    }
    out[i] = '\0';
    return i > 0;
}

static void ExtractUrl(const char* json, char* outUrl, int maxLen) {
    if (ExtractJsonString(json, "url", outUrl, maxLen)) return;
    outUrl[0] = '\0';
    // RPI compatibility: parse first entry of "packages": ["http://..."] array with full JSON unescape and overflow rejection
    const char* pkgs = FindJsonKeyValue(json, "packages");
    if (pkgs && *pkgs == '[') {
        const char* p = pkgs + 1;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == '"') {
            p++;
            int i = 0;
            while (*p && *p != '"') {
                if (i >= maxLen - 1) {
                    outUrl[0] = '\0';
                    return;
                }
                if (*p == '\\' && p[1] == '/') { outUrl[i++] = '/'; p += 2; }
                else if (*p == '\\' && p[1] == '"') { outUrl[i++] = '"'; p += 2; }
                else if (*p == '\\' && p[1] == '\\') { outUrl[i++] = '\\'; p += 2; }
                else if (*p == '\\' && p[1] == 'u' &&
                         isxdigit((unsigned char)p[2]) && isxdigit((unsigned char)p[3]) &&
                         isxdigit((unsigned char)p[4]) && isxdigit((unsigned char)p[5])) {
                    char hex[5] = { p[2], p[3], p[4], p[5], '\0' };
                    unsigned int cp = (unsigned int)strtoul(hex, NULL, 16);
                    if (cp >= 0x20 && cp < 0x80) outUrl[i++] = (char)cp;
                    p += 6;
                } else if (*p == '\\' && p[1] != '\0') { outUrl[i++] = p[1]; p += 2; }
                else { outUrl[i++] = *p++; }
            }
            if (*p != '"') {
                outUrl[0] = '\0';
                return;
            }
            outUrl[i] = '\0';
        }
    }
}

static uint64_t ExtractJsonLong(const char* json, const char* key) {
    const char* val = FindJsonKeyValue(json, key);
    if (!val) return 0;
    while (*val == '"') val++;
    if (*val < '0' || *val > '9') return 0;
    return strtoull(val, NULL, 10);
}

static bool ExtractJsonBool(const char* json, const char* key, bool defVal) {
    const char* val = FindJsonKeyValue(json, key);
    if (!val) return defVal;
    while (*val == '"') val++;
    if (strncasecmp(val, "true", 4) == 0 || *val == '1') return true;
    if (strncasecmp(val, "false", 5) == 0 || *val == '0') return false;
    return defVal;
}

static int ExtractTaskId(const char* body) {
    const char* val = FindJsonKeyValue(body, "task_id");
    if (!val) val = FindJsonKeyValue(body, "taskId");
    if (!val) return -1;
    while (*val == '"') val++;
    if (*val < '0' || *val > '9') return -1;
    return atoi(val);
}

static void ExtractEndpoint(const char* request, char* outEndpoint, int maxLen) {
    memset(outEndpoint, 0, (size_t)maxLen);
    const char* pathStart = strchr(request, ' ');
    if (!pathStart) return;
    pathStart++;
    const char* pathEnd = strchr(pathStart, ' ');
    if (!pathEnd) pathEnd = strchr(pathStart, '\r');
    if (!pathEnd) pathEnd = strchr(pathStart, '\n');
    if (!pathEnd) return;
    int len = (int)(pathEnd - pathStart);
    if (len >= maxLen) len = maxLen - 1;
    strncpy(outEndpoint, pathStart, (size_t)len);
}

static int BuildVolumesJsonArray(char* out, size_t outSize, uint64_t* outUserTotal, uint64_t* outUserFree) {
    StorageInfo volumes[MAX_STORAGE_VOLUMES];
    int vCount = SystemInfo_GetAllVolumes(volumes, MAX_STORAGE_VOLUMES);
    if (outUserTotal) *outUserTotal = 0;
    if (outUserFree) *outUserFree = 0;
    int pos = 0;
    const size_t bodyLimit = (outSize > 16) ? (outSize - 16) : outSize;
    Storm_AppendSnprintf(out, bodyLimit, &pos, "[");
    for (int i = 0; i < vCount && (size_t)pos + 192 < bodyLimit; i++) {
        if (strcmp(volumes[i].id, "user") == 0) {
            if (outUserTotal) *outUserTotal = volumes[i].totalBytes;
            if (outUserFree) *outUserFree = volumes[i].freeBytes;
        }
        Storm_AppendSnprintf(out, bodyLimit, &pos,
            "%s{\"id\":\"%s\",\"path\":\"%s\",\"available\":true,"
            "\"totalBytes\":%llu,\"freeBytes\":%llu,\"availableBytes\":%llu,\"usedBytes\":%llu}",
            i > 0 ? "," : "", volumes[i].id, volumes[i].path,
            (unsigned long long)volumes[i].totalBytes,
            (unsigned long long)volumes[i].freeBytes,
            (unsigned long long)volumes[i].freeBytes,
            (unsigned long long)volumes[i].usedBytes);
    }
    Storm_AppendSnprintf(out, outSize, &pos, "]");
    return pos;
}

static void BuildDiscoverJson(char* out, size_t outSize) {
    const SystemModelInfo* sys = SystemInfo_Get();
    int cpuTempC = -1, socTempC = -1;
    SystemInfo_GetTemperatures(&cpuTempC, &socTempC);
    const char* defaultVol = SystemInfo_GetDefaultInstallVolume();
    char volsJson[1024];
    uint64_t userTotal = 0, userFree = 0;
    BuildVolumesJsonArray(volsJson, sizeof(volsJson), &userTotal, &userFree);
    char ipCopy[32];
    CopyLocalIp(ipCopy, sizeof(ipCopy));

    bool diagGfx = false, diagFlip = false;
    int diagGfxErr = 0, diagSplash = 0;
    uint32_t diagFrames = 0;
    pthread_mutex_lock(&s_diagMutex);
    diagGfx = s_diagHasGraphics;
    diagGfxErr = s_diagGraphicsError;
    diagFlip = s_diagFirstFlipDone;
    diagFrames = s_diagFrameCount;
    diagSplash = s_diagSplashRet;
    pthread_mutex_unlock(&s_diagMutex);

    Installer* inst = s_installer.load(std::memory_order_acquire);
    bool instInit = (inst && inst->IsInitialized());
    int instErr = inst ? inst->GetLastError() : -1;
    bool sandboxed = !jbc_is_sandbox_escaped();
    bool storageOk = (userTotal > 0);
    bool daemonMode = s_daemonMode.load(std::memory_order_acquire);

    bool primaryAct = s_primaryActive.load(std::memory_order_acquire);
    bool rpiAct = s_rpiActive.load(std::memory_order_acquire);
    bool pkgFlowAct = s_pkgFlowActive.load(std::memory_order_acquire);

    char escHenVer[64];
    Storm_JsonEscape(sys->henVersion, escHenVer, sizeof(escHenVer));
    if (outSize <= 1420) {
        // Compact UDP beacon reply guaranteed to fit safely inside a single Ethernet MTU (< 1400 B)
        snprintf(out, outSize,
            "{\"status\":\"ok\",\"app\":\"STORM PS4 PKG INSTALLER\",\"service\":\"PackegeFlowService\","
            "\"version\":\"" APP_VERSION "\",\"ip\":\"%s\",\"daemon\":%s,\"mode\":\"%s\","
            "\"ports\":{\"storm\":%d,\"rpi\":%d,\"pkgflow\":%d,\"ftp\":2121,\"discovery_udp\":%d},"
            "\"ports_active\":{\"storm\":%s,\"rpi\":%s,\"pkgflow\":%s},"
            "\"model\":\"%s\",\"family\":\"%s\",\"firmware\":\"%s\","
            "\"hen\":\"%s\",\"hen_version\":\"%s\",\"lang\":\"%s\","
            "\"cpuTempC\":%d,\"socTempC\":%d,\"defaultVolume\":\"%s\","
            "\"storage\":{\"totalBytes\":%llu,\"freeBytes\":%llu}}\n",
            ipCopy, daemonMode ? "true" : "false", daemonMode ? "prx" : "app",
            s_primaryPort, s_rpiPort, s_pkgFlowPort, s_discoveryPort,
            primaryAct ? "true" : "false", rpiAct ? "true" : "false", pkgFlowAct ? "true" : "false",
            sys->modelName, sys->isNeo ? "Pro" : "Base", sys->firmwareStr,
            sys->henName, escHenVer, Localization_GetLanguageCode(),
            cpuTempC, socTempC, defaultVol,
            (unsigned long long)userTotal, (unsigned long long)userFree);
        return;
    }

    snprintf(out, outSize,
        "{\"status\":\"ok\",\"app\":\"STORM PS4 PKG INSTALLER\",\"service\":\"PackegeFlowService\","
        "\"version\":\"" APP_VERSION "\",\"ip\":\"%s\","
        "\"daemon\":%s,\"mode\":\"%s\","
        "\"ports\":{\"storm\":%d,\"rpi\":%d,\"pkgflow\":%d,\"ftp\":2121,\"discovery_udp\":%d},"
        "\"ports_active\":{\"storm\":%s,\"rpi\":%s,\"pkgflow\":%s},"
        "\"model\":\"%s\",\"family\":\"%s\",\"firmware\":\"%s\","
        "\"hen\":\"%s\",\"hen_version\":\"%s\",\"lang\":\"%s\","
        "\"cpuTempC\":%d,\"socTempC\":%d,\"defaultVolume\":\"%s\","
        "\"hasGraphics\":%s,\"graphicsError\":%d,\"firstFlipDone\":%s,\"frameCount\":%u,\"splashRet\":%d,"
        "\"installerInitialized\":%s,\"installerError\":%d,\"jailbreakMethod\":\"%s\",\"sandboxed\":%s,\"storageReadable\":%s,"
        "\"storage\":{\"totalBytes\":%llu,\"freeBytes\":%llu},\"volumes\":%s}\n",
        ipCopy, daemonMode ? "true" : "false", daemonMode ? "prx" : "app",
        s_primaryPort, s_rpiPort, s_pkgFlowPort, s_discoveryPort,
        primaryAct ? "true" : "false",
        rpiAct ? "true" : "false",
        pkgFlowAct ? "true" : "false",
        sys->modelName, sys->isNeo ? "PS4 Pro" : "PS4", sys->firmwareStr,
        sys->henName, escHenVer, Localization_GetLanguageCode(),
        cpuTempC, socTempC, defaultVol,
        diagGfx ? "true" : "false", diagGfxErr, diagFlip ? "true" : "false", (unsigned int)diagFrames, diagSplash,
        instInit ? "true" : "false", instErr, jbc_get_method(), sandboxed ? "true" : "false", storageOk ? "true" : "false",
        (unsigned long long)userTotal, (unsigned long long)userFree, volsJson);
}

static void SendAll(int sock, const void* data, size_t len) {
    const char* p = (const char*)data;
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(sock, p + sent, len - sent, MSG_NOSIGNAL);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

static void SendHttpStatusJson(int clientSocket, int httpCode, const char* reason, const char* jsonBody) {
    size_t bodyLen = strlen(jsonBody);
    char header[512];
    int hLen = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "Connection: close\r\n"
        "Content-Length: %zu\r\n"
        "\r\n", httpCode, reason, bodyLen);
    if (hLen < 0) return;
    if ((size_t)hLen >= sizeof(header)) hLen = (int)(sizeof(header) - 1);
    SendAll(clientSocket, header, (size_t)hLen);
    SendAll(clientSocket, jsonBody, bodyLen);
}

void WebServer_SendSuccess(int clientSocket, const char* jsonBody) {
    SendHttpStatusJson(clientSocket, 200, "OK", jsonBody);
}

void WebServer_SendError(int clientSocket, int errorCode, const char* message) {
    char esc[256];
    Storm_JsonEscape(message, esc, sizeof(esc));
    char body[512];
    snprintf(body, sizeof(body), "{\"status\":\"fail\",\"success\":false,\"error_code\":%d,\"error\":\"%s\"}\n", errorCode, esc);
    WebServer_SendSuccess(clientSocket, body);
}

static void SendMethodNotAllowed(int clientSocket) {
    static const char* body = "{\"status\":\"fail\",\"success\":false,\"error_code\":405,\"error\":\"POST required\"}\n";
    size_t bodyLen = strlen(body);
    char header[512];
    int hLen = snprintf(header, sizeof(header),
        "HTTP/1.1 405 Method Not Allowed\r\n"
        "Allow: POST\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "Connection: close\r\n"
        "Content-Length: %zu\r\n"
        "\r\n", bodyLen);
    if (hLen < 0) return;
    if ((size_t)hLen >= sizeof(header)) hLen = (int)(sizeof(header) - 1);
    SendAll(clientSocket, header, (size_t)hLen);
    SendAll(clientSocket, body, bodyLen);
}

static bool IsAllowedMutatingRequest(const char* headers, size_t hdrLen, int contentLength,
                                     int* outStatus, const char** outReason, const char** outErr) {
    if (FindHeaderCaseInsensitive(headers, hdrLen, "Origin") != NULL) {
        if (outStatus) *outStatus = 403;
        if (outReason) *outReason = "Forbidden";
        if (outErr) *outErr = "Cross-origin request rejected";
        return false;
    }
    const char* sfs = FindHeaderCaseInsensitive(headers, hdrLen, "Sec-Fetch-Site");
    if (sfs && (HeaderValueEqualsTokenCaseInsensitive(sfs, "cross-site") ||
                HeaderValueEqualsTokenCaseInsensitive(sfs, "same-site"))) {
        if (outStatus) *outStatus = 403;
        if (outReason) *outReason = "Forbidden";
        if (outErr) *outErr = "Browser Sec-Fetch-Site rejected";
        return false;
    }
    if (contentLength > 0) {
        const char* ct = FindHeaderCaseInsensitive(headers, hdrLen, "Content-Type");
        if (!ct || !HeaderValueContainsCaseInsensitive(ct, "application/json")) {
            if (outStatus) *outStatus = 415;
            if (outReason) *outReason = "Unsupported Media Type";
            if (outErr) *outErr = "Content-Type application/json required";
            return false;
        }
    }
    return true;
}

static bool RequireMutatingPost(int conn, const char* headers, size_t hdrLen, int contentLength, bool isPost) {
    if (!isPost) {
        SendMethodNotAllowed(conn);
        return false;
    }
    int status = 403;
    const char* reason = "Forbidden";
    const char* err = "Forbidden";
    if (!IsAllowedMutatingRequest(headers, hdrLen, contentLength, &status, &reason, &err)) {
        char body[256];
        snprintf(body, sizeof(body), "{\"status\":\"fail\",\"success\":false,\"error_code\":%d,\"error\":\"%s\"}\n", status, err);
        SendHttpStatusJson(conn, status, reason, body);
        return false;
    }
    return true;
}

static bool IsBlockedInstallTargetUrl(const char* url) {
    if (!url) return true;
    const char* schemeEnd = strstr(url, "://");
    if (!schemeEnd) return true;
    const char* hostStart = schemeEnd + 3;
    const char* at = NULL;
    size_t authLen = 0;
    while (hostStart[authLen] && hostStart[authLen] != '/' && hostStart[authLen] != '?' && hostStart[authLen] != '#') {
        if (hostStart[authLen] == '@') at = hostStart + authLen;
        authLen++;
    }
    if (at) {
        hostStart = at + 1;
        authLen = 0;
        while (hostStart[authLen] && hostStart[authLen] != '/' && hostStart[authLen] != '?' && hostStart[authLen] != '#') {
            authLen++;
        }
    }
    if (authLen == 0) return true;

    char host[128];
    size_t hi = 0;
    if (hostStart[0] == '[') {
        size_t i = 1;
        while (i < authLen && hostStart[i] != ']' && hi + 1 < sizeof(host)) {
            host[hi++] = hostStart[i++];
        }
    } else {
        while (hi < authLen && hostStart[hi] != ':' && hi + 1 < sizeof(host)) {
            host[hi] = hostStart[hi];
            hi++;
        }
    }
    host[hi] = '\0';
    while (hi > 0 && host[hi - 1] == '.') {
        host[--hi] = '\0';
    }
    if (host[0] == '\0') return true;
    if (strcasecmp(host, "localhost") == 0) return true;
    if (strcmp(host, "::1") == 0 || strcasecmp(host, "0:0:0:0:0:0:0:1") == 0) return true;
    if (strcmp(host, "0.0.0.0") == 0 || strncmp(host, "127.", 4) == 0 || strncmp(host, "0177.", 5) == 0) return true;
    if (strcmp(host, "169.254.169.254") == 0) return true;
    if (strncasecmp(host, "::ffff:", 7) == 0) return true;
    if (strncasecmp(host, "0x", 2) == 0) return true;
    struct in6_addr addr6;
    if (inet_pton(AF_INET6, host, &addr6) == 1) {
        if (IN6_IS_ADDR_LOOPBACK(&addr6) || IN6_IS_ADDR_UNSPECIFIED(&addr6) || IN6_IS_ADDR_V4MAPPED(&addr6)) return true;
    }
    bool allDigits = true;
    for (size_t i = 0; i < hi; i++) {
        if (host[i] < '0' || host[i] > '9') { allDigits = false; break; }
    }
    if (allDigits) return true;
    char localIpCopy[32];
    CopyLocalIp(localIpCopy, sizeof(localIpCopy));
    if (localIpCopy[0] && strcmp(localIpCopy, "0.0.0.0") != 0 && strcmp(host, localIpCopy) == 0) return true;
    return false;
}

typedef int (*PowerFuncNoArg_t)(void);
typedef int (*PowerFuncInt_t)(int);

struct PowerTaskCtx {
    PowerFuncNoArg_t fnNoArg;
    PowerFuncInt_t fnInt;
    char mode[16];
};

static void* PowerActionThread(void* arg) {
    PowerTaskCtx* ctx = (PowerTaskCtx*)arg;
    sceKernelUsleep(300000);
    Log("PowerActionThread: executing mode=%s", ctx->mode);
    if (ctx->fnNoArg) ctx->fnNoArg();
    else if (ctx->fnInt) ctx->fnInt(0);
    free(ctx);
    return NULL;
}

static void* ResolvePowerSymbol(const char* sprxPath, const char* symName) {
    void* sym = dlsym(RTLD_DEFAULT, symName);
    if (sym) return sym;
    if (sprxPath) {
        int mod = sceKernelLoadStartModule(sprxPath, 0, NULL, 0, NULL, NULL);
        if (mod >= 0 && sceKernelDlsym(mod, symName, &sym) == 0 && sym) {
            return sym;
        }
    }
    return NULL;
}

static void HandleInstallAsync(int conn, const char* peerIp, const char* endpoint, const char* body, bool pkgFlowFormat) {
    char url[2048];
    ExtractUrl(body, url, sizeof(url));
    if (!Storm_IsValidHttpUrl(url) || IsBlockedInstallTargetUrl(url)) {
        SendHttpStatusJson(conn, 400, "Bad Request",
            "{\"status\":\"fail\",\"success\":false,\"error_code\":400,\"error\":\"Invalid or forbidden http(s) URL\"}\n");
        return;
    }
    Installer* inst = s_installer.load(std::memory_order_acquire);
    if (!inst) {
        WebServer_SendError(conn, -2, "Installer not initialized");
        return;
    }

    uint64_t fileSize = ExtractJsonLong(body, "file_size");
    if (fileSize == 0) fileSize = ExtractJsonLong(body, "size");

    char title[128] = "Package";
    ExtractJsonString(body, "title", title, sizeof(title));

    char reqId[64] = "job-0";
    ExtractJsonString(body, "requestId", reqId, sizeof(reqId));

    bool overwrite = ExtractJsonBool(body, "overwrite", false);

    int catalogPort = (int)ExtractJsonLong(body, "catalogPort");
    if (catalogPort <= 0) catalogPort = (int)ExtractJsonLong(body, "catalog_port");
    if (catalogPort <= 0) { int qp = 0; if (ExtractQueryInt(endpoint, "catalogPort", &qp) && qp > 0) catalogPort = qp; }
    if (catalogPort <= 0) { int qp = 0; if (ExtractQueryInt(endpoint, "catalog_port", &qp) && qp > 0) catalogPort = qp; }
    UpdateLastSender(peerIp, catalogPort);

    if (fileSize > 0 && !SystemInfo_CheckHasEnoughSpace(fileSize)) {
        Storm_ShowNotification(Loc(STR_ERR_NO_SPACE));
        WebServer_SendError(conn, (int)0x80990001, "Not enough free disk space on PS4");
        return;
    }

    bool doubleSpaceWarning = (fileSize > 0 && !SystemInfo_HasDoubleSpace(fileSize));

    bool isNewSlot = false;
    int slotId = inst->ReserveInstallSlot(url, title, fileSize, overwrite, &isNewSlot);
    if (slotId < 0) {
        WebServer_SendError(conn, slotId, "Task queue full or invalid URL");
        return;
    }

    if (isNewSlot && slotId >= 80000) {
        if (!EnqueueInstallJob(slotId, url, title, fileSize, overwrite)) {
            inst->UnregisterTask(slotId);
            WebServer_SendError(conn, -3, "Install worker queue full");
            return;
        }
    }

#ifdef STORM_PRX_DAEMON
    {
        char bgMsg[192];
        snprintf(bgMsg, sizeof(bgMsg), "STORM BG: #%d %s", slotId, title);
        Storm_ShowNotification(bgMsg);
    }
#endif

    char escUrl[2200];
    Storm_JsonEscape(url, escUrl, sizeof(escUrl));
    char escReqId[136];
    Storm_JsonEscape(reqId, escReqId, sizeof(escReqId));
    char json[2816];
    if (pkgFlowFormat) {
        snprintf(json, sizeof(json),
            "{\"service\":\"PackegeFlowService\",\"status\":\"queued\",\"requestId\":\"%s\",\"taskId\":%d,\"doubleSpaceWarning\":%s}\n",
            escReqId, slotId, doubleSpaceWarning ? "true" : "false");
    } else {
        snprintf(json, sizeof(json),
            "{\"success\":true,\"status\":\"Package queued\",\"task_id\":%d,\"doubleSpaceWarning\":%s,\"url\":\"%s\"}\n",
            slotId, doubleSpaceWarning ? "true" : "false", escUrl);
    }
    WebServer_SendSuccess(conn, json);
}

static void HandleGetTaskProgress(int conn, const char* endpoint, const char* body) {
    int taskId = ExtractTaskId(body);
    if (taskId < 0) {
        int qid = -1;
        if (ExtractQueryInt(endpoint, "task_id", &qid) && qid >= 0) taskId = qid;
        else if (ExtractQueryInt(endpoint, "taskId", &qid) && qid >= 0) taskId = qid;
    }
    Installer* inst = s_installer.load(std::memory_order_acquire);
    if (taskId < 0 || !inst) {
        WebServer_SendError(conn, -1, "Invalid task_id");
        return;
    }
    InstallTask* tasks = (InstallTask*)malloc(sizeof(InstallTask) * MAX_TASKS);
    if (!tasks) {
        WebServer_SendError(conn, -500, "OOM");
        return;
    }
    int count = inst->GetTasks(tasks, MAX_TASKS);
    bool found = false;
    for (int i = 0; i < count; i++) {
        if (tasks[i].taskId == taskId || (tasks[i].reservedTaskId != 0 && tasks[i].reservedTaskId == taskId)) {
            char json[768];
            char escSt[96], escCat[32];
            Storm_JsonEscape(tasks[i].status, escSt, sizeof(escSt));
            Storm_JsonEscape(tasks[i].category, escCat, sizeof(escCat));
            uint64_t approxTransferred = (uint64_t)((double)tasks[i].totalSize * (double)tasks[i].progress);
            snprintf(json, sizeof(json),
                "{\"status\":\"success\",\"task_id\":%d,\"reserved_task_id\":%d,\"progress\":%.2f,\"state\":\"%s\",\"category\":\"%s\",\"total_size\":%llu,\"length\":%llu,\"transferred\":%llu,\"speed_bps\":%u,\"eta_sec\":%d,\"rest_sec\":%d,\"error_code\":%d}\n",
                tasks[i].taskId, tasks[i].reservedTaskId, tasks[i].progress * 100.0f, escSt, escCat,
                (unsigned long long)tasks[i].totalSize, (unsigned long long)tasks[i].totalSize, (unsigned long long)approxTransferred,
                tasks[i].speedBytesPerSec, tasks[i].etaSeconds, tasks[i].etaSeconds, tasks[i].errorCode);
            WebServer_SendSuccess(conn, json);
            found = true;
            break;
        }
    }
    free(tasks);
    if (!found) WebServer_SendError(conn, -1, "Task not found");
}

static void HandleListTasks(int conn) {
    Installer* inst = s_installer.load(std::memory_order_acquire);
    if (!inst) {
        WebServer_SendError(conn, -1, "Installer not initialized");
        return;
    }
    const int jsonCap = 128 * 1024;
    InstallTask* tasks = (InstallTask*)malloc(sizeof(InstallTask) * MAX_TASKS);
    char* json = (char*)malloc((size_t)jsonCap);
    if (!tasks || !json) {
        if (tasks) free(tasks);
        if (json) free(json);
        WebServer_SendError(conn, -500, "OOM");
        return;
    }
    int count = inst->GetTasks(tasks, MAX_TASKS);
    int pos = 0;
    const size_t bodyLimit = (size_t)(jsonCap - 32);
    Storm_AppendSnprintf(json, bodyLimit, &pos, "{\"status\":\"success\",\"tasks\":[");
    for (int i = 0; i < count && (size_t)pos + 640 < bodyLimit; i++) {
        char escTitle[256], escTid[48], escCat[32], escSt[96];
        Storm_JsonEscape(tasks[i].title, escTitle, sizeof(escTitle));
        Storm_JsonEscape(tasks[i].titleId, escTid, sizeof(escTid));
        Storm_JsonEscape(tasks[i].category, escCat, sizeof(escCat));
        Storm_JsonEscape(tasks[i].status, escSt, sizeof(escSt));
        Storm_AppendSnprintf(json, bodyLimit, &pos,
            "%s{\"task_id\":%d,\"reserved_task_id\":%d,\"title\":\"%s\",\"title_id\":\"%s\",\"progress\":%.2f,\"state\":\"%s\",\"category\":\"%s\",\"size\":%llu,\"speed_bps\":%u,\"eta_sec\":%d,\"error_code\":%d}",
            i > 0 ? "," : "", tasks[i].taskId, tasks[i].reservedTaskId, escTitle, escTid,
            tasks[i].progress * 100.0f, escSt, escCat,
            (unsigned long long)tasks[i].totalSize, tasks[i].speedBytesPerSec, tasks[i].etaSeconds, tasks[i].errorCode);
    }
    Storm_AppendSnprintf(json, (size_t)jsonCap, &pos, "]}\n");
    WebServer_SendSuccess(conn, json);
    free(tasks);
    free(json);
}

static void HandleRequest(int conn, const char* peerIp) {
    char* buffer = (char*)malloc(MAX_HTTP_BUF);
    if (!buffer) {
        return;
    }
    int hdrLen = 0;
    int contentLength = 0;
    int bytesRead = ReadFullHttpRequest(conn, buffer, MAX_HTTP_BUF, &hdrLen, &contentLength);
    if (bytesRead == -501) {
        SendHttpStatusJson(conn, 501, "Not Implemented", "{\"status\":\"fail\",\"success\":false,\"error_code\":501,\"error\":\"Transfer-Encoding not supported\"}\n");
        free(buffer);
        return;
    }
    if (bytesRead == -413) {
        SendHttpStatusJson(conn, 413, "Payload Too Large", "{\"status\":\"fail\",\"success\":false,\"error_code\":413,\"error\":\"Request body too large\"}\n");
        free(buffer);
        return;
    }
    if (bytesRead == -400) {
        SendHttpStatusJson(conn, 400, "Bad Request", "{\"status\":\"fail\",\"success\":false,\"error_code\":400,\"error\":\"Malformed HTTP request\"}\n");
        free(buffer);
        return;
    }
    if (bytesRead == -408) {
        SendHttpStatusJson(conn, 408, "Request Timeout", "{\"status\":\"fail\",\"success\":false,\"error_code\":408,\"error\":\"Request read timeout\"}\n");
        free(buffer);
        return;
    }
    if (bytesRead <= 0) {
        free(buffer);
        return;
    }

    Installer* inst = s_installer.load(std::memory_order_acquire);

    char endpoint[256];
    ExtractEndpoint(buffer, endpoint, sizeof(endpoint));

    // Strip query string into cleanPath for exact route matching
    char cleanPath[256];
    strncpy(cleanPath, endpoint, sizeof(cleanPath) - 1);
    cleanPath[sizeof(cleanPath) - 1] = '\0';
    char* qmark = strchr(cleanPath, '?');
    if (qmark) *qmark = '\0';

    char* body = (hdrLen > 0 && hdrLen <= bytesRead) ? (buffer + hdrLen) : buffer;

    bool isPost = (strncmp(buffer, "POST ", 5) == 0);
    if (strncmp(buffer, "OPTIONS", 7) == 0) {
        const char* corsResponse =
            "HTTP/1.1 204 No Content\r\n"
            "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
            "Content-Length: 0\r\n\r\n";
        SendAll(conn, corsResponse, strlen(corsResponse));
        free(buffer);
        return;
    }

    if (strcmp(cleanPath, "/api/install") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            HandleInstallAsync(conn, peerIp, endpoint, body, false);
        }
    } else if (strcmp(cleanPath, "/install/jobs") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            HandleInstallAsync(conn, peerIp, endpoint, body, true);
        }
    } else if (strcmp(cleanPath, "/api/get_task_progress") == 0) {
        HandleGetTaskProgress(conn, endpoint, body);
    } else if (strcmp(cleanPath, "/api/find_task") == 0 || strcmp(cleanPath, "/api/tasks") == 0) {
        HandleListTasks(conn);
    } else if (strcmp(cleanPath, "/api/tasks/clear_finished") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            if (inst) {
                int removed = inst->ClearFinishedTasks();
                char json[128];
                snprintf(json, sizeof(json), "{\"status\":\"success\",\"removed\":%d}\n", removed);
                WebServer_SendSuccess(conn, json);
            } else {
                WebServer_SendError(conn, -1, "Installer not initialized");
            }
        }
    } else if (strcmp(cleanPath, "/api/launch") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char tid[16] = {0};
            if (!ExtractJsonString(body, "title_id", tid, sizeof(tid))) ExtractJsonString(body, "titleId", tid, sizeof(tid));
            if (Storm_IsValidTitleId(tid) && inst) {
                int appId = inst->LaunchApp(tid);
                if (appId >= 0) {
                    char json[192];
                    snprintf(json, sizeof(json),
                        "{\"status\":\"success\",\"launched\":true,\"title_id\":\"%s\",\"appId\":%d}\n",
                        tid, appId);
                    WebServer_SendSuccess(conn, json);
                } else {
                    WebServer_SendError(conn, appId, "Failed to launch app");
                }
            } else {
                WebServer_SendError(conn, -1, "Invalid title_id");
            }
        }
    } else if (strcmp(cleanPath, "/api/kill_app") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char tid[16] = {0};
            if (!ExtractJsonString(body, "title_id", tid, sizeof(tid))) ExtractJsonString(body, "titleId", tid, sizeof(tid));
            if (Storm_IsValidTitleId(tid) && inst) {
                int res = inst->KillApp(tid);
                if (res >= 0) {
                    char json[160];
                    snprintf(json, sizeof(json),
                        "{\"status\":\"success\",\"killed\":true,\"result\":%d}\n", res);
                    WebServer_SendSuccess(conn, json);
                } else {
                    WebServer_SendError(conn, res, "Failed to kill app");
                }
            } else {
                WebServer_SendError(conn, -1, "Invalid title_id");
            }
        }
    } else if (strcmp(cleanPath, "/api/notify") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char msg[512] = {0};
            if (!ExtractJsonString(body, "message", msg, sizeof(msg))) ExtractJsonString(body, "text", msg, sizeof(msg));
            if (msg[0]) {
                Storm_ShowNotification(msg);
                WebServer_SendSuccess(conn, "{\"status\":\"success\",\"notified\":true}\n");
            } else {
                WebServer_SendError(conn, -1, "Empty message");
            }
        }
    } else if (strcmp(cleanPath, "/api/power") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char mode[24] = {0};
            ExtractJsonString(body, "mode", mode, sizeof(mode));
            PowerFuncNoArg_t fnNoArg = NULL;
            PowerFuncInt_t fnInt = NULL;
            if (strcasecmp(mode, "reboot") == 0) {
                fnNoArg = (PowerFuncNoArg_t)ResolvePowerSymbol("/system/common/lib/libSceSystemService.sprx", "sceSystemServiceRequestReboot");
                if (!fnNoArg) {
                    fnInt = (PowerFuncInt_t)ResolvePowerSymbol("/system/common/lib/libkernel.sprx", "sceKernelReboot");
                }
            } else if (strcasecmp(mode, "shutdown") == 0) {
                fnNoArg = (PowerFuncNoArg_t)ResolvePowerSymbol("/system/common/lib/libSceSystemService.sprx", "sceSystemServiceRequestPowerOff");
            } else if (strcasecmp(mode, "rest") == 0) {
                fnNoArg = (PowerFuncNoArg_t)ResolvePowerSymbol("/system/common/lib/libSceSystemStateMgr.sprx", "sceSystemStateMgrEnterStandby");
                if (!fnNoArg) {
                    fnNoArg = (PowerFuncNoArg_t)ResolvePowerSymbol("/system/common/lib/libSceSystemService.sprx", "sceSystemServiceRequestEnterStandby");
                }
            } else {
                WebServer_SendError(conn, -1, "Invalid power mode (expected reboot, shutdown, or rest)");
                free(buffer);
                return;
            }
            if (!fnNoArg && !fnInt) {
                WebServer_SendError(conn, -2, "Power symbol unavailable on this firmware");
            } else {
                PowerTaskCtx* ctx = (PowerTaskCtx*)malloc(sizeof(PowerTaskCtx));
                if (!ctx) {
                    WebServer_SendError(conn, -500, "OOM");
                } else {
                    memset(ctx, 0, sizeof(PowerTaskCtx));
                    ctx->fnNoArg = fnNoArg;
                    ctx->fnInt = fnInt;
                    strncpy(ctx->mode, mode, sizeof(ctx->mode) - 1);
                    char json[160];
                    snprintf(json, sizeof(json), "{\"status\":\"success\",\"mode\":\"%s\",\"scheduled\":true}\n", ctx->mode);
                    WebServer_SendSuccess(conn, json);
                    pthread_t pth;
                    pthread_attr_t pattr;
                    pthread_attr_init(&pattr);
                    pthread_attr_setdetachstate(&pattr, PTHREAD_CREATE_DETACHED);
                    pthread_attr_setstacksize(&pattr, 128 * 1024);
                    if (pthread_create(&pth, &pattr, PowerActionThread, ctx) != 0) {
                        free(ctx);
                    }
                    pthread_attr_destroy(&pattr);
                }
            }
        }
    } else if (strcmp(cleanPath, "/api/pause_task") == 0 || strcmp(cleanPath, "/api/task/pause") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            int taskId = ExtractTaskId(body);
            if (taskId >= 0 && inst) {
                int res = inst->PauseTask(taskId);
                char json[128];
                snprintf(json, sizeof(json), "{\"status\":\"success\",\"task_id\":%d,\"result\":%d}\n", taskId, res);
                WebServer_SendSuccess(conn, json);
            } else WebServer_SendError(conn, -1, "Invalid task_id");
        }
    } else if (strcmp(cleanPath, "/api/resume_task") == 0 || strcmp(cleanPath, "/api/task/resume") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            int taskId = ExtractTaskId(body);
            if (taskId >= 0 && inst) {
                int res = inst->ResumeTask(taskId);
                char json[128];
                snprintf(json, sizeof(json), "{\"status\":\"success\",\"task_id\":%d,\"result\":%d}\n", taskId, res);
                WebServer_SendSuccess(conn, json);
            } else WebServer_SendError(conn, -1, "Invalid task_id");
        }
    } else if (strcmp(cleanPath, "/api/stop_task") == 0 || strcmp(cleanPath, "/api/task/stop") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            int taskId = ExtractTaskId(body);
            if (taskId >= 0 && inst) {
                int res = inst->StopTask(taskId);
                char json[128];
                snprintf(json, sizeof(json), "{\"status\":\"success\",\"task_id\":%d,\"result\":%d}\n", taskId, res);
                WebServer_SendSuccess(conn, json);
            } else WebServer_SendError(conn, -1, "Invalid task_id");
        }
    } else if (strcmp(cleanPath, "/api/unregister_task") == 0 || strcmp(cleanPath, "/api/task/cancel") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            int taskId = ExtractTaskId(body);
            if (taskId >= 0 && inst) {
                inst->StopTask(taskId);
                int res = inst->UnregisterTask(taskId);
                char json[128];
                snprintf(json, sizeof(json), "{\"status\":\"success\",\"task_id\":%d,\"result\":%d}\n", taskId, res);
                WebServer_SendSuccess(conn, json);
            } else WebServer_SendError(conn, -1, "Invalid task_id");
        }
    } else if (strcmp(cleanPath, "/api/uninstall_game") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char tid[16] = {0};
            if (!ExtractJsonString(body, "title_id", tid, sizeof(tid))) ExtractJsonString(body, "titleId", tid, sizeof(tid));
            if (Storm_IsValidTitleId(tid) && inst) {
                int res = inst->UninstallGame(tid);
                char json[128];
                snprintf(json, sizeof(json), "{\"status\":\"success\",\"title_id\":\"%s\",\"result\":%d}\n", tid, res);
                WebServer_SendSuccess(conn, json);
            } else WebServer_SendError(conn, -1, "Invalid title_id");
        }
    } else if (strcmp(cleanPath, "/api/uninstall_patch") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char tid[16] = {0};
            if (!ExtractJsonString(body, "title_id", tid, sizeof(tid))) ExtractJsonString(body, "titleId", tid, sizeof(tid));
            if (Storm_IsValidTitleId(tid) && inst) {
                int res = inst->UninstallPatch(tid);
                char json[128];
                snprintf(json, sizeof(json), "{\"status\":\"success\",\"title_id\":\"%s\",\"result\":%d}\n", tid, res);
                WebServer_SendSuccess(conn, json);
            } else WebServer_SendError(conn, -1, "Invalid title_id");
        }
    } else if (strcmp(cleanPath, "/api/uninstall_ac") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char tid[16] = {0}, cid[48] = {0};
            ExtractJsonString(body, "title_id", tid, sizeof(tid));
            ExtractJsonString(body, "content_id", cid, sizeof(cid));
            if (Storm_IsValidTitleId(tid) && Storm_IsValidContentId(cid) && inst) {
                int res = inst->UninstallAddcont(tid, cid);
                char escCid[104];
                Storm_JsonEscape(cid, escCid, sizeof(escCid));
                char json[256];
                snprintf(json, sizeof(json), "{\"status\":\"success\",\"title_id\":\"%s\",\"content_id\":\"%s\",\"result\":%d}\n", tid, escCid, res);
                WebServer_SendSuccess(conn, json);
            } else WebServer_SendError(conn, -1, "Invalid title_id or content_id");
        }
    } else if (strcmp(cleanPath, "/api/uninstall_theme") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char cid[48] = {0};
            ExtractJsonString(body, "content_id", cid, sizeof(cid));
            if (Storm_IsValidContentId(cid) && inst) {
                int res = inst->UninstallTheme(cid);
                char escCid[104];
                Storm_JsonEscape(cid, escCid, sizeof(escCid));
                char json[256];
                snprintf(json, sizeof(json), "{\"status\":\"success\",\"content_id\":\"%s\",\"result\":%d}\n", escCid, res);
                WebServer_SendSuccess(conn, json);
            } else WebServer_SendError(conn, -1, "Invalid content_id");
        }
    } else if (strcmp(cleanPath, "/api/is_exists") == 0) {
        char tid[16] = {0};
        if (!ExtractJsonString(body, "title_id", tid, sizeof(tid)) &&
            !ExtractJsonString(body, "titleId", tid, sizeof(tid)) &&
            !ExtractQueryString(endpoint, "title_id", tid, sizeof(tid))) {
            ExtractQueryString(endpoint, "titleId", tid, sizeof(tid));
        }
        if (Storm_IsValidTitleId(tid) && inst) {
            bool exists = inst->AppExists(tid);
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"title_id\":\"%s\",\"exists\":\"%s\"}\n", tid, exists ? "true" : "false");
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid title_id");
    } else if (strcmp(cleanPath, "/apps/list") == 0 || strcmp(cleanPath, "/api/apps/list") == 0) {
        if (inst) {
            const int maxApps = 500;
            AppInfo* apps = (AppInfo*)malloc(sizeof(AppInfo) * maxApps);
            const size_t appsBufCap = 256 * 1024;
            char* jsonBuf = (char*)malloc(appsBufCap);
            if (apps && jsonBuf) {
                int count = inst->GetInstalledApps(apps, maxApps);
                int pos = 0;
                const size_t bodyLimit = appsBufCap - 32;
                Storm_AppendSnprintf(jsonBuf, bodyLimit, &pos, "{\"status\":\"success\",\"revision\":\"" APP_VERSION "\",\"apps\":[");
                for (int i = 0; i < count && (size_t)pos + 512 < bodyLimit; i++) {
                    char escTitle[256], escTid[48], escVer[48], escCat[32], escStor[48];
                    Storm_JsonEscape(apps[i].title, escTitle, sizeof(escTitle));
                    Storm_JsonEscape(apps[i].titleId, escTid, sizeof(escTid));
                    Storm_JsonEscape(apps[i].version, escVer, sizeof(escVer));
                    Storm_JsonEscape(apps[i].category, escCat, sizeof(escCat));
                    Storm_JsonEscape(apps[i].storage, escStor, sizeof(escStor));
                    Storm_AppendSnprintf(jsonBuf, bodyLimit, &pos,
                        "%s{\"titleId\":\"%s\",\"title_id\":\"%s\",\"title\":\"%s\",\"version\":\"%s\",\"hasPatch\":%s,\"category\":\"%s\",\"storage\":\"%s\",\"size\":%llu,\"sizeBytes\":%llu}",
                        i > 0 ? "," : "", escTid, escTid, escTitle,
                        escVer, apps[i].hasPatch ? "true" : "false", escCat, escStor,
                        (unsigned long long)apps[i].size, (unsigned long long)apps[i].size);
                }
                Storm_AppendSnprintf(jsonBuf, appsBufCap, &pos, "],\"next\":null}\n");
                WebServer_SendSuccess(conn, jsonBuf);
            } else {
                WebServer_SendError(conn, 500, "Memory allocation failed");
            }
            if (apps) free(apps);
            if (jsonBuf) free(jsonBuf);
        } else {
            WebServer_SendError(conn, 500, "Installer not initialized");
        }
    } else if (strncmp(cleanPath, "/apps/title/", 12) == 0) {
        const char* tid = cleanPath + 12;
        if (!Storm_IsValidTitleId(tid)) {
            SendHttpStatusJson(conn, 400, "Bad Request", "{\"status\":\"fail\",\"error_code\":400,\"error\":\"Invalid titleId\"}\n");
        } else {
            char* jsonBuf = (char*)malloc(32 * 1024);
            if (jsonBuf && inst) {
                inst->BuildAppDetailsJson(tid, jsonBuf, 32 * 1024);
                WebServer_SendSuccess(conn, jsonBuf);
            } else {
                WebServer_SendError(conn, 500, "Failed to read app details");
            }
            if (jsonBuf) free(jsonBuf);
        }
    } else if (strcmp(cleanPath, "/apps/remove") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char tid[16] = {0}, kind[16] = {0}, cid[64] = {0}, reqId[64] = "op-0";
            ExtractJsonString(body, "titleId", tid, sizeof(tid));
            ExtractJsonString(body, "kind", kind, sizeof(kind));
            ExtractJsonString(body, "componentId", cid, sizeof(cid));
            ExtractJsonString(body, "requestId", reqId, sizeof(reqId));
            int res = -1;
            if (inst && Storm_IsValidTitleId(tid)) {
                if (strcasecmp(kind, "patch") == 0) res = inst->UninstallPatch(tid);
                else if (strcasecmp(kind, "dlc") == 0 && Storm_IsValidContentId(cid)) res = inst->UninstallAddcont(tid, cid);
                else if (strcasecmp(kind, "theme") == 0 && Storm_IsValidContentId(cid)) res = inst->UninstallTheme(cid);
                else if (kind[0] == '\0' || strcasecmp(kind, "game") == 0) res = inst->UninstallGame(tid);
            }
            char escReqId[136];
            Storm_JsonEscape(reqId, escReqId, sizeof(escReqId));
            char json[288];
            snprintf(json, sizeof(json),
                "{\"status\":\"%s\",\"requestId\":\"%s\",\"result\":%d}\n",
                res == 0 ? "completed" : "failed", escReqId, res);
            WebServer_SendSuccess(conn, json);
        }
    } else if (strncmp(cleanPath, "/apps/operations/", 17) == 0) {
        const char* reqId = cleanPath + 17;
        char escReqId[256];
        Storm_JsonEscape(reqId, escReqId, sizeof(escReqId));
        char json[384];
        snprintf(json, sizeof(json), "{\"requestId\":\"%s\",\"status\":\"completed\"}\n", escReqId);
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/api/saves/list") == 0) {
        char* jsonBuf = (char*)malloc(128 * 1024);
        if (jsonBuf && inst) {
            inst->BuildSavesListJson(jsonBuf, 128 * 1024);
            WebServer_SendSuccess(conn, jsonBuf);
        } else {
            WebServer_SendError(conn, 500, "Failed to list saves");
        }
        if (jsonBuf) free(jsonBuf);
    } else if (strcmp(cleanPath, "/ping") == 0) {
        char json[384];
        snprintf(json, sizeof(json),
            "{\"status\":\"ok\",\"service\":\"PackegeFlowService\",\"app\":\"STORM PS4 PKG INSTALLER\","
            "\"version\":\"" APP_VERSION "\","
            "\"ports\":{\"storm\":%d,\"rpi\":%d,\"pkgflow\":%d,\"ftp\":2121,\"discovery_udp\":%d}}\n",
            s_primaryPort, s_rpiPort, s_pkgFlowPort, s_discoveryPort);
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/api/discover") == 0) {
        int cPort = 0;
        if (!ExtractQueryInt(endpoint, "catalogPort", &cPort) || cPort <= 0) {
            if (!ExtractQueryInt(endpoint, "catalog_port", &cPort) || cPort <= 0) {
                ExtractQueryInt(endpoint, "port", &cPort);
            }
        }
        if (cPort <= 0) cPort = (int)ExtractJsonLong(body, "catalogPort");
        if (cPort <= 0) cPort = (int)ExtractJsonLong(body, "catalog_port");
        UpdateLastSender(peerIp, cPort);
        char json[2048];
        BuildDiscoverJson(json, sizeof(json));
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/system/info") == 0 || strcmp(cleanPath, "/api/system/info") == 0) {
        const SystemModelInfo* sys = SystemInfo_Get();
        int cpuTempC = -1, socTempC = -1;
        SystemInfo_GetTemperatures(&cpuTempC, &socTempC);
        const char* defaultVol = SystemInfo_GetDefaultInstallVolume();
        char volsJson[1024];
        BuildVolumesJsonArray(volsJson, sizeof(volsJson), NULL, NULL);
        char escHenVer[64];
        Storm_JsonEscape(sys->henVersion, escHenVer, sizeof(escHenVer));
        char json[2048];
        snprintf(json, sizeof(json),
            "{\"status\":\"success\",\"service\":\"PackegeFlowService\",\"version\":\"" APP_VERSION "\","
            "\"environment\":\"ps4\",\"pkgVersion\":\"" APP_VERSION "\","
            "\"firmware\":{\"version\":\"%s\"},"
            "\"model\":{\"name\":\"%s\",\"family\":\"%s\"},"
            "\"hen\":{\"name\":\"%s\",\"version\":\"%s\"},"
            "\"language\":\"%s\","
            "\"cpuTempC\":%d,\"socTempC\":%d,\"defaultVolume\":\"%s\","
            "\"volumes\":%s,"
            "\"filesystemAccess\":{\"enabled\":true}}\n",
            sys->firmwareStr, sys->modelName, sys->isNeo ? "PS4 Pro" : "PS4",
            sys->henName, escHenVer, Localization_GetLanguageCode(),
            cpuTempC, socTempC, defaultVol, volsJson);
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/storage") == 0 || strcmp(cleanPath, "/api/storage") == 0) {
        char volsJson[1280];
        BuildVolumesJsonArray(volsJson, sizeof(volsJson), NULL, NULL);
        char json[1536];
        snprintf(json, sizeof(json),
            "{\"status\":\"success\",\"service\":\"PackegeFlowService\",\"version\":\"" APP_VERSION "\",\"defaultVolume\":\"%s\",\"volumes\":%s}\n",
            SystemInfo_GetDefaultInstallVolume(), volsJson);
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/install/capabilities") == 0) {
        const char* json =
            "{\"service\":\"PackegeFlowService\",\"version\":\"" APP_VERSION "\",\"installApi\":1,"
            "\"authentication\":\"none\",\"ready\":true,"
            "\"contentTypes\":[\"game\",\"patch\",\"dlc\",\"theme\"]}\n";
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/install/pair") == 0) {
        uint8_t rnd[16];
        memset(rnd, 0, sizeof(rnd));
        typedef int (*sceKernelGetRandomNumber_t)(void*, size_t);
        sceKernelGetRandomNumber_t fnRng = (sceKernelGetRandomNumber_t)dlsym(RTLD_DEFAULT, "sceKernelGetRandomNumber");
        bool rngOk = (fnRng && fnRng(rnd, sizeof(rnd)) == 0);
        if (!rngOk) {
            int rfd = open("/dev/urandom", O_RDONLY);
            if (rfd >= 0) {
                rngOk = (read(rfd, rnd, sizeof(rnd)) == (ssize_t)sizeof(rnd));
                close(rfd);
            }
        }
        if (!rngOk) {
            uint64_t t = sceKernelGetProcessTime() ^ ((uint64_t)getpid() << 32);
            for (size_t i = 0; i < sizeof(rnd); i++) {
                t ^= t >> 12; t ^= t << 25; t ^= t >> 27;
                rnd[i] = (uint8_t)((t * 0x2545F4914F6CDD1DULL) >> 56);
            }
        }
        char tok[33];
        for (int i = 0; i < 16; i++) {
            snprintf(tok + i * 2, 3, "%02x", rnd[i]);
        }
        tok[32] = '\0';
        char json[160];
        snprintf(json, sizeof(json),
            "{\"service\":\"PackegeFlowService\",\"paired\":true,\"pairing_required\":false,\"token\":\"%s\"}\n", tok);
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/api/probe_url") == 0) {
        if (RequireMutatingPost(conn, buffer, (size_t)hdrLen, contentLength, isPost)) {
            char url[2048];
            ExtractUrl(body, url, sizeof(url));
            char localIpCopy[32];
            CopyLocalIp(localIpCopy, sizeof(localIpCopy));
            // Restrict probe_url strictly to canonical non-loopback LAN / APIPA IPv4 targets (no '@' userinfo, no zero-padded octets)
            bool lanHostOk = false;
            if (Storm_IsValidHttpUrl(url)) {
                const char* schemeEnd = strstr(url, "://");
                if (schemeEnd) {
                    const char* hostStart = schemeEnd + 3;
                    bool authValid = true;
                    size_t authLen = 0;
                    while (hostStart[authLen] && hostStart[authLen] != '/' && hostStart[authLen] != '?' && hostStart[authLen] != '#') {
                        unsigned char ch = (unsigned char)hostStart[authLen];
                        if (ch == '@' || ch <= 0x20) { authValid = false; break; }
                        authLen++;
                    }
                    if (authValid && authLen > 0) {
                        char host[128];
                        size_t hi = 0;
                        while (hi < authLen && hostStart[hi] != ':' && hi + 1 < sizeof(host)) {
                            host[hi] = hostStart[hi];
                            hi++;
                        }
                        host[hi] = '\0';
                        bool portValid = true;
                        if (hi < authLen) {
                            if (hostStart[hi] != ':') {
                                portValid = false;
                            } else {
                                size_t pi = hi + 1;
                                unsigned int portVal = 0;
                                if (pi >= authLen) portValid = false;
                                while (pi < authLen) {
                                    if (hostStart[pi] < '0' || hostStart[pi] > '9') { portValid = false; break; }
                                    portVal = portVal * 10u + (unsigned int)(hostStart[pi] - '0');
                                    if (portVal > 65535u) { portValid = false; break; }
                                    pi++;
                                }
                                if (portVal == 0u) portValid = false;
                            }
                        }
                        unsigned int a = 0, b = 0, c = 0, d = 0;
                        char extra = '\0';
                        if (portValid &&
                            sscanf(host, "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) == 4 &&
                            a <= 255 && b <= 255 && c <= 255 && d <= 255) {
                            char canonIp[20];
                            snprintf(canonIp, sizeof(canonIp), "%u.%u.%u.%u", a, b, c, d);
                            if (strcmp(host, canonIp) == 0) {
                                bool isLoopback = (a == 127 || a == 0);
                                bool isMetadata = (a == 169 && b == 254 && c == 169 && d == 254);
                                bool isSelf = (localIpCopy[0] && strcmp(canonIp, localIpCopy) == 0);
                                bool isLan = (a == 10) ||
                                             (a == 172 && b >= 16 && b <= 31) ||
                                             (a == 192 && b == 168) ||
                                             (a == 169 && b == 254 && !isMetadata) ||
                                             (peerIp && peerIp[0] && strcmp(canonIp, peerIp) == 0);
                                lanHostOk = isLan && !isLoopback && !isMetadata && !isSelf;
                            }
                        }
                    }
                }
            }
            if (!lanHostOk) {
                SendHttpStatusJson(conn, 400, "Bad Request",
                    "{\"status\":\"fail\",\"reachable\":false,\"error\":\"URL must target a non-loopback LAN IPv4 host\"}\n");
            } else {
                int httpCode = 0, rttMs = 0, sceErr = 0;
                bool ok = HttpHelper_ProbeUrl(url, &httpCode, &rttMs, &sceErr);
                char json[384];
                snprintf(json, sizeof(json),
                    "{\"status\":\"ok\",\"reachable\":%s,\"httpCode\":%d,\"rttMs\":%d,\"error\":%d}\n",
                    ok ? "true" : "false", httpCode, rttMs, sceErr);
                WebServer_SendSuccess(conn, json);
            }
        }
    } else if (strcmp(cleanPath, "/api/status") == 0) {
        int cpuTempC = -1, socTempC = -1;
        SystemInfo_GetTemperatures(&cpuTempC, &socTempC);
        char ipCopy[32];
        CopyLocalIp(ipCopy, sizeof(ipCopy));
        int activeTasks = inst ? inst->GetActiveTaskCount() : 0;
        bool diagGfx = false, diagFlip = false;
        int diagGfxErr = 0, diagSplash = 0;
        uint32_t diagFrames = 0;
        pthread_mutex_lock(&s_diagMutex);
        diagGfx = s_diagHasGraphics;
        diagGfxErr = s_diagGraphicsError;
        diagFlip = s_diagFirstFlipDone;
        diagFrames = s_diagFrameCount;
        diagSplash = s_diagSplashRet;
        pthread_mutex_unlock(&s_diagMutex);
        bool instInit = (inst && inst->IsInitialized());
        int instErr = inst ? inst->GetLastError() : -1;
        bool sandboxed = !jbc_is_sandbox_escaped();
        bool storageOk = SystemInfo_IsStorageReadable();
        bool daemonMode = s_daemonMode.load(std::memory_order_acquire);
        bool running = s_running.load(std::memory_order_acquire);
        char senderIp[32] = {0};
        int senderPort = 0;
        WebServer_GetLastSender(senderIp, sizeof(senderIp), &senderPort);
        char escSenderIp[48];
        Storm_JsonEscape(senderIp, escSenderIp, sizeof(escSenderIp));
        char json[1280];
        snprintf(json, sizeof(json),
            "{\"status\":\"ok\",\"app\":\"STORM PS4 PKG INSTALLER\",\"version\":\"" APP_VERSION "\","
            "\"daemon\":%s,\"mode\":\"%s\","
            "\"ip\":\"%s\",\"running\":%s,\"activeTasks\":%d,\"cpuTempC\":%d,\"socTempC\":%d,"
            "\"lastSenderIp\":\"%s\",\"lastSenderPort\":%d,"
            "\"hasGraphics\":%s,\"graphicsError\":%d,\"firstFlipDone\":%s,\"frameCount\":%u,\"splashRet\":%d,"
            "\"installerInitialized\":%s,\"installerError\":%d,\"jailbreakMethod\":\"%s\",\"sandboxed\":%s,\"storageReadable\":%s}\n",
            daemonMode ? "true" : "false", daemonMode ? "prx" : "app",
            ipCopy, running ? "true" : "false", activeTasks, cpuTempC, socTempC,
            escSenderIp, senderPort,
            diagGfx ? "true" : "false", diagGfxErr, diagFlip ? "true" : "false", (unsigned int)diagFrames, diagSplash,
            instInit ? "true" : "false", instErr, jbc_get_method(), sandboxed ? "true" : "false", storageOk ? "true" : "false");
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/") == 0) {
        char json[2048];
        BuildDiscoverJson(json, sizeof(json));
        WebServer_SendSuccess(conn, json);
    } else {
        SendHttpStatusJson(conn, 404, "Not Found", "{\"status\":\"fail\",\"error_code\":404,\"error\":\"Endpoint not found\"}\n");
    }

    free(buffer);
}

int WebServer_GetPrimaryPort() { return s_primaryPort; }
int WebServer_GetRpiPort() { return s_rpiPort; }
int WebServer_GetPkgFlowPort() { return s_pkgFlowPort; }
int WebServer_GetDiscoveryPort() { return s_discoveryPort; }
bool WebServer_IsPrimaryPortActive() {
    return s_primaryActive.load(std::memory_order_acquire);
}
bool WebServer_IsRpiPortActive() {
    pthread_mutex_lock(&s_sockMutex);
    bool act = (s_serverSocketRpi >= 0);
    pthread_mutex_unlock(&s_sockMutex);
    return act;
}
bool WebServer_IsPkgFlowPortActive() {
    pthread_mutex_lock(&s_sockMutex);
    bool act = (s_serverSocketPkgFlow >= 0);
    pthread_mutex_unlock(&s_sockMutex);
    return act;
}
bool WebServer_IsDiscoveryActive() {
    pthread_mutex_lock(&s_sockMutex);
    bool act = (s_udpDiscoverySocket >= 0);
    pthread_mutex_unlock(&s_sockMutex);
    return act;
}

static int CreateBoundSocket(int port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return -1;
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);
    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);
    if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        close(sock);
        return -2;
    }
    if (listen(sock, 32) != 0) {
        close(sock);
        return -3;
    }
    return sock;
}

static int CreateUdpBeaconSocket(int port) {
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) return -1;
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);
    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    int bcast = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &bcast, sizeof(bcast));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);
    if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        close(sock);
        return -2;
    }
    return sock;
}

int WebServer_Start(int port, int rpiPort, int pkgFlowPort) {
    pthread_mutex_lock(&s_sockMutex);
    if (s_serverSocketPrimary >= 0) { close(s_serverSocketPrimary); s_serverSocketPrimary = -1; }
    if (s_serverSocketRpi >= 0) { close(s_serverSocketRpi); s_serverSocketRpi = -1; }
    if (s_serverSocketPkgFlow >= 0) { close(s_serverSocketPkgFlow); s_serverSocketPkgFlow = -1; }
    if (s_udpDiscoverySocket >= 0) { close(s_udpDiscoverySocket); s_udpDiscoverySocket = -1; }

    s_primaryPort = port;
    s_rpiPort = rpiPort;
    s_pkgFlowPort = pkgFlowPort;
    s_discoveryPort = STORM_DISCOVERY_UDP_PORT;

    s_serverSocketPrimary = CreateBoundSocket(s_primaryPort);
    if (s_serverSocketPrimary < 0) {
        snprintf(s_lastError, sizeof(s_lastError), "bind() failed on primary port %d", s_primaryPort);
    }
    if (rpiPort > 0 && rpiPort != port) {
        s_serverSocketRpi = CreateBoundSocket(rpiPort);
    }
    if (pkgFlowPort > 0 && pkgFlowPort != port && pkgFlowPort != rpiPort) {
        s_serverSocketPkgFlow = CreateBoundSocket(pkgFlowPort);
    }
    s_udpDiscoverySocket = CreateUdpBeaconSocket(s_discoveryPort);
    s_primaryActive.store(s_serverSocketPrimary >= 0, std::memory_order_release);
    s_rpiActive.store(s_serverSocketRpi >= 0, std::memory_order_release);
    s_pkgFlowActive.store(s_serverSocketPkgFlow >= 0, std::memory_order_release);
    bool anyTcp = (s_serverSocketPrimary >= 0 || s_serverSocketRpi >= 0 || s_serverSocketPkgFlow >= 0);
    Log("WebServer " APP_VERSION ": primary=%d(%d) rpi=%d(%d) pkgflow=%d(%d) udp=%d(%d)",
        s_primaryPort, s_serverSocketPrimary >= 0, s_rpiPort, s_serverSocketRpi >= 0,
        s_pkgFlowPort, s_serverSocketPkgFlow >= 0, s_discoveryPort, s_udpDiscoverySocket >= 0);
    pthread_mutex_unlock(&s_sockMutex);

    if (!anyTcp) {
        s_running.store(false, std::memory_order_release);
        return -1;
    }
    s_running.store(true, std::memory_order_release);
    return 0;
}

void WebServer_RequestStop() {
    s_running.store(false, std::memory_order_release);
}

void WebServer_Stop() {
    s_running.store(false, std::memory_order_release);
    s_primaryActive.store(false, std::memory_order_release);
    s_rpiActive.store(false, std::memory_order_release);
    s_pkgFlowActive.store(false, std::memory_order_release);
    pthread_mutex_lock(&s_sockMutex);
    if (s_serverSocketPrimary >= 0) { close(s_serverSocketPrimary); s_serverSocketPrimary = -1; }
    if (s_serverSocketRpi >= 0) { close(s_serverSocketRpi); s_serverSocketRpi = -1; }
    if (s_serverSocketPkgFlow >= 0) { close(s_serverSocketPkgFlow); s_serverSocketPkgFlow = -1; }
    if (s_udpDiscoverySocket >= 0) { close(s_udpDiscoverySocket); s_udpDiscoverySocket = -1; }
    pthread_mutex_unlock(&s_sockMutex);
    // Unblock any active client read/send calls so shutdown drains cleanly without UAF
    pthread_mutex_lock(&s_connMutex);
    for (int i = 0; i < MAX_ACTIVE_CONNS; i++) {
        if (s_activeSocks[i] >= 0) {
            shutdown(s_activeSocks[i], SHUT_RDWR);
        }
    }
    pthread_mutex_unlock(&s_connMutex);
}

bool WebServer_WaitForDrain(int timeoutMs) {
    int waited = 0;
    while (waited < timeoutMs) {
        pthread_mutex_lock(&s_connMutex);
        int active = s_activeConns;
        pthread_mutex_unlock(&s_connMutex);
        int refs = s_installerRefs.load(std::memory_order_acquire);
        if (active <= 0 && refs <= 0) return true;
        Thread_Sleep(20);
        waited += 20;
    }
    pthread_mutex_lock(&s_connMutex);
    int active = s_activeConns;
    pthread_mutex_unlock(&s_connMutex);
    int refs = s_installerRefs.load(std::memory_order_acquire);
    return (active <= 0 && refs <= 0);
}

bool WebServer_IsRunning() {
    if (!s_running.load(std::memory_order_acquire)) return false;
    pthread_mutex_lock(&s_sockMutex);
    bool any = (s_serverSocketPrimary >= 0 || s_serverSocketRpi >= 0 || s_serverSocketPkgFlow >= 0);
    pthread_mutex_unlock(&s_sockMutex);
    return any;
}

const char* WebServer_GetLastError() { return s_lastError; }

static void* HttpConnThread(void* arg) {
    ConnCtx* ctx = (ConnCtx*)arg;
    int doneSock = ctx->sock;
    int slot = ctx->sockSlot;
    s_installerRefs.fetch_add(1, std::memory_order_acq_rel);
    HandleRequest(doneSock, ctx->peerIp);
    s_installerRefs.fetch_sub(1, std::memory_order_acq_rel);
    free(ctx);
    // Clear tracking slot BEFORE close(doneSock) to prevent fd-reuse race on shutdown()
    pthread_mutex_lock(&s_connMutex);
    if (slot >= 0 && slot < MAX_ACTIVE_CONNS && s_activeSocks[slot] == doneSock) {
        s_activeSocks[slot] = -1;
    }
    s_activeConns--;
    pthread_mutex_unlock(&s_connMutex);
    close(doneSock);
    return NULL;
}

static void PollUdpDiscovery(int udpSock) {
    if (udpSock < 0) return;
    char recvBuf[256];
    struct sockaddr_in clientAddr;
    socklen_t addrLen = sizeof(clientAddr);
    for (int i = 0; i < 4; i++) {
        memset(recvBuf, 0, sizeof(recvBuf));
        addrLen = sizeof(clientAddr);
        ssize_t n = recvfrom(udpSock, recvBuf, sizeof(recvBuf) - 1, 0,
                             (struct sockaddr*)&clientAddr, &addrLen);
        if (n <= 0) break;
        if (strstr(recvBuf, "STORM_PS4_DISCOVER")) {
            char peerIp[32] = {0};
            inet_ntop(AF_INET, &clientAddr.sin_addr, peerIp, sizeof(peerIp));
            int cPort = (int)ExtractJsonLong(recvBuf, "catalogPort");
            if (cPort <= 0) cPort = (int)ExtractJsonLong(recvBuf, "catalog_port");
            if (cPort <= 0) {
                const char* colon = strchr(recvBuf, ':');
                if (colon && colon[1] >= '0' && colon[1] <= '9') cPort = atoi(colon + 1);
            }
            if (cPort <= 0) {
                const char* pTag = strstr(recvBuf, "port=");
                if (pTag) cPort = atoi(pTag + 5);
            }
            UpdateLastSender(peerIp, cPort);

            char reply[1400];
            BuildDiscoverJson(reply, sizeof(reply));
            sendto(udpSock, reply, strlen(reply), 0,
                   (struct sockaddr*)&clientAddr, addrLen);
        }
    }
}

static void PollHttpListener(int listenSock) {
    if (listenSock < 0) return;
    for (int i = 0; i < 8; i++) {
        pthread_mutex_lock(&s_connMutex);
        bool atCap = (s_activeConns >= MAX_ACTIVE_CONNS);
        pthread_mutex_unlock(&s_connMutex);
        if (atCap) break;

        struct sockaddr_in clientAddr;
        socklen_t addrLen = sizeof(clientAddr);
        int conn = accept(listenSock, (struct sockaddr*)&clientAddr, &addrLen);
        if (conn < 0) break;

        int cflags = fcntl(conn, F_GETFL, 0);
        if (cflags >= 0) fcntl(conn, F_SETFL, cflags & ~O_NONBLOCK);
        struct timeval sndTv;
        sndTv.tv_sec = 4;
        sndTv.tv_usec = 0;
        setsockopt(conn, SOL_SOCKET, SO_SNDTIMEO, &sndTv, sizeof(sndTv));
#ifdef SO_NOSIGPIPE
        int nosig = 1;
        setsockopt(conn, SOL_SOCKET, SO_NOSIGPIPE, &nosig, sizeof(nosig));
#endif
#ifdef TCP_NODELAY
        int nodelay = 1;
        setsockopt(conn, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));
#endif

        pthread_mutex_lock(&s_connMutex);
        if (s_activeConns >= MAX_ACTIVE_CONNS) {
            pthread_mutex_unlock(&s_connMutex);
            close(conn);
            break;
        }
        int sockSlot = -1;
        for (int sidx = 0; sidx < MAX_ACTIVE_CONNS; sidx++) {
            if (s_activeSocks[sidx] < 0) { s_activeSocks[sidx] = conn; sockSlot = sidx; break; }
        }
        s_activeConns++;
        pthread_mutex_unlock(&s_connMutex);

        ConnCtx* ctx = (ConnCtx*)malloc(sizeof(ConnCtx));
        if (!ctx) {
            pthread_mutex_lock(&s_connMutex);
            if (sockSlot >= 0) s_activeSocks[sockSlot] = -1;
            s_activeConns--;
            pthread_mutex_unlock(&s_connMutex);
            close(conn);
            continue;
        }
        ctx->sock = conn;
        ctx->sockSlot = sockSlot;
        ctx->peerIp[0] = '\0';
        inet_ntop(AF_INET, &clientAddr.sin_addr, ctx->peerIp, sizeof(ctx->peerIp));

        pthread_t th;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        pthread_attr_setstacksize(&attr, 256 * 1024);
        if (pthread_create(&th, &attr, HttpConnThread, ctx) != 0) {
            pthread_mutex_lock(&s_connMutex);
            if (sockSlot >= 0) s_activeSocks[sockSlot] = -1;
            s_activeConns--;
            pthread_mutex_unlock(&s_connMutex);
            close(conn);
            free(ctx);
        }
        pthread_attr_destroy(&attr);
    }
}

void WebServer_SetDaemonMode(bool enabled) {
    s_daemonMode.store(enabled, std::memory_order_release);
}

bool WebServer_IsDaemonMode() {
    return s_daemonMode.load(std::memory_order_acquire);
}

bool WebServer_ProbeLocalDaemon(int port) {
    if (port <= 0 || port > 65535) return false;
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return false;

    int flags = fcntl(sock, F_GETFL, 0);
    if (flags < 0 || fcntl(sock, F_SETFL, flags | O_NONBLOCK) != 0) {
        close(sock);
        return false;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    int rc = connect(sock, (struct sockaddr*)&addr, sizeof(addr));
    if (rc < 0) {
        if (errno != EINPROGRESS) {
            close(sock);
            return false;
        }
        uint64_t connectDeadlineUs = sceKernelGetProcessTime() + 150000ULL;
        while (true) {
            uint64_t nowUs = sceKernelGetProcessTime();
            if (nowUs >= connectDeadlineUs) {
                close(sock);
                return false;
            }
            int remMs = (int)((connectDeadlineUs - nowUs + 999ULL) / 1000ULL);
            if (remMs < 1) remMs = 1;
            struct pollfd pfd;
            pfd.fd = sock;
            pfd.events = POLLOUT;
            pfd.revents = 0;
            int pr = poll(&pfd, 1, remMs);
            if (pr < 0 && errno == EINTR) continue;
            if (pr <= 0 || !(pfd.revents & (POLLOUT | POLLERR | POLLHUP))) {
                close(sock);
                return false;
            }
            break;
        }
        int soErr = 0;
        socklen_t errLen = sizeof(soErr);
        if (getsockopt(sock, SOL_SOCKET, SO_ERROR, &soErr, &errLen) != 0 || soErr != 0) {
            close(sock);
            return false;
        }
    }

    if (fcntl(sock, F_SETFL, flags & ~O_NONBLOCK) != 0) {
        close(sock);
        return false;
    }
    struct timeval ioTv;
    ioTv.tv_sec = 0;
    ioTv.tv_usec = 200000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &ioTv, sizeof(ioTv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &ioTv, sizeof(ioTv));

    static const char req[] = "GET /api/status HTTP/1.0\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n";
    size_t reqLen = sizeof(req) - 1;
    size_t sent = 0;
    uint64_t sendDeadlineUs = sceKernelGetProcessTime() + 400000ULL;
    while (sent < reqLen) {
        if (sceKernelGetProcessTime() >= sendDeadlineUs) {
            close(sock);
            return false;
        }
        ssize_t n = send(sock, req + sent, reqLen - sent, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            close(sock);
            return false;
        }
        sent += (size_t)n;
    }

    char buf[1025];
    size_t total = 0;
    uint64_t recvDeadlineUs = sceKernelGetProcessTime() + 400000ULL;
    while (total < sizeof(buf) - 1) {
        if (sceKernelGetProcessTime() >= recvDeadlineUs) break;
        ssize_t n = recv(sock, buf + total, sizeof(buf) - 1 - total, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        total += (size_t)n;
    }
    buf[total] = '\0';
    close(sock);

    bool status200 = (strncmp(buf, "HTTP/1.0 200", 12) == 0 || strncmp(buf, "HTTP/1.1 200", 12) == 0) &&
                     (buf[12] == ' ' || buf[12] == '\r' || buf[12] == '\n');
    if (!status200) return false;
    const char* respBody = strstr(buf, "\r\n\r\n");
    if (!respBody) return false;
    respBody += 4;
    return (strstr(respBody, "\"daemon\":true") != NULL || strstr(respBody, "\"daemon\": true") != NULL);
}

void WebServer_Process() {
    if (!s_running.load(std::memory_order_acquire)) return;

    int socks[4];
    pthread_mutex_lock(&s_sockMutex);
    socks[0] = s_udpDiscoverySocket;
    socks[1] = s_serverSocketPrimary;
    socks[2] = s_serverSocketRpi;
    socks[3] = s_serverSocketPkgFlow;
    pthread_mutex_unlock(&s_sockMutex);

    struct pollfd pfds[4];
    int pCount = 0;
    for (int i = 0; i < 4; i++) {
        if (socks[i] >= 0) {
            pfds[pCount].fd = socks[i];
            pfds[pCount].events = POLLIN;
            pfds[pCount].revents = 0;
            pCount++;
        }
    }
    if (pCount == 0) return;

    int timeoutMs = s_daemonMode.load(std::memory_order_acquire) ? 15 : 5;
    int ready = poll(pfds, (nfds_t)pCount, timeoutMs);
    if (ready < 0) {
        if (errno == EINTR) return;
        static uint64_t s_lastSelErrLogUs = 0;
        uint64_t nowUs = sceKernelGetProcessTime();
        if (nowUs - s_lastSelErrLogUs >= 1000000ULL) {
            s_lastSelErrLogUs = nowUs;
            Log("WebServer_Process: poll() error errno=%d", errno);
        }
        Thread_Sleep(50);
        return;
    }
    if (ready == 0) return;
    if (!s_running.load(std::memory_order_acquire)) return;

    // Dispatch WITHOUT holding s_sockMutex so slow statvfs() on USB drives never blocks WebServer_Stop()
    for (int i = 0; i < pCount; i++) {
        if ((pfds[i].revents & POLLIN) == 0) continue;
        if (pfds[i].fd == socks[0]) {
            PollUdpDiscovery(socks[0]);
        } else {
            PollHttpListener(pfds[i].fd);
        }
    }
}
