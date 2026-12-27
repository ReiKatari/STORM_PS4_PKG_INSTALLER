#include "../include/WebServer.h"
#include "../include/Common.h"
#include "../include/Installer.h"
#include "../include/SystemInfo.h"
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
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <dlfcn.h>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#define APP_VERSION "2.1.4"
#define MAX_HTTP_BUF (64 * 1024)
#define INSTALL_QUEUE_MAX 64
#define MAX_ACTIVE_CONNS 8

static int s_serverSocketPrimary = -1;
static int s_serverSocketRpi = -1;
static int s_serverSocketPkgFlow = -1;
static int s_udpDiscoverySocket = -1;
static int s_primaryPort = 12813;
static int s_rpiPort = 12800;
static int s_pkgFlowPort = 12801;
static int s_discoveryPort = STORM_DISCOVERY_UDP_PORT;
static bool s_running = false;
static char s_localIp[32] = "0.0.0.0";
static char s_lastError[256] = {0};
static Installer* s_installer = nullptr;

static pthread_mutex_t s_connMutex = PTHREAD_MUTEX_INITIALIZER;
static volatile int s_activeConns = 0;

static pthread_mutex_t s_senderMutex = PTHREAD_MUTEX_INITIALIZER;
static char s_lastSenderIp[32] = {0};
static int s_lastSenderHttpPort = 0;

struct ConnCtx {
    int sock;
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
            s_lastSenderHttpPort = port;
            pthread_mutex_unlock(&s_senderMutex);
        }
        return;
    }
    pthread_mutex_lock(&s_senderMutex);
    strncpy(s_lastSenderIp, ip, sizeof(s_lastSenderIp) - 1);
    s_lastSenderIp[sizeof(s_lastSenderIp) - 1] = '\0';
    if (port > 0 && port <= 65535) {
        s_lastSenderHttpPort = port;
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

static int ExtractQueryInt(const char* endpoint, const char* key) {
    if (!endpoint || !key) return 0;
    const char* q = strchr(endpoint, '?');
    if (!q) return 0;
    q++;
    size_t klen = strlen(key);
    while (*q) {
        if (strncmp(q, key, klen) == 0 && q[klen] == '=') {
            return atoi(q + klen + 1);
        }
        const char* amp = strchr(q, '&');
        if (!amp) break;
        q = amp + 1;
    }
    return 0;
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
        if (!s_installer) continue;
        Log("InstallWorker: processing slot=%d overwrite=%d url=%s", job.reservedTaskId, job.overwrite ? 1 : 0, job.url);
        s_installer->ProcessReservedInstall(job.reservedTaskId, job.url, job.title, job.fileSize, job.overwrite);
    }
}

struct WsNotifyReq {
    int type;
    int unk0;
    int targetId;
    char message[1024];
    char uri[1024];
    char unk1[1024];
};

static void ShowNotification(const char* text) {
    WsNotifyReq req;
    memset(&req, 0, sizeof(req));
    req.type = 0;
    req.targetId = -1;
    strncpy(req.message, text, sizeof(req.message) - 1);
    sceKernelSendNotificationRequest(0, (OrbisNotificationRequest*)&req, sizeof(req), 0);
}

void WebServer_SetInstaller(Installer* inst) { s_installer = inst; }
void WebServer_SetLocalIp(const char* ip) {
    if (ip && ip[0]) {
        strncpy(s_localIp, ip, sizeof(s_localIp) - 1);
        s_localIp[sizeof(s_localIp) - 1] = '\0';
    }
}

