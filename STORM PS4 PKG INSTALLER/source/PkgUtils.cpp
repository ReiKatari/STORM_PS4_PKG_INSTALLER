#include "../include/PkgUtils.h"
#include "../include/HttpHelper.h"
#include "../include/Installer.h"
#include <orbis/libkernel.h>
#include <stdio.h>
#include "../include/Common.h"
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#define BE32(x) __builtin_bswap32(x)

struct PkgHeader {
    uint32_t magic;
    uint32_t type;
    uint32_t unk;
    uint32_t file_count;
    uint32_t entry_count;
    uint32_t sc_entry_count;
    uint32_t entry_table_offset;
    uint32_t main_ent_data_size;
    uint64_t body_offset;
    uint32_t body_size;
    uint32_t content_id_offset;
};

struct PkgEntry {
    uint32_t id;
    uint32_t filename_offset;
    uint32_t flags1;
    uint32_t flags2;
    uint32_t offset;
    uint32_t size;
    uint64_t padding;
};

struct SfoHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t key_table_start;
    uint32_t data_table_start;
    uint32_t entries_count;
};

struct SfoEntry {
    uint16_t key_offset;
    uint16_t param_fmt;
    uint32_t param_len;
    uint32_t param_max_len;
    uint32_t data_offset;
};

bool PkgUtils::GetTitleAndIcon(const char* url, char* outTitle, int titleLen, char* outIconPath, int iconPathLen, char* outTitleId, int titleIdLen, char* outCategory, int categoryLen, char* outContentId, int contentIdLen, int taskId) {
    if (outIconPath && iconPathLen > 0) outIconPath[0] = '\0';
    Log("PkgUtils: Parsing %s", url);

    uint8_t headerBuf[0x200];
    if (!HttpHelper_DownloadRange(url, 0, sizeof(headerBuf), headerBuf)) {
        Log("PkgUtils: Failed to read header");
        return false;
    }

    PkgHeader* hdr = (PkgHeader*)headerBuf;
    if (BE32(hdr->magic) != 0x7F434E54) {
        Log("PkgUtils: Invalid magic");
        return false;
    }

    if (outContentId && contentIdLen > 0) {
        char* cidPtr = (char*)headerBuf + 0x40;
        int avail = 36;
        if (avail > contentIdLen - 1) avail = contentIdLen - 1;
        strncpy(outContentId, cidPtr, avail);
        outContentId[avail] = 0;
    }

    uint32_t entryCount = BE32(hdr->entry_count);
    uint32_t tableOffset = BE32(hdr->entry_table_offset);
    if (entryCount == 0 || entryCount > 2000) return false;

    size_t tableSize = entryCount * sizeof(PkgEntry);
    uint8_t* tableBuf = (uint8_t*)malloc(tableSize);
    if (!tableBuf) return false;

    if (!HttpHelper_DownloadRange(url, tableOffset, tableSize, tableBuf)) {
        Log("PkgUtils: Failed to read table");
        free(tableBuf);
        return false;
    }

    PkgEntry* entries = (PkgEntry*)tableBuf;
    uint32_t sfoOffset = 0, sfoSize = 0;
    uint32_t iconOffset = 0, iconSize = 0;

    for (uint32_t i = 0; i < entryCount; i++) {
        uint32_t id = BE32(entries[i].id);
        if (id == 0x1000) {
            sfoOffset = BE32(entries[i].offset);
            sfoSize = BE32(entries[i].size);
        } else if (id == 0x1200) {
            iconOffset = BE32(entries[i].offset);
            iconSize = BE32(entries[i].size);
        }
    }
    free(tableBuf);

    bool success = false;
    if (sfoOffset > 0 && sfoSize > 0 && sfoSize < 256 * 1024 && outTitle) {
        uint8_t* sfoData = (uint8_t*)malloc(sfoSize);
        if (sfoData) {
            if (HttpHelper_DownloadRange(url, sfoOffset, sfoSize, sfoData)) {
                if (ParseSfo(sfoData, sfoSize, outTitle, titleLen, outTitleId, titleIdLen, outCategory, categoryLen)) {
                    success = true;
                }
            }
            free(sfoData);
        }
    }

    if (iconOffset > 0 && iconSize > 0 && iconSize < 5 * 1024 * 1024 && outIconPath && iconPathLen > 1) {
        const char* tempDirs[2] = { "/user/app/sppi_temp", "/data/sppi_temp" };
        const char* chosenDir = NULL;
        for (int d = 0; d < 2; d++) {
            mkdir(tempDirs[d], 0777);
            struct stat dst;
            if (stat(tempDirs[d], &dst) == 0 && S_ISDIR(dst.st_mode)) {
                chosenDir = tempDirs[d];
                break;
            }
        }
        if (chosenDir) {
            char targetPath[256];
            snprintf(targetPath, sizeof(targetPath), "%s/icon_%d.png", chosenDir, taskId);
            uint8_t* iconData = (uint8_t*)malloc(iconSize);
            if (iconData) {
                if (HttpHelper_DownloadRange(url, iconOffset, (int)iconSize, iconData)) {
                    int fd = open(targetPath, O_WRONLY | O_CREAT | O_TRUNC, 0777);
                    if (fd >= 0) {
                        ssize_t written = write(fd, iconData, iconSize);
                        close(fd);
                        if (written == (ssize_t)iconSize) {
                            strncpy(outIconPath, targetPath, (size_t)(iconPathLen - 1));
                            outIconPath[iconPathLen - 1] = '\0';
                        } else {
                            unlink(targetPath);
                            outIconPath[0] = '\0';
                        }
                    }
                }
                free(iconData);
            }
        }
    }

    return success;
}

