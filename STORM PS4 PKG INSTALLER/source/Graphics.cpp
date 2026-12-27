#include "../include/Graphics.h"
#include <orbis/VideoOut.h>
#include <orbis/Sysmodule.h>
#include <orbis/_types/sysmodule.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

#define STB_IMAGE_IMPLEMENTATION
#include "../include/stb_image.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "../include/stb_truetype.h"

#include "../include/Common.h"

// Fast exact integer alpha blend (no float math per pixel!)
static inline uint32_t BlendPixel(uint32_t dst, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (a == 255) return 0x80000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    if (a == 0) return dst;
    uint32_t inv = 255u - a;
    uint32_t dr = (dst >> 16) & 0xFFu;
    uint32_t dg = (dst >> 8) & 0xFFu;
    uint32_t db = dst & 0xFFu;
    uint32_t out_r = (r * a + dr * inv + 127u) / 255u;
    uint32_t out_g = (g * a + dg * inv + 127u) / 255u;
    uint32_t out_b = (b * a + db * inv + 127u) / 255u;
    return 0x80000000u | (out_r << 16) | (out_g << 8) | out_b;
}

// Shared PS4 system Unicode fallback fonts (CJK, Arabic/Urdu, Indic, Vietnamese, extended Cyrillic alongside Century Gothic)
#define MAX_FALLBACK_FONTS 4
static stbtt_fontinfo s_fbInfos[MAX_FALLBACK_FONTS];
static uint8_t* s_fbBufs[MAX_FALLBACK_FONTS] = { NULL, NULL, NULL, NULL };
static int s_fbCount = 0;
static bool s_fbTried = false;

static void EnsureFallbackFontsLoaded() {
    if (s_fbTried) return;
    s_fbTried = true;
    const char* candidates[] = {
        "/app0/assets/cjk_fallback.ttf",
        "/preinst/common/font/DFHEI5-SONY.ttf",
        "/preinst/common/font/n023055m.ttf",
        "/preinst/common/font/SST-Arabic-Roman.ttf",
        "/preinst/common/font/SST-Roman.ttf",
        "/system_ex/common_ex/font/DFHEI5-SONY.ttf",
        "/system_ex/common_ex/font/n023055m.ttf",
        "/system_ex/common_ex/font/SST-Arabic-Roman.ttf",
        "/system/common/font/DFHEI5-SONY.ttf",
        NULL
    };
    for (int i = 0; candidates[i] != NULL && s_fbCount < MAX_FALLBACK_FONTS; i++) {
        FILE* f = fopen(candidates[i], "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz <= 0 || sz > 24 * 1024 * 1024) {
            fclose(f);
            continue;
        }
        uint8_t* buf = (uint8_t*)malloc((size_t)sz);
        if (!buf) {
            fclose(f);
            continue;
        }
        if ((long)fread(buf, 1, (size_t)sz, f) == sz &&
            stbtt_InitFont(&s_fbInfos[s_fbCount], buf, stbtt_GetFontOffsetForIndex(buf, 0))) {
            s_fbBufs[s_fbCount] = buf;
            s_fbCount++;
            fclose(f);
            Log("Font: Unicode fallback #%d loaded from %s (%ld bytes)", s_fbCount, candidates[i], sz);
            continue;
        }
        free(buf);
        fclose(f);
    }
}

