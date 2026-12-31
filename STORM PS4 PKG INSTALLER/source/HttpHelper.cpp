#include "../include/HttpHelper.h"
#include "../include/Common.h"
#include <orbis/libkernel.h>
#include <orbis/Http.h>
#include <orbis/Ssl.h>
#include <orbis/Net.h>
#include <orbis/Sysmodule.h>
#include <orbis/_types/sysmodule.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <dlfcn.h>
#include <pthread.h>

// PKG format constants
#define PKG_MAGIC_OFFSET      0x00
#define PKG_CONTENT_ID_OFFSET 0x40
#define PKG_CONTENT_ID_SIZE   36

#define HTTP_USER_AGENT       "STORM/" APP_VERSION
#define HTTP_VER_1_1          2 // ORBIS_HTTP_VERSION_1_1
#define HTTP_TIMEOUT_SHORT_US 5000000U
#define HTTP_TIMEOUT_FILE_US  15000000U

static int s_netPoolId = -1;
static bool s_ownsNetPool = false;
static int s_httpPoolId = -1;
static int s_sslCtxId = -1;
static bool s_initialized = false;
static pthread_mutex_t s_httpMutex = PTHREAD_MUTEX_INITIALIZER;

typedef int32_t (*sceHttpSetRecvTimeOut_t)(int32_t, uint32_t);
static sceHttpSetRecvTimeOut_t s_pfnRecvTimeout = NULL;
static bool s_recvTimeoutResolved = false;

static void ApplyHttpTimeouts(int templateId, uint32_t timeoutUsec) {
    sceHttpSetResolveTimeOut(templateId, timeoutUsec);
    sceHttpSetConnectTimeOut(templateId, timeoutUsec);
    sceHttpSetSendTimeOut(templateId, timeoutUsec);
    pthread_mutex_lock(&s_httpMutex);
    if (!s_recvTimeoutResolved) {
        s_pfnRecvTimeout = (sceHttpSetRecvTimeOut_t)dlsym(RTLD_DEFAULT, "sceHttpSetRecvTimeOut");
        s_recvTimeoutResolved = true;
    }
    sceHttpSetRecvTimeOut_t fn = s_pfnRecvTimeout;
    pthread_mutex_unlock(&s_httpMutex);
    if (fn) {
        fn(templateId, timeoutUsec);
    }
}

int HttpHelper_Init(int netMemId) {
    pthread_mutex_lock(&s_httpMutex);
    if (s_initialized) {
        pthread_mutex_unlock(&s_httpMutex);
        return 0;
    }

    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL);

    if (netMemId >= 0) {
        s_netPoolId = netMemId;
        s_ownsNetPool = false;
    } else {
        int pool = sceNetPoolCreate("storm_http_pool", 1024 * 1024, 0);
        if (pool < 0) {
            Log("HttpHelper_Init: sceNetPoolCreate failed (0x%08X)", pool);
            pthread_mutex_unlock(&s_httpMutex);
            return pool;
        }
        s_netPoolId = pool;
        s_ownsNetPool = true;
    }

    int ret = sceSslInit(0x100000);
    if (ret >= 0) {
        s_sslCtxId = ret;
    } else {
        s_sslCtxId = -1;
        Log("HttpHelper_Init: sceSslInit failed (0x%08X) - continuing HTTP-only", ret);
    }

    int sslArg = (s_sslCtxId >= 0) ? s_sslCtxId : 0;
    ret = sceHttpInit(s_netPoolId, sslArg, 0x100000);
    if (ret < 0 && s_sslCtxId < 0) {
        Log("HttpHelper_Init: sceHttpInit(ssl=0) returned 0x%08X, retrying with ssl=-1", ret);
        ret = sceHttpInit(s_netPoolId, -1, 0x100000);
    }
    if (ret < 0) {
        Log("HttpHelper_Init: sceHttpInit(netPool=%d, ssl=%d) failed (0x%08X)", s_netPoolId, s_sslCtxId, ret);
        if (s_sslCtxId >= 0) {
#ifndef STORM_PRX_DAEMON
            sceSslTerm();
#endif
            s_sslCtxId = -1;
        }
        if (s_ownsNetPool && s_netPoolId >= 0) {
            sceNetPoolDestroy(s_netPoolId);
            s_netPoolId = -1;
            s_ownsNetPool = false;
        }
        pthread_mutex_unlock(&s_httpMutex);
        return ret;
    }
    s_httpPoolId = ret;
    s_initialized = true;
    Log("HttpHelper_Init: OK (netPool=%d ssl=%d http=%d)", s_netPoolId, s_sslCtxId, s_httpPoolId);
    pthread_mutex_unlock(&s_httpMutex);
    return 0;
}

