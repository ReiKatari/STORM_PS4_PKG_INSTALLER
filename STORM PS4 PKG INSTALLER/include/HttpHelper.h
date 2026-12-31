#ifndef HTTPHELPER_H
#define HTTPHELPER_H

#include <stdint.h>

// Isolated HTTP helper for downloading PKG headers
// This module is designed to NOT interfere with BGFT

// Initialize HTTP subsystem (call once at startup after sceNetInit / sceNetPoolCreate)
int HttpHelper_Init(int netMemId = -1);

// Terminate HTTP subsystem (call before BGFT operations or at shutdown)
void HttpHelper_Term();

// Download partial content from URL
// Returns bytes read, or negative error code
// outFileSize will contain total file size if available
int HttpHelper_DownloadPartial(const char* url, void* buffer, int maxSize, int64_t* outFileSize);

// Download specific range. Returns true on success.
bool HttpHelper_DownloadRange(const char* url, int64_t offset, int size, void* buffer);

// Download file from URL to local path
bool HttpHelper_DownloadFile(const char* url, const char* localPath);

// Fetch text/JSON response via HTTP GET (3s timeout, null-terminated)
// Returns number of bytes read, or negative error code
int HttpHelper_GetText(const char* url, char* outBuf, int maxLen);

// Extract Content ID from PKG header (offset 0x40, 36 bytes)
// Returns true if extracted successfully
bool HttpHelper_ExtractPkgInfo(const char* url, char* outContentId, int idMaxLen, 
                                char* outTitle, int titleMaxLen, int64_t* outFileSize);

// Probe reachability of a URL from PS4 (used by /api/probe_url for bidirectional Firewall/LAN diagnostics)
bool HttpHelper_ProbeUrl(const char* url, int* outHttpCode, int* outRttMs, int* outSceErr);

#endif // HTTPHELPER_H
