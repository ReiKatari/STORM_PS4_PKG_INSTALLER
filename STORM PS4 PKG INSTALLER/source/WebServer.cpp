#include "../include/WebServer.h"
#include "../include/Common.h"
#include "../include/Installer.h"
#include "../include/SystemInfo.h"
#include "../include/Localization.h"
#include "../include/ThreadHelper.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <pthread.h>
#include <orbis/libkernel.h>
#include <orbis/Net.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>

#define APP_VERSION "2.0.0"
#define MAX_HTTP_BUF (64 * 1024)
#define INSTALL_QUEUE_MAX 64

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

struct PendingInstallJob {
    int reservedTaskId;
    uint64_t fileSize;
    char url[2048];
    char title[128];
};

static PendingInstallJob s_installQueue[INSTALL_QUEUE_MAX];
static int s_qHead = 0;
static int s_qTail = 0;
static int s_qCount = 0;
static pthread_mutex_t s_qMutex = PTHREAD_MUTEX_INITIALIZER;

static bool EnqueueInstallJob(int reservedTaskId, const char* url, const char* title, uint64_t fileSize) {
    pthread_mutex_lock(&s_qMutex);
    if (s_qCount >= INSTALL_QUEUE_MAX) {
        pthread_mutex_unlock(&s_qMutex);
        return false;
    }
    PendingInstallJob* job = &s_installQueue[s_qTail];
    job->reservedTaskId = reservedTaskId;
    job->fileSize = fileSize;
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
        Log("InstallWorker: processing slot=%d url=%s", job.reservedTaskId, job.url);
        s_installer->ProcessReservedInstall(job.reservedTaskId, job.url, job.title, job.fileSize);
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
    if (!k) k = strstr(json, key);
    if (!k) return false;
    const char* colon = strchr(k, ':');
    if (!colon) return false;
    const char* val = colon + 1;
    while (*val == ' ' || *val == '\t' || *val == '\r' || *val == '\n') val++;
    if (*val != '"') return false;
    val++;
    int i = 0;
    while (*val && *val != '"' && i < maxLen - 1) {
        if (*val == '\\' && val[1] == '/') {
            out[i++] = '/';
            val += 2;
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
    const char* k = strstr(json, key);
    if (!k) return 0;
    const char* val = strchr(k, ':');
    if (!val) return 0;
    val++;
    while (*val && (*val == ' ' || *val == '"')) val++;
    if (!*val) return 0;
    return strtoull(val, NULL, 10);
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

static void BuildDiscoverJson(char* out, size_t outSize) {
    const SystemModelInfo* sys = SystemInfo_Get();
    StorageInfo volumes[MAX_STORAGE_VOLUMES];
    int vCount = SystemInfo_GetAllVolumes(volumes, MAX_STORAGE_VOLUMES);
    uint64_t userTotal = 0, userFree = 0;
    for (int i = 0; i < vCount; i++) {
        if (strcmp(volumes[i].id, "user") == 0) {
            userTotal = volumes[i].totalBytes;
            userFree = volumes[i].freeBytes;
            break;
        }
    }
    snprintf(out, outSize,
        "{\"status\":\"ok\",\"app\":\"STORM PS4 PKG INSTALLER\",\"service\":\"PackegeFlowService\","
        "\"version\":\"" APP_VERSION "\",\"ip\":\"%s\","
        "\"ports\":{\"storm\":%d,\"rpi\":%d,\"pkgflow\":%d,\"ftp\":2121,\"discovery_udp\":%d},"
        "\"ports_active\":{\"storm\":%s,\"rpi\":%s,\"pkgflow\":%s},"
        "\"model\":\"%s\",\"family\":\"%s\",\"firmware\":\"%s\","
        "\"hen\":\"%s\",\"hen_version\":\"%s\",\"lang\":\"%s\","
        "\"storage\":{\"totalBytes\":%llu,\"freeBytes\":%llu}}\n",
        s_localIp, s_primaryPort, s_rpiPort, s_pkgFlowPort, s_discoveryPort,
        s_serverSocketPrimary >= 0 ? "true" : "false",
        s_serverSocketRpi >= 0 ? "true" : "false",
        s_serverSocketPkgFlow >= 0 ? "true" : "false",
        sys->modelName, sys->isNeo ? "PS4 Pro" : "PS4", sys->firmwareStr,
        sys->henName, sys->henVersion, Localization_GetLanguageCode(),
        (unsigned long long)userTotal, (unsigned long long)userFree);
}

void WebServer_SendSuccess(int clientSocket, const char* jsonBody) {
    size_t bodyLen = strlen(jsonBody);
    char header[512];
    int hLen = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Headers: *\r\n"
        "Connection: close\r\n"
        "Content-Length: %zu\r\n"
        "\r\n", bodyLen);
    write(clientSocket, header, (size_t)hLen);
    size_t sent = 0;
    while (sent < bodyLen) {
        ssize_t n = write(clientSocket, jsonBody + sent, bodyLen - sent);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

void WebServer_SendError(int clientSocket, int errorCode, const char* message) {
    char esc[256];
    JsonEscapeWs(message, esc, sizeof(esc));
    char body[512];
    snprintf(body, sizeof(body), "{\"status\":\"fail\",\"success\":false,\"error_code\":%d,\"error\":\"%s\"}\n", errorCode, esc);
    WebServer_SendSuccess(clientSocket, body);
}

static void HandleInstallAsync(int conn, const char* body, bool pkgFlowFormat) {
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

    if (fileSize > 0 && !SystemInfo_CheckHasEnoughSpace(fileSize)) {
        ShowNotification(Loc(STR_ERR_NO_SPACE));
        WebServer_SendError(conn, (int)0x80990001, "Not enough free disk space on PS4");
        return;
    }

    int slotId = s_installer->ReserveInstallSlot(url, title, fileSize);
    if (slotId < 0) {
        WebServer_SendError(conn, slotId, "Task queue full or invalid URL");
        return;
    }

    if (slotId >= 80000) {
        if (!EnqueueInstallJob(slotId, url, title, fileSize)) {
            WebServer_SendError(conn, -3, "Install worker queue full");
            return;
        }
    }

    char escUrl[2200];
    JsonEscapeWs(url, escUrl, sizeof(escUrl));
    char json[2600];
    if (pkgFlowFormat) {
        snprintf(json, sizeof(json),
            "{\"service\":\"PackegeFlowService\",\"status\":\"queued\",\"requestId\":\"%s\",\"taskId\":%d}\n",
            reqId, slotId);
    } else {
        snprintf(json, sizeof(json),
            "{\"success\":true,\"status\":\"Package queued\",\"task_id\":%d,\"url\":\"%s\"}\n",
            slotId, escUrl);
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
        if (tasks[i].taskId == taskId) {
            char json[512];
            snprintf(json, sizeof(json),
                "{\"status\":\"success\",\"task_id\":%d,\"progress\":%.2f,\"state\":\"%s\",\"category\":\"%s\",\"total_size\":%llu}\n",
                taskId, tasks[i].progress * 100.0f, tasks[i].status, tasks[i].category,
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
    InstallTask* tasks = (InstallTask*)malloc(sizeof(InstallTask) * MAX_TASKS);
    char* json = (char*)malloc(32 * 1024);
    if (!tasks || !json) {
        if (tasks) free(tasks);
        if (json) free(json);
        WebServer_SendError(conn, -500, "OOM");
        return;
    }
    int count = s_installer->GetTasks(tasks, MAX_TASKS);
    int pos = snprintf(json, 32 * 1024, "{\"status\":\"success\",\"tasks\":[");
    for (int i = 0; i < count && pos + 384 < 32 * 1024; i++) {
        char escTitle[256];
        JsonEscapeWs(tasks[i].title, escTitle, sizeof(escTitle));
        pos += snprintf(json + pos, 32 * 1024 - pos,
            "%s{\"task_id\":%d,\"title\":\"%s\",\"title_id\":\"%s\",\"progress\":%.2f,\"state\":\"%s\",\"category\":\"%s\",\"size\":%llu}",
            i > 0 ? "," : "", tasks[i].taskId, escTitle, tasks[i].titleId,
            tasks[i].progress * 100.0f, tasks[i].status, tasks[i].category,
            (unsigned long long)tasks[i].totalSize);
    }
    snprintf(json + pos, 32 * 1024 - pos, "]}\n");
    WebServer_SendSuccess(conn, json);
    free(tasks);
    free(json);
}

static void HandleRequest(int conn) {
    static char buffer[MAX_HTTP_BUF];
    int bytesRead = ReadFullHttpRequest(conn, buffer, MAX_HTTP_BUF);
    if (bytesRead <= 0) {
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

    if (strncmp(buffer, "OPTIONS", 7) == 0) {
        const char* corsResponse =
            "HTTP/1.1 200 OK\r\n"
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
            "Access-Control-Allow-Headers: *\r\n"
            "Content-Length: 0\r\n\r\n";
        write(conn, corsResponse, strlen(corsResponse));
        close(conn);
        return;
    }

    if (strcmp(cleanPath, "/api/install") == 0) {
        HandleInstallAsync(conn, body, false);
    } else if (strcmp(cleanPath, "/install/jobs") == 0) {
        HandleInstallAsync(conn, body, true);
    } else if (strcmp(cleanPath, "/api/get_task_progress") == 0) {
        HandleGetTaskProgress(conn, body);
    } else if (strcmp(cleanPath, "/api/find_task") == 0 || strcmp(cleanPath, "/api/tasks") == 0) {
        HandleListTasks(conn);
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
                int pos = snprintf(jsonBuf, 128 * 1024, "{\"status\":\"success\",\"revision\":\"" APP_VERSION "\",\"apps\":[");
                for (int i = 0; i < count && pos + 512 < 128 * 1024; i++) {
                    char escTitle[256];
                    JsonEscapeWs(apps[i].title, escTitle, sizeof(escTitle));
                    pos += snprintf(jsonBuf + pos, 128 * 1024 - pos,
                        "%s{\"titleId\":\"%s\",\"title_id\":\"%s\",\"title\":\"%s\",\"version\":\"%s\",\"category\":\"%s\",\"storage\":\"%s\",\"size\":%llu,\"sizeBytes\":%llu}",
                        i > 0 ? "," : "", apps[i].titleId, apps[i].titleId, escTitle,
                        apps[i].version, apps[i].category, apps[i].storage,
                        (unsigned long long)apps[i].size, (unsigned long long)apps[i].size);
                }
                snprintf(jsonBuf + pos, 128 * 1024 - pos, "],\"next\":null}\n");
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
        char json[1024];
        BuildDiscoverJson(json, sizeof(json));
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/system/info") == 0 || strcmp(cleanPath, "/api/system/info") == 0) {
        const SystemModelInfo* sys = SystemInfo_Get();
        char json[640];
        snprintf(json, sizeof(json),
            "{\"status\":\"success\",\"service\":\"PackegeFlowService\",\"version\":\"" APP_VERSION "\","
            "\"environment\":\"ps4\",\"pkgVersion\":\"" APP_VERSION "\","
            "\"firmware\":{\"version\":\"%s\"},"
            "\"model\":{\"name\":\"%s\",\"family\":\"%s\"},"
            "\"hen\":{\"name\":\"%s\",\"version\":\"%s\"},"
            "\"language\":\"%s\","
            "\"filesystemAccess\":{\"enabled\":true}}\n",
            sys->firmwareStr, sys->modelName, sys->isNeo ? "PS4 Pro" : "PS4",
            sys->henName, sys->henVersion, Localization_GetLanguageCode());
        WebServer_SendSuccess(conn, json);
    } else if (strcmp(cleanPath, "/storage") == 0 || strcmp(cleanPath, "/api/storage") == 0) {
        StorageInfo vols[MAX_STORAGE_VOLUMES];
        int vCount = SystemInfo_GetAllVolumes(vols, MAX_STORAGE_VOLUMES);
        char json[1536];
        int pos = snprintf(json, sizeof(json), "{\"status\":\"success\",\"service\":\"PackegeFlowService\",\"version\":\"" APP_VERSION "\",\"volumes\":[");
        for (int i = 0; i < vCount; i++) {
            pos += snprintf(json + pos, sizeof(json) - pos,
                "%s{\"id\":\"%s\",\"path\":\"%s\",\"available\":true,"
                "\"totalBytes\":%llu,\"freeBytes\":%llu,\"availableBytes\":%llu,\"usedBytes\":%llu}",
                i > 0 ? "," : "", vols[i].id, vols[i].path,
                (unsigned long long)vols[i].totalBytes,
                (unsigned long long)vols[i].freeBytes,
                (unsigned long long)vols[i].freeBytes,
                (unsigned long long)vols[i].usedBytes);
        }
        snprintf(json + pos, sizeof(json) - pos, "]}\n");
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
        char json[1024];
        BuildDiscoverJson(json, sizeof(json));
        WebServer_SendSuccess(conn, json);
    }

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
    Log("WebServer 2.0.0: primary=%d(%d) rpi=%d(%d) pkgflow=%d(%d) udp=%d(%d)",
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

static void PollUdpDiscovery() {
    if (s_udpDiscoverySocket < 0) return;
    char recvBuf[128];
    struct sockaddr_in clientAddr;
    socklen_t addrLen = sizeof(clientAddr);
    for (int i = 0; i < 4; i++) {
        memset(recvBuf, 0, sizeof(recvBuf));
        ssize_t n = recvfrom(s_udpDiscoverySocket, recvBuf, sizeof(recvBuf) - 1, 0,
                             (struct sockaddr*)&clientAddr, &addrLen);
        if (n <= 0) break;
        if (strstr(recvBuf, "STORM_PS4_DISCOVER")) {
            char reply[1024];
            BuildDiscoverJson(reply, sizeof(reply));
            sendto(s_udpDiscoverySocket, reply, strlen(reply), 0,
                   (struct sockaddr*)&clientAddr, addrLen);
        }
    }
}

static void PollHttpListener(int listenSock) {
    if (listenSock < 0) return;
    for (int i = 0; i < 8; i++) {
        struct sockaddr_in clientAddr;
        socklen_t addrLen = sizeof(clientAddr);
        int conn = accept(listenSock, (struct sockaddr*)&clientAddr, &addrLen);
        if (conn >= 0) {
            HandleRequest(conn);
        } else {
            break;
        }
    }
}

void WebServer_Process() {
    if (!s_running) return;
    PollUdpDiscovery();
    PollHttpListener(s_serverSocketPrimary);
    PollHttpListener(s_serverSocketRpi);
    PollHttpListener(s_serverSocketPkgFlow);
}