void HttpHelper_Term() {
    pthread_mutex_lock(&s_httpMutex);
    if (!s_initialized) {
        pthread_mutex_unlock(&s_httpMutex);
        return;
    }

    if (s_httpPoolId >= 0) {
        sceHttpTerm(s_httpPoolId);
        s_httpPoolId = -1;
    }
    if (s_sslCtxId >= 0) {
#ifndef STORM_PRX_DAEMON
        sceSslTerm();
#endif
        s_sslCtxId = -1;
    }
    if (s_ownsNetPool && s_netPoolId >= 0) {
        sceNetPoolDestroy(s_netPoolId);
        s_netPoolId = -1;
        s_ownsNetPool = false;
    }
    s_initialized = false;
    pthread_mutex_unlock(&s_httpMutex);
}

static int AcquireHttpPoolId() {
    pthread_mutex_lock(&s_httpMutex);
    int pool = (s_initialized && s_httpPoolId >= 0) ? s_httpPoolId : -1;
    pthread_mutex_unlock(&s_httpMutex);
    if (pool < 0) {
        if (HttpHelper_Init() < 0) return -1;
        pthread_mutex_lock(&s_httpMutex);
        pool = (s_initialized && s_httpPoolId >= 0) ? s_httpPoolId : -1;
        pthread_mutex_unlock(&s_httpMutex);
    }
    return pool;
}

int64_t HttpHelper_GetFileSize(const char* url) {
    if (!url || !url[0]) return -1;
    int poolId = AcquireHttpPoolId();
    if (poolId < 0) return -1;

    int templateId = sceHttpCreateTemplate(poolId, HTTP_USER_AGENT, HTTP_VER_1_1, 0);
    if (templateId < 0) return -1;
    ApplyHttpTimeouts(templateId, HTTP_TIMEOUT_SHORT_US);

    int connId = sceHttpCreateConnectionWithURL(templateId, url, 0);
    if (connId < 0) {
        sceHttpDeleteTemplate(templateId);
        return -1;
    }

    int reqId = sceHttpCreateRequestWithURL(connId, ORBIS_METHOD_HEAD, url, 0);
    if (reqId < 0) {
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return -1;
    }

    int64_t fileSize = -1;
    int ret = sceHttpSendRequest(reqId, NULL, 0);
    if (ret >= 0) {
        int32_t statusCode = 0;
        if (sceHttpGetStatusCode(reqId, &statusCode) >= 0 && statusCode >= 200 && statusCode < 300) {
            uint64_t contentLen = 0;
            int32_t result = 0;
            if (sceHttpGetResponseContentLength(reqId, &result, &contentLen) >= 0 && result == 0) {
                fileSize = (int64_t)contentLen;
            }
        }
    }

    sceHttpDeleteRequest(reqId);
    sceHttpDeleteConnection(connId);
    sceHttpDeleteTemplate(templateId);
    return fileSize;
}