static uint32_t Utf8NextCodepoint(const char** pStr) {
    const uint8_t* s = (const uint8_t*)*pStr;
    if (!s || !*s) return 0;

    uint32_t cp = 0;
    if (s[0] < 0x80) {
        cp = s[0];
        *pStr += 1;
    } else if ((s[0] & 0xE0) == 0xC0 && s[1]) {
        cp = ((s[0] & 0x1F) << 6) | (s[1] & 0x3F);
        *pStr += 2;
    } else if ((s[0] & 0xF0) == 0xE0 && s[1] && s[2]) {
        cp = ((s[0] & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        *pStr += 3;
    } else if ((s[0] & 0xF8) == 0xF0 && s[1] && s[2] && s[3]) {
        cp = ((s[0] & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
        *pStr += 4;
    } else {
        cp = s[0];
        *pStr += 1;
    }
    return cp;
}

Font::Font(const char* path, int pixelHeight, bool bold)
    : ascent(0), descent(0), lineGap(0), ttf_buffer(NULL), is_allocated(false), is_bold(bold), scale(0), pixelHeight(pixelHeight) {
    FILE* f = fopen(path, "rb");
    if (!f) {
        Log("Font: Failed to open %s", path);
        return;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return;
    }
    long size = ftell(f);
    if (size <= 0 || size > 32 * 1024 * 1024) {
        Log("Font: Invalid file size (%ld) for %s", size, path);
        fclose(f);
        return;
    }
    fseek(f, 0, SEEK_SET);
    ttf_buffer = (uint8_t*)malloc((size_t)size);
    if (!ttf_buffer) {
        fclose(f);
        return;
    }
    size_t readBytes = fread(ttf_buffer, 1, (size_t)size, f);
    fclose(f);
    if (readBytes != (size_t)size) {
        Log("Font: Short read (%zu/%ld) for %s", readBytes, size, path);
        free(ttf_buffer);
        ttf_buffer = NULL;
        return;
    }
    is_allocated = true;
    if (!stbtt_InitFont(&info, ttf_buffer, stbtt_GetFontOffsetForIndex(ttf_buffer, 0))) {
        free(ttf_buffer);
        ttf_buffer = NULL;
        is_allocated = false;
        return;
    }
    scale = stbtt_ScaleForPixelHeight(&info, (float)pixelHeight);
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);
}

Font::Font(const uint8_t* buffer, size_t size, int pixelHeight, bool bold)
    : ascent(0), descent(0), lineGap(0), ttf_buffer(NULL), is_allocated(false), is_bold(bold), scale(0), pixelHeight(pixelHeight) {
    if (!buffer || size == 0) return;
    ttf_buffer = (uint8_t*)buffer;
    if (!stbtt_InitFont(&info, ttf_buffer, stbtt_GetFontOffsetForIndex(ttf_buffer, 0))) {
        ttf_buffer = NULL;
        return;
    }
    scale = stbtt_ScaleForPixelHeight(&info, (float)pixelHeight);
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);
}

Font::~Font() {
    for (auto& kv : glyphCache) {
        if (kv.second.bitmap) free(kv.second.bitmap);
    }
    glyphCache.clear();
    if (ttf_buffer && is_allocated) {
        free(ttf_buffer);
        ttf_buffer = NULL;
    }
}

static float DistToSegment(float px, float py, float x1, float y1, float x2, float y2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    float lenSq = dx * dx + dy * dy;
    if (lenSq <= 0.0001f) {
        float ex = px - x1;
        float ey = py - y1;
        return sqrtf(ex * ex + ey * ey);
    }
    float t = ((px - x1) * dx + (py - y1) * dy) / lenSq;
    if (t < 0.0f) t = 0.0f;
    else if (t > 1.0f) t = 1.0f;
    float cx = x1 + t * dx;
    float cy = y1 + t * dy;
    float ex = px - cx;
    float ey = py - cy;
    return sqrtf(ex * ex + ey * ey);
}

static bool SynthesizeButtonGlyph(uint32_t cp, int pixelHeight, CachedGlyph* g) {
    if (cp != 0x25B3u && cp != 0x25A1u && cp != 0x25CBu) return false;
    int sz = (int)(pixelHeight * 0.72f);
    if (sz < 10) sz = 10;
    const int pad = 1;
    int w = sz + pad * 2;
    int h = sz + pad * 2;
    if (w > 256 || h > 256) return false;

    uint8_t* bmp = (uint8_t*)calloc((size_t)(w * h), 1);
    if (!bmp) return false;

    float stroke = (float)pixelHeight * 0.082f;
    if (stroke < 1.25f) stroke = 1.25f;
    float ht = stroke * 0.5f;

    float left = (float)pad + ht + 0.5f;
    float top = (float)pad + ht + 0.5f;
    float right = (float)pad + (float)sz - ht - 0.5f;
    float bot = (float)pad + (float)sz - ht - 0.5f;
    float cx = (float)pad + (float)sz * 0.5f;
    float cy = (float)pad + (float)sz * 0.5f;
    float triH = bot - top;
    float triHalfW = triH / 1.7320508f;
    float maxHalfW = (float)sz * 0.5f - ht - 0.5f;
    if (triHalfW > maxHalfW) triHalfW = maxHalfW;
    float rad = (float)sz * 0.5f - ht - 0.5f;

    for (int py = 0; py < h; py++) {
        for (int px = 0; px < w; px++) {
            int hits = 0;
            for (int sy = 0; sy < 4; sy++) {
                float fy = (float)py + ((float)sy + 0.5f) * 0.25f;
                for (int sx = 0; sx < 4; sx++) {
                    float fx = (float)px + ((float)sx + 0.5f) * 0.25f;
                    float d = 1e9f;
                    if (cp == 0x25B3u) {
                        float d1 = DistToSegment(fx, fy, cx, top, cx + triHalfW, bot);
                        float d2 = DistToSegment(fx, fy, cx + triHalfW, bot, cx - triHalfW, bot);
                        float d3 = DistToSegment(fx, fy, cx - triHalfW, bot, cx, top);
                        d = d1;
                        if (d2 < d) d = d2;
                        if (d3 < d) d = d3;
                    } else if (cp == 0x25A1u) {
                        float d1 = DistToSegment(fx, fy, left, top, right, top);
                        float d2 = DistToSegment(fx, fy, right, top, right, bot);
                        float d3 = DistToSegment(fx, fy, right, bot, left, bot);
                        float d4 = DistToSegment(fx, fy, left, bot, left, top);
                        d = d1;
                        if (d2 < d) d = d2;
                        if (d3 < d) d = d3;
                        if (d4 < d) d = d4;
                    } else {
                        float dx = fx - cx;
                        float dy = fy - cy;
                        d = fabsf(sqrtf(dx * dx + dy * dy) - rad);
                    }
                    if (d <= ht) hits++;
                }
            }
            bmp[py * w + px] = (uint8_t)((hits * 255) / 16);
        }
    }

    int gap = (int)(pixelHeight * 0.14f);
    if (gap < 2) gap = 2;
    g->w = w;
    g->h = h;
    g->xoff = 0;
    g->yoff = -sz + (int)(pixelHeight * 0.03f);
    g->advance = sz + gap;
    g->bitmap = bmp;
    return true;
}

const CachedGlyph* Font::GetGlyph(uint32_t cp) {
    auto it = glyphCache.find(cp);
    if (it != glyphCache.end()) {
        return &it->second;
    }
    // Cap cache size to avoid unbounded memory growth on CJK titles
    if (glyphCache.size() > 1024) {
        for (auto& kv : glyphCache) {
            if (kv.second.bitmap) free(kv.second.bitmap);
        }
        glyphCache.clear();
    }

    CachedGlyph g;
    memset(&g, 0, sizeof(g));
    if (SynthesizeButtonGlyph(cp, pixelHeight, &g)) {
        auto inserted = glyphCache.emplace(cp, g);
        return &inserted.first->second;
    }

    const stbtt_fontinfo* activeInfo = &info;
    float activeScale = scale;
    int glyphIdx = stbtt_FindGlyphIndex(&info, (int)cp);
    if (glyphIdx == 0 && cp >= 0x0080u) {
        EnsureFallbackFontsLoaded();
        for (int fi = 0; fi < s_fbCount; fi++) {
            if (!s_fbBufs[fi]) continue;
            int fbIdx = stbtt_FindGlyphIndex(&s_fbInfos[fi], (int)cp);
            if (fbIdx != 0) {
                activeInfo = &s_fbInfos[fi];
                activeScale = stbtt_ScaleForPixelHeight(&s_fbInfos[fi], (float)pixelHeight);
                break;
            }
        }
    }

    int ax = 0, lsb = 0;
    stbtt_GetCodepointHMetrics(activeInfo, (int)cp, &ax, &lsb);
    g.advance = (int)(ax * activeScale);

    int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    stbtt_GetCodepointBitmapBox(activeInfo, (int)cp, activeScale, activeScale, &x1, &y1, &x2, &y2);
    g.w = x2 - x1;
    g.h = y2 - y1;
    g.xoff = x1;
    g.yoff = y1;

    if (g.w > 0 && g.h > 0 && g.w <= 256 && g.h <= 256) {
        g.bitmap = (uint8_t*)malloc((size_t)(g.w * g.h));
        if (g.bitmap) {
            stbtt_MakeCodepointBitmap(activeInfo, g.bitmap, g.w, g.h, g.w, activeScale, activeScale, (int)cp);
        }
    }

    auto inserted = glyphCache.emplace(cp, g);
    return &inserted.first->second;
}

int Font::GetTextWidth(const char* text) {
    if (!ttf_buffer || !text) return 0;
    int width = 0;
    const char* ptr = text;
    uint32_t prevCp = 0;
    uint32_t cp = 0;
    while ((cp = Utf8NextCodepoint(&ptr)) != 0) {
        const CachedGlyph* g = GetGlyph(cp);
        if (prevCp != 0) {
            width += (int)(stbtt_GetCodepointKernAdvance(&info, (int)prevCp, (int)cp) * scale);
        }
        width += g->advance + (is_bold ? 1 : 0);
        prevCp = cp;
    }
    return width;
}

int Font::DrawText(Scene2D* scene, int x, int y, const char* text, Color color) {
    if (!ttf_buffer || !text || !scene) return 0;

    int baseline = y + (int)(ascent * scale);
    int startX = x;
    const char* ptr = text;
    uint32_t prevCp = 0;
    uint32_t cp = 0;

    uint32_t* fb = scene->GetActiveBuffer();
    const int fbW = scene->GetWidth();
    const int fbH = scene->GetHeight();

    while ((cp = Utf8NextCodepoint(&ptr)) != 0) {
        if (prevCp != 0) {
            x += (int)(stbtt_GetCodepointKernAdvance(&info, (int)prevCp, (int)cp) * scale);
        }
        const CachedGlyph* g = GetGlyph(cp);
        if (g->bitmap) {
            int gy = baseline + g->yoff;
            int gx = x + g->xoff;
            for (int r = 0; r < g->h; r++) {
                int py = gy + r;
                if (py < 0 || py >= fbH) continue;
                uint32_t* row = fb + py * fbW;
                const uint8_t* src = g->bitmap + r * g->w;
                for (int c = 0; c < g->w; c++) {
                    uint8_t ga = src[c];
                    if (ga == 0) continue;
                    int px = gx + c;
                    if (px < 0 || px >= fbW) continue;
                    uint8_t alpha = (uint8_t)((ga * color.a) >> 8);
                    row[px] = BlendPixel(row[px], color.r, color.g, color.b, alpha);
                    if (is_bold && (px + 1) < fbW) {
                        uint8_t boldAlpha = (uint8_t)((alpha * 192u) >> 8);
                        row[px + 1] = BlendPixel(row[px + 1], color.r, color.g, color.b, boldAlpha);
                    }
                }
            }
        }
        x += g->advance + (is_bold ? 1 : 0);
        prevCp = cp;
    }
    return x - startX;
}

int Font::DrawTextClipped(Scene2D* scene, int x, int y, int maxWidth, const char* text, Color color) {
    if (!ttf_buffer || !text || !scene || maxWidth <= 0) return 0;
    if (GetTextWidth(text) <= maxWidth) {
        return DrawText(scene, x, y, text, color);
    }

    const char* ellipsis = "...";
    int ellipsisW = GetTextWidth(ellipsis);
    if (ellipsisW >= maxWidth) return 0;

    int curW = 0;
    const char* ptr = text;
    const char* lastGoodEnd = text;
    uint32_t prevCp = 0;
    uint32_t cp = 0;
    while ((cp = Utf8NextCodepoint(&ptr)) != 0) {
        int kern = (prevCp != 0) ? (int)(stbtt_GetCodepointKernAdvance(&info, (int)prevCp, (int)cp) * scale) : 0;
        const CachedGlyph* g = GetGlyph(cp);
        int adv = g->advance + (is_bold ? 1 : 0);
        if (curW + kern + adv + ellipsisW > maxWidth) break;
        curW += kern + adv;
        lastGoodEnd = ptr;
        prevCp = cp;
    }

    size_t keepLen = (size_t)(lastGoodEnd - text);
    while (keepLen > 0 && text[keepLen - 1] == ' ') keepLen--;
    char stackBuf[512];
    if (keepLen + 4 <= sizeof(stackBuf)) {
        memcpy(stackBuf, text, keepLen);
        memcpy(stackBuf + keepLen, ellipsis, 4);
        return DrawText(scene, x, y, stackBuf, color);
    }
    std::string out(text, keepLen);
    out += ellipsis;
    return DrawText(scene, x, y, out.c_str(), color);
}

Scene2D::Scene2D(int w, int h, int pixelDepth) {
    width = w;
    height = h;
    depth = pixelDepth;
    video = -1;
    directMemOff = 0;
    directMemAllocationSize = 0;
    videoMemSP = 0;
    flipQueue = 0;
    videoMem = NULL;
    frameBuffers = NULL;
    frameBufferSize = 0;
    frameBufferCount = 0;
    activeFrameBufferIdx = 0;
}

Scene2D::~Scene2D() {
    if (flipQueue) {
        sceKernelDeleteEqueue(flipQueue);
        flipQueue = 0;
    }
    if (video >= 0) {
        sceVideoOutClose(video);
        video = -1;
    }
    if (frameBuffers) {
        free(frameBuffers);
        frameBuffers = NULL;
    }
    if (videoMem && directMemAllocationSize > 0) {
        sceKernelMunmap(videoMem, directMemAllocationSize);
        videoMem = NULL;
    }
    if (directMemAllocationSize > 0) {
        sceKernelReleaseDirectMemory(directMemOff, directMemAllocationSize);
        directMemAllocationSize = 0;
    }
}

bool Scene2D::Init(size_t memSize, int numFrameBuffers) {
    video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, NULL);
    if (video < 0) {
        Log("Graphics: sceVideoOutOpen failed (0x%08X)", video);
        return false;
    }
    if (!allocateVideoMem(memSize, 2 * 1024 * 1024)) {
        Log("Graphics: allocateVideoMem failed");
        return false;
    }
    if (!allocateFrameBuffers(numFrameBuffers)) {
        Log("Graphics: allocateFrameBuffers failed");
        return false;
    }
    if (!initFlipQueue()) {
        Log("Graphics: initFlipQueue failed");
        return false;
    }
    int ret = sceVideoOutRegisterBuffers(video, 0, (void **)frameBuffers, numFrameBuffers, &attr);
    if (ret < 0) {
        Log("Graphics: sceVideoOutRegisterBuffers failed (0x%08X)", ret);
        return false;
    }
    activeFrameBufferIdx = 0;
    return true;
}

bool Scene2D::initFlipQueue() {
    int rc = sceKernelCreateEqueue(&flipQueue, "flipQueue");
    if (rc < 0) return false;
    sceVideoOutAddFlipEvent(flipQueue, video, 0);
    return true;
}

bool Scene2D::allocateFrameBuffers(int num) {
    frameBuffers = (char **)malloc(num * sizeof(char *));
    if (!frameBuffers) return false;
    frameBufferSize = width * height * depth;
    frameBufferCount = num;
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, ORBIS_VIDEO_OUT_TILING_MODE_LINEAR, 0, width, height, width);
    for (int i = 0; i < num; i++) {
        frameBuffers[i] = (char *)videoMem + (i * frameBufferSize);
    }
    return true;
}