static void CopySfoStr(char* dst, int dstLen, const uint8_t* data, size_t dataSize, size_t valOffset, uint32_t paramLen) {
    if (!dst || dstLen <= 0 || valOffset >= dataSize) return;
    size_t maxAvail = dataSize - valOffset;
    size_t copyLen = paramLen;
    if (copyLen > maxAvail) copyLen = maxAvail;
    if ((int)copyLen > dstLen - 1) copyLen = (size_t)(dstLen - 1);
    memcpy(dst, data + valOffset, copyLen);
    dst[copyLen] = '\0';
}

bool PkgUtils::ParseSfo(const uint8_t* data, size_t size, char* outTitle, int titleLen, char* outTitleId, int titleIdLen, char* outCategory, int categoryLen) {
    return ParseSfoFull(data, size, outTitle, titleLen, outTitleId, titleIdLen, outCategory, categoryLen, NULL, 0, NULL, 0);
}

bool PkgUtils::ParseSfoFull(const uint8_t* data, size_t size, char* outTitle, int titleLen, char* outTitleId, int titleIdLen, char* outCategory, int categoryLen, char* outVersion, int versionLen, char* outContentId, int contentIdLen) {
    if (!data || size < sizeof(SfoHeader)) return false;

    const SfoHeader* hdr = (const SfoHeader*)data;
    if (hdr->magic != 0x46535000) return false;

    uint32_t keyTableStart = hdr->key_table_start;
    uint32_t dataTableStart = hdr->data_table_start;
    uint32_t entriesCount = hdr->entries_count;
    if (entriesCount > 200) entriesCount = 200;
    if (sizeof(SfoHeader) + (size_t)entriesCount * sizeof(SfoEntry) > size) return false;
    if (keyTableStart >= size || dataTableStart >= size) return false;

    const SfoEntry* entries = (const SfoEntry*)(data + sizeof(SfoHeader));
    char fallbackVer[16] = {0};

    for (uint32_t i = 0; i < entriesCount; i++) {
        size_t keyOff = (size_t)keyTableStart + entries[i].key_offset;
        size_t valOff = (size_t)dataTableStart + entries[i].data_offset;
        if (keyOff >= size || valOff >= size) continue;

        const char* key = (const char*)(data + keyOff);
        size_t keyMax = size - keyOff;
        if (memchr(key, '\0', keyMax) == NULL) continue;

        if (strcmp(key, "TITLE") == 0) {
            CopySfoStr(outTitle, titleLen, data, size, valOff, entries[i].param_len);
        } else if (strcmp(key, "TITLE_ID") == 0) {
            CopySfoStr(outTitleId, titleIdLen, data, size, valOff, entries[i].param_len);
        } else if (strcmp(key, "CATEGORY") == 0) {
            CopySfoStr(outCategory, categoryLen, data, size, valOff, entries[i].param_len);
        } else if (strcmp(key, "APP_VER") == 0) {
            CopySfoStr(outVersion, versionLen, data, size, valOff, entries[i].param_len);
        } else if (strcmp(key, "VERSION") == 0) {
            CopySfoStr(fallbackVer, sizeof(fallbackVer), data, size, valOff, entries[i].param_len);
        } else if (strcmp(key, "CONTENT_ID") == 0) {
            CopySfoStr(outContentId, contentIdLen, data, size, valOff, entries[i].param_len);
        }
    }

    if (outVersion && versionLen > 0 && outVersion[0] == '\0' && fallbackVer[0] != '\0') {
        strncpy(outVersion, fallbackVer, (size_t)(versionLen - 1));
        outVersion[versionLen - 1] = '\0';
    }
    return true;
}