int HttpHelper_DownloadPartial(const char* url, void* buffer, int maxSize, int64_t* outFileSize) {
    if (!url || !url[0] || !buffer || maxSize <= 0) return -1;
    int poolId = AcquireHttpPoolId();
    if (poolId < 0) return -1;

    int templateId = sceHttpCreateTemplate(poolId, HTTP_USER_AGENT, HTTP_VER_1_1, 0);
    if (templateId < 0) return templateId;
    ApplyHttpTimeouts(templateId, HTTP_TIMEOUT_SHORT_US);

    int connId = sceHttpCreateConnectionWithURL(templateId, url, 0);
    if (connId < 0) {
        sceHttpDeleteTemplate(templateId);
        return connId;
    }

    int reqId = sceHttpCreateRequestWithURL(connId, ORBIS_METHOD_GET, url, 0);
    if (reqId < 0) {
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return reqId;
    }

    char rangeHeader[64];
    snprintf(rangeHeader, sizeof(rangeHeader), "bytes=0-%d", maxSize - 1);
    sceHttpAddRequestHeader(reqId, "Range", rangeHeader, 0);

    int ret = sceHttpSendRequest(reqId, NULL, 0);
    if (ret < 0) {
        sceHttpDeleteRequest(reqId);
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return ret;
    }

    int32_t statusCode = 0;
    if (sceHttpGetStatusCode(reqId, &statusCode) >= 0 && (statusCode < 200 || statusCode >= 300)) {
        sceHttpDeleteRequest(reqId);
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return -((int)statusCode);
    }

    if (outFileSize) {
        *outFileSize = 0;
        int32_t result = 0;
        size_t contentLen = 0;
        if (sceHttpGetResponseContentLength(reqId, &result, &contentLen) >= 0 && result == 0) {
            // Note: on HTTP 206 Partial Content, Content-Length is the range slice length (not total file size)
            if (statusCode == 200) {
                *outFileSize = (int64_t)contentLen;
            }
        }
    }

    int totalRead = 0;
    while (totalRead < maxSize) {
        int r = sceHttpReadData(reqId, (char*)buffer + totalRead, (size_t)(maxSize - totalRead));
        if (r < 0) {
            totalRead = r;
            break;
        }
        if (r == 0) break;
        totalRead += r;
    }

    sceHttpDeleteRequest(reqId);
    sceHttpDeleteConnection(connId);
    sceHttpDeleteTemplate(templateId);
    return totalRead;
}

bool HttpHelper_ProbeUrl(const char* url, int* outHttpCode, int* outRttMs, int* outSceErr) {
    if (outHttpCode) *outHttpCode = 0;
    if (outRttMs) *outRttMs = 0;
    if (outSceErr) *outSceErr = 0;
    if (!url || !url[0] || !Storm_IsValidHttpUrl(url)) {
        if (outSceErr) *outSceErr = -1;
        return false;
    }
    int poolId = AcquireHttpPoolId();
    if (poolId < 0) {
        if (outSceErr) *outSceErr = poolId;
        return false;
    }
    uint64_t t0 = sceKernelGetProcessTime();
    int templateId = sceHttpCreateTemplate(poolId, HTTP_USER_AGENT, HTTP_VER_1_1, 0);
    if (templateId < 0) {
        if (outSceErr) *outSceErr = templateId;
        return false;
    }
    ApplyHttpTimeouts(templateId, 3000000U); // 3s fast probe timeout

    int connId = sceHttpCreateConnectionWithURL(templateId, url, 0);
    if (connId < 0) {
        sceHttpDeleteTemplate(templateId);
        if (outSceErr) *outSceErr = connId;
        return false;
    }
    int reqId = sceHttpCreateRequestWithURL(connId, ORBIS_METHOD_GET, url, 0);
    if (reqId < 0) {
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        if (outSceErr) *outSceErr = reqId;
        return false;
    }
    sceHttpAddRequestHeader(reqId, "Range", "bytes=0-0", 0);

    int ret = sceHttpSendRequest(reqId, NULL, 0);
    bool ok = false;
    if (ret >= 0) {
        int32_t code = 0;
        int codeRet = sceHttpGetStatusCode(reqId, &code);
        if (codeRet >= 0) {
            if (outHttpCode) *outHttpCode = (int)code;
            ok = (code >= 200 && code < 400);
        } else if (outSceErr) {
            *outSceErr = codeRet;
        }
    } else if (outSceErr) {
        *outSceErr = ret;
    }

    uint64_t dtUs = sceKernelGetProcessTime() - t0;
    if (outRttMs) *outRttMs = (int)(dtUs / 1000ULL);

    sceHttpDeleteRequest(reqId);
    sceHttpDeleteConnection(connId);
    sceHttpDeleteTemplate(templateId);
    return ok;
}