bool Scene2D::allocateVideoMem(size_t size, int alignment) {
    int ret = sceKernelAllocateDirectMemory(0,
                                            sceKernelGetDirectMemorySize(),
                                            size,
                                            alignment,
                                            ORBIS_KERNEL_WC_GARLIC,
                                            &directMemOff);
    if (ret < 0) return false;
    directMemAllocationSize = size;
    return sceKernelMapDirectMemory(&videoMem,
                                    size,
                                    ORBIS_KERNEL_PROT_CPU_READ | ORBIS_KERNEL_PROT_CPU_WRITE | ORBIS_KERNEL_PROT_GPU_READ | ORBIS_KERNEL_PROT_GPU_WRITE,
                                    0,
                                    directMemOff,
                                    alignment) >= 0;
}

void Scene2D::SubmitFlip(int frameID) {
    sceVideoOutSubmitFlip(video, activeFrameBufferIdx, ORBIS_VIDEO_OUT_FLIP_VSYNC, 0);
    activeFrameBufferIdx = (activeFrameBufferIdx + 1) % frameBufferCount;
}

void Scene2D::FrameWait(int frameID) {
    OrbisKernelEvent ev;
    int out = 0;
    while (sceKernelWaitEqueue(flipQueue, &ev, 1, &out, 0) < 0) {
    }
}

