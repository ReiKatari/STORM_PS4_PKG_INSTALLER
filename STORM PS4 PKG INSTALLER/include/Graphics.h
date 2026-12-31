#pragma once

#include "Common.h"

#include <stdint.h>
#include <vector>
#include <string>
#include <unordered_map>
#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
#include <orbis/Sysmodule.h>
#include "stb_truetype.h"

#define FRAME_WIDTH     1920
#define FRAME_HEIGHT    1080
#define FRAME_DEPTH        4

struct Color {
    uint8_t r, g, b, a;

    Color() : r(0), g(0), b(0), a(255) {}
    Color(uint8_t _r, uint8_t _g, uint8_t _b) : r(_r), g(_g), b(_b), a(255) {}
    Color(uint8_t _r, uint8_t _g, uint8_t _b, uint8_t _a) : r(_r), g(_g), b(_b), a(_a) {}
};

class Scene2D {
private:
    int width;
    int height;
    int depth;
    int video;

    off_t directMemOff;
    size_t directMemAllocationSize;

    uintptr_t videoMemSP;
    void *videoMem;

    char **frameBuffers;
    uint32_t *shadowBuffer;
    OrbisKernelEqueue flipQueue;
    OrbisVideoOutBufferAttribute attr;

    int frameBufferSize;
    int frameBufferCount;
    int activeFrameBufferIdx;
    int lastError;
    int lastFlipResult;
    bool hasFlipEvent;

    void Cleanup();
    bool initFlipQueue();
    bool allocateFrameBuffers(int num);
    bool allocateVideoMem(size_t size, int alignment);

public:
    Scene2D(int w, int h, int pixelDepth);
    ~Scene2D();

    bool Init(size_t memSize, int numFrameBuffers);
    int GetLastError() const { return lastError; }
    int GetLastFlipResult() const { return lastFlipResult; }

    bool SubmitFlip(int frameID);
    void FrameWait(int frameID);
    void FrameBufferSwap();
    void FrameBufferClear();
    void FrameBufferFill(Color color);
    void BlitBuffer(const uint32_t* src, int srcW, int srcH);

    inline uint32_t* GetActiveBuffer() const {
        return shadowBuffer ? shadowBuffer : (uint32_t*)frameBuffers[activeFrameBufferIdx];
    }
    inline int GetWidth() const { return width; }
    inline int GetHeight() const { return height; }

    void DrawPixel(int x, int y, Color color);
    void DrawRectangle(int x, int y, int w, int h, Color color);
    void DrawRoundedRect(int x, int y, int w, int h, int radius, Color color);
    void DrawRoundedOutline(int x, int y, int w, int h, int radius, int thickness, Color color);
};

void Graphics_EnableFallbackFonts(bool enable);
void Graphics_ReleaseFallbackFonts();

struct CachedGlyph {
    int w;
    int h;
    int xoff;
    int yoff;
    int advance;
    uint8_t* bitmap;
};

// TrueType Font Wrapper with persistent glyph bitmap cache (60 FPS on PS4 Jaguar)
class Font {
private:
    std::unordered_map<uint32_t, CachedGlyph> glyphCache;
    uint32_t cachedFbEpoch;
    int ascent;
    int descent;
    int lineGap;
    const CachedGlyph* GetGlyph(uint32_t cp);

public:
    stbtt_fontinfo info;
    uint8_t* ttf_buffer;
    bool is_allocated;
    bool is_bold;
    float scale;
    int pixelHeight;

    Font(const char* path, int pixelHeight, bool bold = false);
    Font(const uint8_t* buffer, size_t size, int pixelHeight, bool bold = false);
    ~Font();

    int DrawText(Scene2D* scene, int x, int y, const char* text, Color color);
    int DrawTextClipped(Scene2D* scene, int x, int y, int maxWidth, const char* text, Color color);
    int GetTextWidth(const char* text);
};

class PNG {
public:
    int width, height;
    uint32_t *data;
    uint32_t *thumb72;

    PNG(const char *path);
    PNG(const uint8_t *buffer, int size);
    ~PNG();
    void Draw(Scene2D *scene, int x, int y);
    void Draw(Scene2D *scene, int x, int y, int w, int h);
};