bool HttpHelper_ExtractPkgInfo(const char* url, char* outContentId, int idMaxLen,
                                char* outTitle, int titleMaxLen, int64_t* outFileSize) {
    unsigned char header[512];
    memset(header, 0, sizeof(header));
    int64_t fileSize = outFileSize ? HttpHelper_GetFileSize(url) : -1;

    int64_t dummy = 0;
    int bytesRead = HttpHelper_DownloadPartial(url, header, (int)sizeof(header), &dummy);

    if (outFileSize) *outFileSize = fileSize;

    if (bytesRead < PKG_CONTENT_ID_OFFSET + PKG_CONTENT_ID_SIZE) {
        return false;
    }

    if (header[0] != 0x7F || header[1] != 'C' || header[2] != 'N' || header[3] != 'T') {
        return false;
    }

    if (outContentId && idMaxLen > 1) {
        memset(outContentId, 0, (size_t)idMaxLen);
        int len = PKG_CONTENT_ID_SIZE;
        if (len > idMaxLen - 1) len = idMaxLen - 1;
        memcpy(outContentId, &header[PKG_CONTENT_ID_OFFSET], (size_t)len);

        for (int i = len - 1; i >= 0; i--) {
            if (outContentId[i] == '\0' || outContentId[i] == ' ') {
                outContentId[i] = '\0';
            } else {
                break;
            }
        }

        if (strchr(outContentId, '-') == NULL || strchr(outContentId, '_') == NULL) {
            return false;
        }
    }

    if (outTitle && titleMaxLen > 1 && outContentId) {
        memset(outTitle, 0, (size_t)titleMaxLen);
        const char* hyphen = strchr(outContentId, '-');
        if (hyphen) {
            const char* underscore = strchr(hyphen, '_');
            if (underscore && (underscore - hyphen - 1) > 0) {
                int titleLen = (int)(underscore - hyphen - 1);
                if (titleLen > titleMaxLen - 1) titleLen = titleMaxLen - 1;
                strncpy(outTitle, hyphen + 1, (size_t)titleLen);
            }
        }
        if (strlen(outTitle) == 0) {
            strncpy(outTitle, outContentId, (size_t)(titleMaxLen - 1));
        }
    }

    return true;
}