void Scene2D::FrameBufferSwap() {}

void Scene2D::FrameBufferClear() {
    uint32_t* buf = (uint32_t*)frameBuffers[activeFrameBufferIdx];
    memset(buf, 0, (size_t)width * height * sizeof(uint32_t));
}

void Scene2D::FrameBufferFill(Color color) {
    uint32_t val = 0x80000000u | ((uint32_t)color.r << 16) | ((uint32_t)color.g << 8) | color.b;
    uint32_t *buf = (uint32_t*)frameBuffers[activeFrameBufferIdx];
    int count = width * height;
    for (int i = 0; i < count; i++) buf[i] = val;
}

void Scene2D::BlitBuffer(const uint32_t* src, int srcW, int srcH) {
    if (!src) return;
    uint32_t* dst = (uint32_t*)frameBuffers[activeFrameBufferIdx];
    if (srcW == width && srcH == height) {
        memcpy(dst, src, (size_t)width * height * sizeof(uint32_t));
        return;
    }
    int copyW = (srcW < width) ? srcW : width;
    int copyH = (srcH < height) ? srcH : height;
    for (int y = 0; y < copyH; y++) {
        memcpy(&dst[y * width], &src[y * srcW], (size_t)copyW * sizeof(uint32_t));
    }
}

void Scene2D::DrawPixel(int x, int y, Color color) {
    if (x < 0 || x >= width || y < 0 || y >= height) return;
    uint32_t *buf = (uint32_t*)frameBuffers[activeFrameBufferIdx];
    uint32_t offset = (uint32_t)(y * width + x);
    buf[offset] = BlendPixel(buf[offset], color.r, color.g, color.b, color.a);
}