static void JsonEscapeWs(const char* src, char* dst, size_t dstSize) {
    if (!dst || dstSize == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t o = 0;
    for (size_t i = 0; src[i] != '\0' && o + 2 < dstSize; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"' || c == '\\') { dst[o++] = '\\'; dst[o++] = (char)c; }
        else if (c == '\n' || c == '\r' || c == '\t') dst[o++] = ' ';
        else if (c >= 0x20) dst[o++] = (char)c;
    }
    dst[o] = '\0';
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

// Complete HTTP request reader: handles split TCP packets (headers + JSON body arriving separately!)
static int ReadFullHttpRequest(int conn, char* buffer, int maxLen) {
    struct timeval tv;
    tv.tv_sec = 4;
    tv.tv_usec = 0;
    setsockopt(conn, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    int total = 0;
    int headerEnd = -1;
    int contentLength = -1;

    while (total < maxLen - 1) {
        ssize_t n = read(conn, buffer + total, (size_t)(maxLen - 1 - total));
        if (n <= 0) break;
        total += (int)n;
        buffer[total] = '\0';

        if (headerEnd < 0) {
            char* sep = strstr(buffer, "\r\n\r\n");
            if (sep) {
                headerEnd = (int)(sep - buffer) + 4;
                const char* cl = FindHeaderCaseInsensitive(buffer, (size_t)headerEnd, "Content-Length");
                if (cl) {
                    while (*cl == ' ' || *cl == '\t') cl++;
                    contentLength = atoi(cl);
                    if (contentLength < 0) contentLength = 0;
                    int maxBody = maxLen - 1 - headerEnd;
                    if (contentLength > maxBody) contentLength = maxBody;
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
    return total;
}

static bool ExtractJsonString(const char* json, const char* key, char* out, int maxLen) {
    if (!json || !key || !out || maxLen <= 1) return false;
    out[0] = '\0';
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* k = strstr(json, pat);
    if (!k) return false;
    const char* after = k + strlen(pat);
    while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
    if (*after != ':') return false;
    const char* val = after + 1;
    while (*val == ' ' || *val == '\t' || *val == '\r' || *val == '\n') val++;
    if (*val != '"') return false;
    val++;
    int i = 0;
    while (*val && *val != '"' && i < maxLen - 1) {
        if (*val == '\\' && val[1] == '/') {
            out[i++] = '/';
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
    const char* urlStart = strstr(json, "http");
    if (!urlStart) return;
    int i = 0;
    while (urlStart[i] && urlStart[i] != '"' && urlStart[i] != '}' && urlStart[i] != ']' && urlStart[i] != ' ' && i < maxLen - 1) {
        outUrl[i] = urlStart[i];
        i++;
    }
    outUrl[i] = '\0';
    char* src = outUrl;
    char* dst = outUrl;
    while (*src) {
        if (*src == '\\' && *(src + 1) == '/') src++;
        *dst++ = *src++;
    }
    *dst = '\0';
}

static uint64_t ExtractJsonLong(const char* json, const char* key) {
    if (!json || !key) return 0;
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* k = strstr(json, pat);
    if (!k) return 0;
    const char* after = k + strlen(pat);
    while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
    if (*after != ':') return 0;
    const char* val = after + 1;
    while (*val && (*val == ' ' || *val == '\t' || *val == '"')) val++;
    if (*val < '0' || *val > '9') return 0;
    return strtoull(val, NULL, 10);
}

static bool ExtractJsonBool(const char* json, const char* key, bool defVal) {
    if (!json || !key) return defVal;
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* k = strstr(json, pat);
    if (!k) return defVal;
    const char* after = k + strlen(pat);
    while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
    if (*after != ':') return defVal;
    const char* val = after + 1;
    while (*val == ' ' || *val == '\t' || *val == '\r' || *val == '\n' || *val == '"') val++;
    if (strncasecmp(val, "true", 4) == 0 || *val == '1') return true;
    if (strncasecmp(val, "false", 5) == 0 || *val == '0') return false;
    return defVal;
}

static int ExtractTaskId(const char* body) {
    const char* tidStr = strstr(body, "task_id");
    if (!tidStr) tidStr = strstr(body, "taskId");
    if (!tidStr) return -1;
    const char* colon = strchr(tidStr, ':');
    if (!colon) return -1;
    const char* num = colon + 1;
    while (*num && (*num < '0' || *num > '9')) num++;
    return *num ? atoi(num) : -1;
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

static void AppendSnprintfWs(char* buf, size_t cap, int* pos, const char* fmt, ...) {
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

static int BuildVolumesJsonArray(char* out, size_t outSize, uint64_t* outUserTotal, uint64_t* outUserFree) {
    StorageInfo volumes[MAX_STORAGE_VOLUMES];
    int vCount = SystemInfo_GetAllVolumes(volumes, MAX_STORAGE_VOLUMES);
    if (outUserTotal) *outUserTotal = 0;
    if (outUserFree) *outUserFree = 0;
    int pos = 0;
    const size_t bodyLimit = (outSize > 16) ? (outSize - 16) : outSize;
    AppendSnprintfWs(out, bodyLimit, &pos, "[");
    for (int i = 0; i < vCount && (size_t)pos + 192 < bodyLimit; i++) {
        if (strcmp(volumes[i].id, "user") == 0) {
            if (outUserTotal) *outUserTotal = volumes[i].totalBytes;
            if (outUserFree) *outUserFree = volumes[i].freeBytes;
        }
        AppendSnprintfWs(out, bodyLimit, &pos,
            "%s{\"id\":\"%s\",\"path\":\"%s\",\"available\":true,"
            "\"totalBytes\":%llu,\"freeBytes\":%llu,\"availableBytes\":%llu,\"usedBytes\":%llu}",
            i > 0 ? "," : "", volumes[i].id, volumes[i].path,
            (unsigned long long)volumes[i].totalBytes,
            (unsigned long long)volumes[i].freeBytes,
            (unsigned long long)volumes[i].freeBytes,
            (unsigned long long)volumes[i].usedBytes);
    }
    AppendSnprintfWs(out, outSize, &pos, "]");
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

    snprintf(out, outSize,
        "{\"status\":\"ok\",\"app\":\"STORM PS4 PKG INSTALLER\",\"service\":\"PackegeFlowService\","
        "\"version\":\"" APP_VERSION "\",\"ip\":\"%s\","
        "\"ports\":{\"storm\":%d,\"rpi\":%d,\"pkgflow\":%d,\"ftp\":2121,\"discovery_udp\":%d},"
        "\"ports_active\":{\"storm\":%s,\"rpi\":%s,\"pkgflow\":%s},"
        "\"model\":\"%s\",\"family\":\"%s\",\"firmware\":\"%s\","
        "\"hen\":\"%s\",\"hen_version\":\"%s\",\"lang\":\"%s\","
        "\"cpuTempC\":%d,\"socTempC\":%d,\"defaultVolume\":\"%s\","
        "\"storage\":{\"totalBytes\":%llu,\"freeBytes\":%llu},\"volumes\":%s}\n",
        s_localIp, s_primaryPort, s_rpiPort, s_pkgFlowPort, s_discoveryPort,
        s_serverSocketPrimary >= 0 ? "true" : "false",
        s_serverSocketRpi >= 0 ? "true" : "false",
        s_serverSocketPkgFlow >= 0 ? "true" : "false",
        sys->modelName, sys->isNeo ? "PS4 Pro" : "PS4", sys->firmwareStr,
        sys->henName, sys->henVersion, Localization_GetLanguageCode(),
        cpuTempC, socTempC, defaultVol,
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

void WebServer_SendSuccess(int clientSocket, const char* jsonBody) {
    size_t bodyLen = strlen(jsonBody);
    char header[512];
    int hLen = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "Connection: close\r\n"
        "Content-Length: %zu\r\n"
        "\r\n", bodyLen);
    SendAll(clientSocket, header, (size_t)hLen);
    SendAll(clientSocket, jsonBody, bodyLen);
}

void WebServer_SendError(int clientSocket, int errorCode, const char* message) {
    char esc[256];
    JsonEscapeWs(message, esc, sizeof(esc));
    char body[512];
    snprintf(body, sizeof(body), "{\"status\":\"fail\",\"success\":false,\"error_code\":%d,\"error\":\"%s\"}\n", errorCode, esc);
    WebServer_SendSuccess(clientSocket, body);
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
    if (strlen(url) == 0) {
        WebServer_SendError(conn, -1, "No URL provided");
        return;
    }
    if (!s_installer) {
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
    if (catalogPort <= 0) catalogPort = ExtractQueryInt(endpoint, "catalogPort");
    if (catalogPort <= 0) catalogPort = ExtractQueryInt(endpoint, "catalog_port");
    if (catalogPort <= 0) catalogPort = ExtractPortFromUrl(url);
    UpdateLastSender(peerIp, catalogPort);

    if (fileSize > 0 && !SystemInfo_CheckHasEnoughSpace(fileSize)) {
        ShowNotification(Loc(STR_ERR_NO_SPACE));
        WebServer_SendError(conn, (int)0x80990001, "Not enough free disk space on PS4");
        return;
    }

    bool doubleSpaceWarning = (fileSize > 0 && !SystemInfo_HasDoubleSpace(fileSize));

    int slotId = s_installer->ReserveInstallSlot(url, title, fileSize, overwrite);
    if (slotId < 0) {
        WebServer_SendError(conn, slotId, "Task queue full or invalid URL");
        return;
    }

    if (slotId >= 80000) {
        if (!EnqueueInstallJob(slotId, url, title, fileSize, overwrite)) {
            WebServer_SendError(conn, -3, "Install worker queue full");
            return;
        }
    }

    char escUrl[2200];
    JsonEscapeWs(url, escUrl, sizeof(escUrl));
    char json[2688];
    if (pkgFlowFormat) {
        snprintf(json, sizeof(json),
            "{\"service\":\"PackegeFlowService\",\"status\":\"queued\",\"requestId\":\"%s\",\"taskId\":%d,\"doubleSpaceWarning\":%s}\n",
            reqId, slotId, doubleSpaceWarning ? "true" : "false");
    } else {
        snprintf(json, sizeof(json),
            "{\"success\":true,\"status\":\"Package queued\",\"task_id\":%d,\"doubleSpaceWarning\":%s,\"url\":\"%s\"}\n",
            slotId, doubleSpaceWarning ? "true" : "false", escUrl);
    }
    WebServer_SendSuccess(conn, json);
}

static void HandleGetTaskProgress(int conn, const char* body) {
    int taskId = ExtractTaskId(body);
    if (taskId < 0 || !s_installer) {
        WebServer_SendError(conn, -1, "Invalid task_id");
        return;
    }
    InstallTask* tasks = (InstallTask*)malloc(sizeof(InstallTask) * MAX_TASKS);
    if (!tasks) {
        WebServer_SendError(conn, -500, "OOM");
        return;
    }
    int count = s_installer->GetTasks(tasks, MAX_TASKS);
    bool found = false;
    for (int i = 0; i < count; i++) {
        if (tasks[i].taskId == taskId || (tasks[i].reservedTaskId != 0 && tasks[i].reservedTaskId == taskId)) {
            char json[512];
            snprintf(json, sizeof(json),
                "{\"status\":\"success\",\"task_id\":%d,\"reserved_task_id\":%d,\"progress\":%.2f,\"state\":\"%s\",\"category\":\"%s\",\"total_size\":%llu}\n",
                tasks[i].taskId, tasks[i].reservedTaskId, tasks[i].progress * 100.0f, tasks[i].status, tasks[i].category,
                (unsigned long long)tasks[i].totalSize);
            WebServer_SendSuccess(conn, json);
            found = true;
            break;
        }
    }
    free(tasks);
    if (!found) WebServer_SendError(conn, -1, "Task not found");
}

static void HandleListTasks(int conn) {
    if (!s_installer) {
        WebServer_SendError(conn, -1, "Installer not initialized");
        return;
    }
    const int jsonCap = 64 * 1024;
    InstallTask* tasks = (InstallTask*)malloc(sizeof(InstallTask) * MAX_TASKS);
    char* json = (char*)malloc((size_t)jsonCap);
    if (!tasks || !json) {
        if (tasks) free(tasks);
        if (json) free(json);
        WebServer_SendError(conn, -500, "OOM");
        return;
    }
    int count = s_installer->GetTasks(tasks, MAX_TASKS);
    int pos = 0;
    const size_t bodyLimit = (size_t)(jsonCap - 32);
    AppendSnprintfWs(json, bodyLimit, &pos, "{\"status\":\"success\",\"tasks\":[");
    for (int i = 0; i < count && (size_t)pos + 420 < bodyLimit; i++) {
        char escTitle[256];
        JsonEscapeWs(tasks[i].title, escTitle, sizeof(escTitle));
        AppendSnprintfWs(json, bodyLimit, &pos,
            "%s{\"task_id\":%d,\"reserved_task_id\":%d,\"title\":\"%s\",\"title_id\":\"%s\",\"progress\":%.2f,\"state\":\"%s\",\"category\":\"%s\",\"size\":%llu}",
            i > 0 ? "," : "", tasks[i].taskId, tasks[i].reservedTaskId, escTitle, tasks[i].titleId,
            tasks[i].progress * 100.0f, tasks[i].status, tasks[i].category,
            (unsigned long long)tasks[i].totalSize);
    }
    AppendSnprintfWs(json, (size_t)jsonCap, &pos, "]}\n");
    WebServer_SendSuccess(conn, json);
    free(tasks);
    free(json);
}

static void HandleRequest(int conn, const char* peerIp) {
    char* buffer = (char*)malloc(MAX_HTTP_BUF);
    if (!buffer) {
        close(conn);
        return;
    }
    int bytesRead = ReadFullHttpRequest(conn, buffer, MAX_HTTP_BUF);
    if (bytesRead <= 0) {
        free(buffer);
        close(conn);
        return;
    }

    char endpoint[256];
    ExtractEndpoint(buffer, endpoint, sizeof(endpoint));

    // Strip query string into cleanPath for exact route matching
    char cleanPath[256];
    strncpy(cleanPath, endpoint, sizeof(cleanPath) - 1);
    cleanPath[sizeof(cleanPath) - 1] = '\0';
    char* qmark = strchr(cleanPath, '?');
    if (qmark) *qmark = '\0';

    char* body = strstr(buffer, "\r\n\r\n");
    body = body ? (body + 4) : buffer;

    bool isPost = (strncmp(buffer, "POST ", 5) == 0);
    if (strncmp(buffer, "OPTIONS", 7) == 0) {
        const char* corsResponse =
            "HTTP/1.1 204 No Content\r\n"
            "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
            "Content-Length: 0\r\n\r\n";
        SendAll(conn, corsResponse, strlen(corsResponse));
        free(buffer);
        close(conn);
        return;
    }

    if (strcmp(cleanPath, "/api/install") == 0) {
        if (!isPost) { WebServer_SendError(conn, 405, "POST required"); }
        else HandleInstallAsync(conn, peerIp, endpoint, body, false);
    } else if (strcmp(cleanPath, "/install/jobs") == 0) {
        if (!isPost) { WebServer_SendError(conn, 405, "POST required"); }
        else HandleInstallAsync(conn, peerIp, endpoint, body, true);
    } else if (strcmp(cleanPath, "/api/get_task_progress") == 0) {
        HandleGetTaskProgress(conn, body);
    } else if (strcmp(cleanPath, "/api/find_task") == 0 || strcmp(cleanPath, "/api/tasks") == 0) {
        HandleListTasks(conn);
    } else if (strcmp(cleanPath, "/api/tasks/clear_finished") == 0) {
        if (s_installer) {
            int removed = s_installer->ClearFinishedTasks();
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"removed\":%d}\n", removed);
            WebServer_SendSuccess(conn, json);
        } else {
            WebServer_SendError(conn, -1, "Installer not initialized");
        }
    } else if (strcmp(cleanPath, "/api/launch") == 0) {
        char tid[16] = {0};
        if (!ExtractJsonString(body, "title_id", tid, sizeof(tid))) ExtractJsonString(body, "titleId", tid, sizeof(tid));
        if (tid[0] && s_installer) {
            int appId = s_installer->LaunchApp(tid);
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
    } else if (strcmp(cleanPath, "/api/kill_app") == 0) {
        char tid[16] = {0};
        if (!ExtractJsonString(body, "title_id", tid, sizeof(tid))) ExtractJsonString(body, "titleId", tid, sizeof(tid));
        if (tid[0] && s_installer) {
            int res = s_installer->KillApp(tid);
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
    } else if (strcmp(cleanPath, "/api/notify") == 0) {
        char msg[512] = {0};
        if (!ExtractJsonString(body, "message", msg, sizeof(msg))) ExtractJsonString(body, "text", msg, sizeof(msg));
        if (msg[0]) {
            ShowNotification(msg);
            WebServer_SendSuccess(conn, "{\"status\":\"success\",\"notified\":true}\n");
        } else {
            WebServer_SendError(conn, -1, "Empty message");
        }
    } else if (strcmp(cleanPath, "/api/power") == 0) {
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
            close(conn);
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
    } else if (strcmp(cleanPath, "/api/pause_task") == 0 || strcmp(cleanPath, "/api/task/pause") == 0) {
        int taskId = ExtractTaskId(body);
        if (taskId >= 0 && s_installer) {
            int res = s_installer->PauseTask(taskId);
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"task_id\":%d,\"result\":%d}\n", taskId, res);
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid task_id");
    } else if (strcmp(cleanPath, "/api/resume_task") == 0 || strcmp(cleanPath, "/api/task/resume") == 0) {
        int taskId = ExtractTaskId(body);
        if (taskId >= 0 && s_installer) {
            int res = s_installer->ResumeTask(taskId);
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"task_id\":%d,\"result\":%d}\n", taskId, res);
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid task_id");
    } else if (strcmp(cleanPath, "/api/stop_task") == 0 || strcmp(cleanPath, "/api/task/stop") == 0) {
        int taskId = ExtractTaskId(body);
        if (taskId >= 0 && s_installer) {
            int res = s_installer->StopTask(taskId);
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"task_id\":%d,\"result\":%d}\n", taskId, res);
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid task_id");
    } else if (strcmp(cleanPath, "/api/unregister_task") == 0 || strcmp(cleanPath, "/api/task/cancel") == 0) {
        int taskId = ExtractTaskId(body);
        if (taskId >= 0 && s_installer) {
            s_installer->StopTask(taskId);
            int res = s_installer->UnregisterTask(taskId);
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"task_id\":%d,\"result\":%d}\n", taskId, res);
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid task_id");
    } else if (strcmp(cleanPath, "/api/uninstall_game") == 0) {
        char tid[16] = {0};
        if (!ExtractJsonString(body, "title_id", tid, sizeof(tid))) ExtractJsonString(body, "titleId", tid, sizeof(tid));
        if (tid[0] && s_installer) {
            int res = s_installer->UninstallGame(tid);
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"title_id\":\"%s\",\"result\":%d}\n", tid, res);
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid title_id");
    } else if (strcmp(cleanPath, "/api/uninstall_patch") == 0) {
        char tid[16] = {0};
        if (!ExtractJsonString(body, "title_id", tid, sizeof(tid))) ExtractJsonString(body, "titleId", tid, sizeof(tid));
        if (tid[0] && s_installer) {
            int res = s_installer->UninstallPatch(tid);
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"title_id\":\"%s\",\"result\":%d}\n", tid, res);
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid title_id");
    } else if (strcmp(cleanPath, "/api/uninstall_ac") == 0) {
        char tid[16] = {0}, cid[48] = {0};
        ExtractJsonString(body, "title_id", tid, sizeof(tid));
        ExtractJsonString(body, "content_id", cid, sizeof(cid));
        if (tid[0] && cid[0] && s_installer) {
            int res = s_installer->UninstallAddcont(tid, cid);
            char json[256];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"title_id\":\"%s\",\"content_id\":\"%s\",\"result\":%d}\n", tid, cid, res);
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid title_id or content_id");
    } else if (strcmp(cleanPath, "/api/uninstall_theme") == 0) {
        char cid[48] = {0};
        ExtractJsonString(body, "content_id", cid, sizeof(cid));
        if (cid[0] && s_installer) {
            int res = s_installer->UninstallTheme(cid);
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"content_id\":\"%s\",\"result\":%d}\n", cid, res);
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid content_id");
    } else if (strcmp(cleanPath, "/api/is_exists") == 0) {
        char tid[16] = {0};
        if (!ExtractJsonString(body, "title_id", tid, sizeof(tid))) ExtractJsonString(body, "titleId", tid, sizeof(tid));
        if (tid[0] && s_installer) {
            bool exists = s_installer->AppExists(tid);
            char json[128];
            snprintf(json, sizeof(json), "{\"status\":\"success\",\"title_id\":\"%s\",\"exists\":\"%s\"}\n", tid, exists ? "true" : "false");
            WebServer_SendSuccess(conn, json);
        } else WebServer_SendError(conn, -1, "Invalid title_id");
    } else if (strcmp(cleanPath, "/apps/list") == 0 || strcmp(cleanPath, "/api/apps/list") == 0) {
        if (s_installer && s_installer->IsInitialized()) {
            const int maxApps = 500;
            AppInfo* apps = (AppInfo*)malloc(sizeof(AppInfo) * maxApps);
            char* jsonBuf = (char*)malloc(128 * 1024);
            if (apps && jsonBuf) {
                int count = s_installer->GetInstalledApps(apps, maxApps);
                int pos = 0;
                const size_t appsBufCap = 128 * 1024;
                const size_t bodyLimit = appsBufCap - 32;
                AppendSnprintfWs(jsonBuf, bodyLimit, &pos, "{\"status\":\"success\",\"revision\":\"" APP_VERSION "\",\"apps\":[");
                for (int i = 0; i < count && (size_t)pos + 512 < bodyLimit; i++) {
                    char escTitle[256];
                    JsonEscapeWs(apps[i].title, escTitle, sizeof(escTitle));
                    AppendSnprintfWs(jsonBuf, bodyLimit, &pos,
                        "%s{\"titleId\":\"%s\",\"title_id\":\"%s\",\"title\":\"%s\",\"version\":\"%s\",\"hasPatch\":%s,\"category\":\"%s\",\"storage\":\"%s\",\"size\":%llu,\"sizeBytes\":%llu}",
                        i > 0 ? "," : "", apps[i].titleId, apps[i].titleId, escTitle,
                        apps[i].version, apps[i].hasPatch ? "true" : "false", apps[i].category, apps[i].storage,
                        (unsigned long long)apps[i].size, (unsigned long long)apps[i].size);
                }
                AppendSnprintfWs(jsonBuf, appsBufCap, &pos, "],\"next\":null}\n");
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
        char* jsonBuf = (char*)malloc(32 * 1024);
        if (jsonBuf && s_installer) {
            s_installer->BuildAppDetailsJson(tid, jsonBuf, 32 * 1024);
            WebServer_SendSuccess(conn, jsonBuf);
        } else {
            WebServer_SendError(conn, 500, "Failed to read app details");
        }
        if (jsonBuf) free(jsonBuf);
    } else if (strcmp(cleanPath, "/apps/remove") == 0) {
        char tid[16] = {0}, kind[16] = {0}, cid[64] = {0}, reqId[64] = "op-0";
        ExtractJsonString(body, "titleId", tid, sizeof(tid));
        ExtractJsonString(body, "kind", kind, sizeof(kind));
        ExtractJsonString(body, "componentId", cid, sizeof(cid));
        ExtractJsonString(body, "requestId", reqId, sizeof(reqId));
        int res = -1;
        if (s_installer && tid[0]) {
            if (strcasecmp(kind, "patch") == 0) res = s_installer->UninstallPatch(tid);
            else if (strcasecmp(kind, "dlc") == 0 && cid[0]) res = s_installer->UninstallAddcont(tid, cid);
            else if (strcasecmp(kind, "theme") == 0 && cid[0]) res = s_installer->UninstallTheme(cid);
            else res = s_installer->UninstallGame(tid);
        }
        char json[256];
        snprintf(json, sizeof(json),
            "{\"status\":\"%s\",\"requestId\":\"%s\",\"result\":%d}\n",
            res == 0 ? "completed" : "failed", reqId, res);
        WebServer_SendSuccess(conn, json);
    } else if (strncmp(cleanPath, "/apps/operations/", 17) == 0) {
        const char* reqId = cleanPath + 17;
        char json[256];
        snprintf(json, sizeof(json), "{\"requestId\":\"%s\",\"status\":\"completed\"}\n", reqId);
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/api/saves/list") == 0) {
        char* jsonBuf = (char*)malloc(128 * 1024);
        if (jsonBuf && s_installer) {
            s_installer->BuildSavesListJson(jsonBuf, 128 * 1024);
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
        int cPort = ExtractQueryInt(endpoint, "catalogPort");
        if (cPort <= 0) cPort = ExtractQueryInt(endpoint, "catalog_port");
        if (cPort <= 0) cPort = ExtractQueryInt(endpoint, "port");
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
            sys->henName, sys->henVersion, Localization_GetLanguageCode(),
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
        const char* json = "{\"service\":\"PackegeFlowService\",\"paired\":true,\"token\":\"0123456789abcdef0123456789abcdef\"}\n";
        WebServer_SendSuccess(conn, json);
    } else {
        char json[2048];
        BuildDiscoverJson(json, sizeof(json));
        WebServer_SendSuccess(conn, json);
    }

    free(buffer);
    close(conn);
}

int WebServer_GetPrimaryPort() { return s_primaryPort; }
int WebServer_GetRpiPort() { return s_rpiPort; }
int WebServer_GetPkgFlowPort() { return s_pkgFlowPort; }
int WebServer_GetDiscoveryPort() { return s_discoveryPort; }
bool WebServer_IsRpiPortActive() { return s_serverSocketRpi >= 0; }
bool WebServer_IsPkgFlowPortActive() { return s_serverSocketPkgFlow >= 0; }
bool WebServer_IsDiscoveryActive() { return s_udpDiscoverySocket >= 0; }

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
    Log("WebServer " APP_VERSION ": primary=%d(%d) rpi=%d(%d) pkgflow=%d(%d) udp=%d(%d)",
        s_primaryPort, s_serverSocketPrimary >= 0, s_rpiPort, s_serverSocketRpi >= 0,
        s_pkgFlowPort, s_serverSocketPkgFlow >= 0, s_discoveryPort, s_udpDiscoverySocket >= 0);

    if (s_serverSocketPrimary < 0 && s_serverSocketRpi < 0 && s_serverSocketPkgFlow < 0) {
        s_running = false;
        return -1;
    }
    s_running = true;
    return 0;
}

void WebServer_Stop() {
    s_running = false;
    if (s_serverSocketPrimary >= 0) { close(s_serverSocketPrimary); s_serverSocketPrimary = -1; }
    if (s_serverSocketRpi >= 0) { close(s_serverSocketRpi); s_serverSocketRpi = -1; }
    if (s_serverSocketPkgFlow >= 0) { close(s_serverSocketPkgFlow); s_serverSocketPkgFlow = -1; }
    if (s_udpDiscoverySocket >= 0) { close(s_udpDiscoverySocket); s_udpDiscoverySocket = -1; }
}

bool WebServer_IsRunning() {
    return s_running && (s_serverSocketPrimary >= 0 || s_serverSocketRpi >= 0 || s_serverSocketPkgFlow >= 0);
}

const char* WebServer_GetLastError() { return s_lastError; }

static void* HttpConnThread(void* arg) {
    ConnCtx* ctx = (ConnCtx*)arg;
    HandleRequest(ctx->sock, ctx->peerIp);
    free(ctx);
    pthread_mutex_lock(&s_connMutex);
    s_activeConns--;
    pthread_mutex_unlock(&s_connMutex);
    return NULL;
}

static void PollUdpDiscovery() {
    if (s_udpDiscoverySocket < 0) return;
    char recvBuf[256];
    struct sockaddr_in clientAddr;
    socklen_t addrLen = sizeof(clientAddr);
    for (int i = 0; i < 4; i++) {
        memset(recvBuf, 0, sizeof(recvBuf));
        addrLen = sizeof(clientAddr);
        ssize_t n = recvfrom(s_udpDiscoverySocket, recvBuf, sizeof(recvBuf) - 1, 0,
                             (struct sockaddr*)&clientAddr, &addrLen);
        if (n <= 0) break;
        if (strstr(recvBuf, "STORM_PS4_DISCOVER")) {
            char peerIp[32] = {0};
            inet_ntop(AF_INET, &clientAddr.sin_addr, peerIp, sizeof(peerIp));
            int cPort = (int)ExtractJsonLong(recvBuf, "catalogPort");
            if (cPort <= 0) cPort = (int)ExtractJsonLong(recvBuf, "catalog_port");
            if (cPort <= 0) {
                const char* pTag = strstr(recvBuf, "port=");
                if (pTag) cPort = atoi(pTag + 5);
            }
            UpdateLastSender(peerIp, cPort);

            char reply[2048];
            BuildDiscoverJson(reply, sizeof(reply));
            sendto(s_udpDiscoverySocket, reply, strlen(reply), 0,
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
        s_activeConns++;
        pthread_mutex_unlock(&s_connMutex);

        ConnCtx* ctx = (ConnCtx*)malloc(sizeof(ConnCtx));
        if (!ctx) {
            close(conn);
            pthread_mutex_lock(&s_connMutex);
            s_activeConns--;
            pthread_mutex_unlock(&s_connMutex);
            continue;
        }
        ctx->sock = conn;
        ctx->peerIp[0] = '\0';
        inet_ntop(AF_INET, &clientAddr.sin_addr, ctx->peerIp, sizeof(ctx->peerIp));

        pthread_t th;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        pthread_attr_setstacksize(&attr, 256 * 1024);
        if (pthread_create(&th, &attr, HttpConnThread, ctx) != 0) {
            close(conn);
            free(ctx);
            pthread_mutex_lock(&s_connMutex);
            s_activeConns--;
            pthread_mutex_unlock(&s_connMutex);
        }
        pthread_attr_destroy(&attr);
    }
}

void WebServer_Process() {
    if (!s_running) return;
    PollUdpDiscovery();
    PollHttpListener(s_serverSocketPrimary);
    PollHttpListener(s_serverSocketRpi);
    PollHttpListener(s_serverSocketPkgFlow);
}