bool HttpHelper_DownloadRange(const char* url, int64_t offset, int size, void* buffer) {
    if (!url || !url[0] || !buffer || size <= 0 || offset < 0) return false;
    int poolId = AcquireHttpPoolId();
    if (poolId < 0) return false;

    int templateId = sceHttpCreateTemplate(poolId, HTTP_USER_AGENT, HTTP_VER_1_1, 0);
    if (templateId < 0) return false;
    ApplyHttpTimeouts(templateId, HTTP_TIMEOUT_SHORT_US);

    int connId = sceHttpCreateConnectionWithURL(templateId, url, 0);
    if (connId < 0) {
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    int reqId = sceHttpCreateRequestWithURL(connId, ORBIS_METHOD_GET, url, 0);
    if (reqId < 0) {
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    char rangeHeader[64];
    snprintf(rangeHeader, sizeof(rangeHeader), "bytes=%lld-%lld", (long long)offset, (long long)(offset + size - 1));
    sceHttpAddRequestHeader(reqId, "Range", rangeHeader, 0);

    int ret = sceHttpSendRequest(reqId, NULL, 0);
    if (ret < 0) {
        sceHttpDeleteRequest(reqId);
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    int32_t statusCode = 0;
    bool statusOk = true;
    if (sceHttpGetStatusCode(reqId, &statusCode) >= 0) {
        if (statusCode < 200 || statusCode >= 300) statusOk = false;
        else if (offset > 0 && statusCode != 206) statusOk = false;
    }
    if (!statusOk) {
        sceHttpDeleteRequest(reqId);
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    int totalRead = 0;
    while (totalRead < size) {
        int r = sceHttpReadData(reqId, (char*)buffer + totalRead, (size_t)(size - totalRead));
        if (r <= 0) break;
        totalRead += r;
    }

    sceHttpDeleteRequest(reqId);
    sceHttpDeleteConnection(connId);
    sceHttpDeleteTemplate(templateId);
    return (totalRead == size);
}

bool HttpHelper_DownloadFile(const char* url, const char* localPath) {
    if (!url || !url[0] || !localPath || !localPath[0]) return false;
    int poolId = AcquireHttpPoolId();
    if (poolId < 0) return false;

    int templateId = sceHttpCreateTemplate(poolId, HTTP_USER_AGENT, HTTP_VER_1_1, 0);
    if (templateId < 0) return false;
    ApplyHttpTimeouts(templateId, HTTP_TIMEOUT_FILE_US);

    int connId = sceHttpCreateConnectionWithURL(templateId, url, 0);
    if (connId < 0) {
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    int reqId = sceHttpCreateRequestWithURL(connId, ORBIS_METHOD_GET, url, 0);
    if (reqId < 0) {
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    int ret = sceHttpSendRequest(reqId, NULL, 0);
    if (ret < 0) {
        sceHttpDeleteRequest(reqId);
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    int32_t statusCode = 0;
    if (sceHttpGetStatusCode(reqId, &statusCode) >= 0 && (statusCode < 200 || statusCode >= 300)) {
        sceHttpDeleteRequest(reqId);
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    int fd = open(localPath, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd < 0) {
        sceHttpDeleteRequest(reqId);
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    bool ok = true;
    const uint64_t MAX_LOCAL_DOWNLOAD_BYTES = 256ULL * 1024 * 1024;
    uint64_t writtenTotal = 0;
    size_t bufSize = 128 * 1024;
    char* buf = (char*)malloc(bufSize);
    char smallBuf[4096];
    char* activeBuf = buf ? buf : smallBuf;
    size_t activeSize = buf ? bufSize : sizeof(smallBuf);

    while (1) {
        int r = sceHttpReadData(reqId, activeBuf, activeSize);
        if (r < 0) {
            ok = false;
            break;
        }
        if (r == 0) break;
        writtenTotal += (uint64_t)r;
        if (writtenTotal > MAX_LOCAL_DOWNLOAD_BYTES) {
            ok = false;
            break;
        }
        ssize_t w = write(fd, activeBuf, (size_t)r);
        if (w != r) {
            ok = false;
            break;
        }
    }

    if (buf) free(buf);
    close(fd);
    if (!ok) unlink(localPath);

    sceHttpDeleteRequest(reqId);
    sceHttpDeleteConnection(connId);
    sceHttpDeleteTemplate(templateId);
    return ok;
}

int HttpHelper_GetText(const char* url, char* outBuf, int maxLen) {
    if (!url || !outBuf || maxLen <= 1) return -1;
    outBuf[0] = '\0';

    int poolId = AcquireHttpPoolId();
    if (poolId < 0) return -1;

    int templateId = sceHttpCreateTemplate(poolId, HTTP_USER_AGENT, HTTP_VER_1_1, 0);
    if (templateId < 0) return templateId;
    ApplyHttpTimeouts(templateId, HTTP_TIMEOUT_SHORT_US);

    int connId = sceHttpCreateConnectionWithURL(templateId, url, 0);
    if (connId < 0) {
        sceHttpDeleteTemplate(templateId);
        return connId;
    }

    int reqId = sceHttpCreateRequestWithURL(connId, ORBIS_METHOD_GET, url, 0);
    if (reqId < 0) {
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return reqId;
    }

    sceHttpAddRequestHeader(reqId, "Accept", "application/json", 0);
    int ret = sceHttpSendRequest(reqId, NULL, 0);
    if (ret < 0) {
        sceHttpDeleteRequest(reqId);
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return ret;
    }

    int32_t statusCode = 0;
    if (sceHttpGetStatusCode(reqId, &statusCode) >= 0 && (statusCode < 200 || statusCode >= 300)) {
        sceHttpDeleteRequest(reqId);
        sceHttpDeleteConnection(connId);
        sceHttpDeleteTemplate(templateId);
        return -((int)statusCode);
    }

    int totalRead = 0;
    while (totalRead < maxLen - 1) {
        int r = sceHttpReadData(reqId, outBuf + totalRead, (size_t)(maxLen - 1 - totalRead));
        if (r < 0) {
            totalRead = r;
            break;
        }
        if (r == 0) break;
        totalRead += r;
    }
    if (totalRead >= 0) outBuf[totalRead] = '\0';
    else outBuf[0] = '\0';

    sceHttpDeleteRequest(reqId);
    sceHttpDeleteConnection(connId);
    sceHttpDeleteTemplate(templateId);
    return totalRead;
}