void Scene2D::DrawRectangle(int x, int y, int w, int h, Color color) {
    if (x >= width || y >= height) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > width) w = width - x;
    if (y + h > height) h = height - y;
    if (w <= 0 || h <= 0) return;

    uint32_t* buffer = (uint32_t*)this->frameBuffers[this->activeFrameBufferIdx];
    if (color.a < 255) {
        uint32_t a = color.a;
        uint32_t inv = 255u - a;
        uint32_t sr = color.r * a;
        uint32_t sg = color.g * a;
        uint32_t sb = color.b * a;
        for (int row = 0; row < h; row++) {
            uint32_t* rowPtr = buffer + (y + row) * width + x;
            for (int col = 0; col < w; col++) {
                uint32_t bg = rowPtr[col];
                uint32_t r = (sr + ((bg >> 16) & 0xFFu) * inv) >> 8;
                uint32_t g = (sg + ((bg >> 8) & 0xFFu) * inv) >> 8;
                uint32_t b = (sb + (bg & 0xFFu) * inv) >> 8;
                rowPtr[col] = 0x80000000u | (r << 16) | (g << 8) | b;
            }
        }
        return;
    }

    uint32_t encodedColor = 0x80000000u | ((uint32_t)color.r << 16) | ((uint32_t)color.g << 8) | color.b;
    for (int row = 0; row < h; row++) {
        uint32_t* rowPtr = buffer + (y + row) * width + x;
        for (int col = 0; col < w; col++) {
            rowPtr[col] = encodedColor;
        }
    }
}

static const uint8_t font5x7[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5F, 0x00, 0x00, 0x00, 0x07, 0x00, 0x07, 0x00,
    0x14, 0x7F, 0x14, 0x7F, 0x14, 0x24, 0x2A, 0x7F, 0x2A, 0x12, 0x23, 0x13, 0x08, 0x64, 0x62,
    0x36, 0x49, 0x55, 0x22, 0x50, 0x00, 0x05, 0x03, 0x00, 0x00, 0x00, 0x1C, 0x22, 0x41, 0x00,
    0x00, 0x41, 0x22, 0x1C, 0x00, 0x14, 0x08, 0x3E, 0x08, 0x14, 0x08, 0x08, 0x3E, 0x08, 0x08,
    0x00, 0x50, 0x30, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08, 0x08, 0x00, 0x60, 0x60, 0x00, 0x00,
    0x20, 0x10, 0x08, 0x04, 0x02, 0x3E, 0x51, 0x49, 0x45, 0x3E, 0x00, 0x42, 0x7F, 0x40, 0x00,
    0x42, 0x61, 0x51, 0x49, 0x46, 0x21, 0x41, 0x45, 0x4B, 0x31, 0x18, 0x14, 0x12, 0x7F, 0x10,
    0x27, 0x45, 0x45, 0x45, 0x39, 0x3C, 0x4A, 0x49, 0x49, 0x30, 0x01, 0x71, 0x09, 0x05, 0x03,
    0x36, 0x49, 0x49, 0x49, 0x36, 0x06, 0x49, 0x49, 0x29, 0x1E, 0x00, 0x36, 0x36, 0x00, 0x00,
    0x00, 0x56, 0x36, 0x00, 0x00, 0x08, 0x14, 0x22, 0x41, 0x00, 0x14, 0x14, 0x14, 0x14, 0x14,
    0x00, 0x41, 0x22, 0x14, 0x08, 0x02, 0x01, 0x51, 0x09, 0x06, 0x32, 0x49, 0x79, 0x41, 0x3E,
    0x7E, 0x11, 0x11, 0x11, 0x7E, 0x7F, 0x49, 0x49, 0x49, 0x36, 0x3E, 0x41, 0x41, 0x41, 0x22,
    0x7F, 0x41, 0x41, 0x22, 0x1C, 0x7F, 0x49, 0x49, 0x49, 0x41, 0x7F, 0x09, 0x09, 0x09, 0x01,
    0x3E, 0x41, 0x49, 0x49, 0x7A, 0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00, 0x41, 0x7F, 0x41, 0x00,
    0x20, 0x40, 0x41, 0x3F, 0x01, 0x7F, 0x08, 0x14, 0x22, 0x41, 0x7F, 0x40, 0x40, 0x40, 0x40,
    0x7F, 0x02, 0x0C, 0x02, 0x7F, 0x7F, 0x04, 0x08, 0x10, 0x7F, 0x3E, 0x41, 0x41, 0x41, 0x3E,
    0x7F, 0x09, 0x09, 0x09, 0x06, 0x3E, 0x41, 0x51, 0x21, 0x5E, 0x7F, 0x09, 0x19, 0x29, 0x46,
    0x46, 0x49, 0x49, 0x49, 0x31, 0x01, 0x01, 0x7F, 0x01, 0x01, 0x3F, 0x40, 0x40, 0x40, 0x3F,
    0x1F, 0x20, 0x40, 0x20, 0x1F, 0x3F, 0x40, 0x38, 0x40, 0x3F, 0x63, 0x14, 0x08, 0x14, 0x63,
    0x07, 0x08, 0x70, 0x08, 0x07, 0x61, 0x51, 0x49, 0x45, 0x43, 0x00, 0x7F, 0x41, 0x41, 0x00,
    0x02, 0x04, 0x08, 0x10, 0x20, 0x00, 0x41, 0x41, 0x7F, 0x00, 0x04, 0x02, 0x01, 0x02, 0x04,
    0x40, 0x40, 0x40, 0x40, 0x40,
};

void Scene2D::DrawText(const char* text, int x, int y, Color color, int scale) {
    if (!text) return;
    int cursorX = x;
    const char* ptr = text;
    uint32_t cp = 0;
    while ((cp = Utf8NextCodepoint(&ptr)) != 0) {
        char c = ' ';
        if (cp >= 'a' && cp <= 'z') c = (char)(cp - 32);
        else if (cp >= 32 && cp <= 95) c = (char)cp;
        if (c < 32 || c > 95) c = ' ';
        int idx = (c - 32) * 5;
        for (int col = 0; col < 5; col++) {
            uint8_t line = font5x7[idx + col];
            for (int row = 0; row < 7; row++) {
                if ((line >> row) & 1) {
                    DrawRectangle(cursorX + (col * scale), y + (row * scale), scale, scale, color);
                }
            }
        }
        cursorX += 6 * scale;
    }
}

PNG::PNG(const char *path) {
    int n;
    this->data = (uint32_t*)stbi_load(path, &this->width, &this->height, &n, 4);
    if (!this->data) {
        Log("PNG: Failed to load %s - %s", path, stbi_failure_reason());
    }
}

PNG::PNG(const uint8_t *buffer, int size) {
    int n;
    this->data = (uint32_t*)stbi_load_from_memory(buffer, size, &this->width, &this->height, &n, 4);
}

PNG::~PNG() {
    if (this->data) stbi_image_free(this->data);
}

void PNG::Draw(Scene2D *scene, int x, int y) {
    if (!this->data || !scene) return;
    uint32_t* fb = scene->GetActiveBuffer();
    const int fbW = scene->GetWidth();
    const int fbH = scene->GetHeight();
    int startX = (x < 0) ? -x : 0;
    int startY = (y < 0) ? -y : 0;
    int endX = (x + this->width > fbW) ? (fbW - x) : this->width;
    int endY = (y + this->height > fbH) ? (fbH - y) : this->height;
    if (startX >= endX || startY >= endY) return;
    for (int j = startY; j < endY; j++) {
        uint32_t* dstRow = fb + (y + j) * fbW + x;
        const uint32_t* srcRow = this->data + j * this->width;
        for (int i = startX; i < endX; i++) {
            uint32_t p = srcRow[i];
            uint8_t a = (p >> 24) & 0xFF;
            if (a == 0) continue;
            uint8_t r = p & 0xFF;
            uint8_t g = (p >> 8) & 0xFF;
            uint8_t b = (p >> 16) & 0xFF;
            dstRow[i] = BlendPixel(dstRow[i], r, g, b, a);
        }
    }
}

void PNG::Draw(Scene2D *scene, int x, int y, int w, int h) {
    if (!this->data || !scene || w <= 0 || h <= 0) return;
    uint32_t* fb = scene->GetActiveBuffer();
    const int fbW = scene->GetWidth();
    const int fbH = scene->GetHeight();
    for (int dy = 0; dy < h; dy++) {
        int py = y + dy;
        if (py < 0 || py >= fbH) continue;
        int sy = (dy * this->height) / h;
        if (sy >= this->height) sy = this->height - 1;
        const uint32_t* srcRow = this->data + sy * this->width;
        uint32_t* dstRow = fb + py * fbW;
        for (int dx = 0; dx < w; dx++) {
            int px = x + dx;
            if (px < 0 || px >= fbW) continue;
            int sx = (dx * this->width) / w;
            if (sx >= this->width) sx = this->width - 1;
            uint32_t p = srcRow[sx];
            uint8_t a = (p >> 24) & 0xFF;
            if (a == 0) continue;
            uint8_t r = p & 0xFF;
            uint8_t g = (p >> 8) & 0xFF;
            uint8_t b = (p >> 16) & 0xFF;
            dstRow[px] = BlendPixel(dstRow[px], r, g, b, a);
        }
    }
}
