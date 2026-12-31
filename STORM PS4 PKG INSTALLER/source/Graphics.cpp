#include "../include/Graphics.h"
#include <orbis/VideoOut.h>
#include <orbis/Sysmodule.h>
#include <orbis/_types/sysmodule.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <algorithm>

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

// Shared PS4 system Unicode fallback fonts (deferred until after first flip + splash hide, capped <= 32 MB)
#define MAX_FALLBACK_FONTS 6
#define MAX_FALLBACK_TOTAL_BYTES (32 * 1024 * 1024)
static stbtt_fontinfo s_fbInfos[MAX_FALLBACK_FONTS];
static uint8_t* s_fbBufs[MAX_FALLBACK_FONTS] = { NULL, NULL, NULL, NULL, NULL, NULL };
static int s_fbCount = 0;
static bool s_fbTried = false;
static bool s_fbEnabled = false;
static uint32_t s_fbEpoch = 0;

void Graphics_EnableFallbackFonts(bool enable) {
    if (enable && !s_fbEnabled) {
        s_fbEpoch++;
    }
    s_fbEnabled = enable;
}

static void EnsureFallbackFontsLoaded() {
    if (!s_fbEnabled || s_fbTried) return;
    s_fbTried = true;
    const char* candidates[] = {
        "/app0/assets/cjk_fallback.ttf",
        "/preinst/common/font/DFHEI5-SONY.ttf",
        "/preinst/common/font/SST-Arabic-Roman.ttf",
        "/preinst/common/font/n023055m.ttf",
        "/preinst/common/font/SST-Devanagari-Regular.ttf",
        "/preinst/common/font/SST-Bengali-Regular.ttf",
        "/system_ex/common_ex/font/DFHEI5-SONY.ttf",
        "/system_ex/common_ex/font/SST-Arabic-Roman.ttf",
        "/system_ex/common_ex/font/SST-Devanagari-Regular.ttf",
        "/system_ex/common_ex/font/SST-Bengali-Regular.ttf",
        "/system/common/font/DFHEI5-SONY.ttf",
        "/system/common/font/SST-Devanagari-Regular.ttf",
        "/system/common/font/SST-Bengali-Regular.ttf",
        NULL
    };
    const char* loadedBasenames[MAX_FALLBACK_FONTS] = { NULL };
    size_t totalBytes = 0;
    for (int i = 0; candidates[i] != NULL && s_fbCount < MAX_FALLBACK_FONTS; i++) {
        const char* slash = strrchr(candidates[i], '/');
        const char* base = slash ? (slash + 1) : candidates[i];
        bool dup = false;
        for (int j = 0; j < s_fbCount; j++) {
            if (loadedBasenames[j] && strcmp(loadedBasenames[j], base) == 0) { dup = true; break; }
        }
        if (dup) continue;
        FILE* f = fopen(candidates[i], "rb");
        if (!f) continue;
        if (fseek(f, 0, SEEK_END) != 0) {
            fclose(f);
            continue;
        }
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz <= 0 || (size_t)sz > 16 * 1024 * 1024 || totalBytes + (size_t)sz > MAX_FALLBACK_TOTAL_BYTES) {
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
            loadedBasenames[s_fbCount] = base;
            s_fbCount++;
            totalBytes += (size_t)sz;
            fclose(f);
            Log("Font: Unicode fallback #%d loaded from %s (%ld bytes)", s_fbCount, candidates[i], sz);
            continue;
        }
        free(buf);
        fclose(f);
    }
}

void Graphics_ReleaseFallbackFonts() {
    for (int i = 0; i < MAX_FALLBACK_FONTS; i++) {
        if (s_fbBufs[i]) {
            free(s_fbBufs[i]);
            s_fbBufs[i] = NULL;
        }
    }
    s_fbCount = 0;
    s_fbTried = false;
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

// Lightweight Arabic & Urdu contextual shaping (Presentation Forms-B) + RTL visual run reversal
struct ArabicForm {
    uint32_t base;
    uint32_t iso;
    uint32_t fin;
    uint32_t ini;
    uint32_t med;
};

static const ArabicForm s_arabicForms[] = {
    {0x0621, 0xFE80, 0,      0,      0     }, // Hamza
    {0x0622, 0xFE81, 0xFE82, 0,      0     }, // Alef Madda
    {0x0623, 0xFE83, 0xFE84, 0,      0     }, // Alef Hamza Above
    {0x0624, 0xFE85, 0xFE86, 0,      0     }, // Waw Hamza
    {0x0625, 0xFE87, 0xFE88, 0,      0     }, // Alef Hamza Below
    {0x0626, 0xFE89, 0xFE8A, 0xFE8B, 0xFE8C}, // Yeh Hamza
    {0x0627, 0xFE8D, 0xFE8E, 0,      0     }, // Alef
    {0x0628, 0xFE8F, 0xFE90, 0xFE91, 0xFE92}, // Beh
    {0x0629, 0xFE93, 0xFE94, 0,      0     }, // Teh Marbuta
    {0x062A, 0xFE95, 0xFE96, 0xFE97, 0xFE98}, // Teh
    {0x062B, 0xFE99, 0xFE9A, 0xFE9B, 0xFE9C}, // Theh
    {0x062C, 0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0}, // Jeem
    {0x062D, 0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4}, // Hah
    {0x062E, 0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8}, // Khah
    {0x062F, 0xFEA9, 0xFEAA, 0,      0     }, // Dal
    {0x0630, 0xFEAB, 0xFEAC, 0,      0     }, // Thal
    {0x0631, 0xFEAD, 0xFEAE, 0,      0     }, // Reh
    {0x0632, 0xFEAF, 0xFEB0, 0,      0     }, // Zain
    {0x0633, 0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4}, // Seen
    {0x0634, 0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8}, // Sheen
    {0x0635, 0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC}, // Sad
    {0x0636, 0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0}, // Dad
    {0x0637, 0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4}, // Tah
    {0x0638, 0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8}, // Zah
    {0x0639, 0xFEC9, 0xFECA, 0xFECB, 0xFECC}, // Ain
    {0x063A, 0xFECD, 0xFECE, 0xFECF, 0xFED0}, // Ghain
    {0x0641, 0xFED1, 0xFED2, 0xFED3, 0xFED4}, // Feh
    {0x0642, 0xFED5, 0xFED6, 0xFED7, 0xFED8}, // Qaf
    {0x0643, 0xFED9, 0xFEDA, 0xFEDB, 0xFEDC}, // Kaf
    {0x0644, 0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0}, // Lam
    {0x0645, 0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4}, // Meem
    {0x0646, 0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8}, // Noon
    {0x0647, 0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC}, // Heh
    {0x0648, 0xFEED, 0xFEEE, 0,      0     }, // Waw
    {0x0649, 0xFEEF, 0xFEF0, 0,      0     }, // Alef Maksura
    {0x064A, 0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4}, // Yeh
    {0x067E, 0xFB56, 0xFB57, 0xFB58, 0xFB59}, // Peh (Urdu)
    {0x0679, 0xFB66, 0xFB67, 0xFB68, 0xFB69}, // Tteh (Urdu)
    {0x0686, 0xFB7A, 0xFB7B, 0xFB7C, 0xFB7D}, // Tcheh (Urdu)
    {0x0688, 0xFB88, 0xFB89, 0,      0     }, // Ddal (Urdu)
    {0x0691, 0xFB8C, 0xFB8D, 0,      0     }, // Rreh (Urdu)
    {0x0698, 0xFB8A, 0xFB8B, 0,      0     }, // Jeh (Urdu)
    {0x06A9, 0xFB8E, 0xFB8F, 0xFB90, 0xFB91}, // Keheh (Urdu)
    {0x06AF, 0xFB92, 0xFB93, 0xFB94, 0xFB95}, // Gaf (Urdu)
    {0x06BA, 0xFB9E, 0xFB9F, 0,      0     }, // Noon Ghunna (Urdu)
    {0x06BE, 0xFBAA, 0xFBAB, 0xFBAC, 0xFBAD}, // Heh Doachashmee (Urdu)
    {0x06C1, 0xFBA6, 0xFBA7, 0xFBA8, 0xFBA9}, // Heh Goal (Urdu)
    {0x06CC, 0xFBFC, 0xFBFD, 0xFBFE, 0xFBFF}, // Farsi Yeh (Urdu)
    {0x06D2, 0xFBAE, 0xFBAF, 0,      0     }, // Yeh Barree (Urdu)
};

static const ArabicForm* FindArabicForm(uint32_t cp) {
    const size_t count = sizeof(s_arabicForms) / sizeof(s_arabicForms[0]);
    for (size_t i = 0; i < count; i++) {
        if (s_arabicForms[i].base == cp) return &s_arabicForms[i];
    }
    return NULL;
}

static bool IsRtlCodepoint(uint32_t cp) {
    return (cp >= 0x0600u && cp <= 0x06FFu) ||
           (cp >= 0x0750u && cp <= 0x077Fu) ||
           (cp >= 0xFB50u && cp <= 0xFDFFu) ||
           (cp >= 0xFE70u && cp <= 0xFEFFu);
}

static bool IsLtrStrongCodepoint(uint32_t cp) {
    return (cp >= 'A' && cp <= 'Z') ||
           (cp >= 'a' && cp <= 'z') ||
           (cp >= '0' && cp <= '9') ||
           (cp >= 0x00C0u && cp <= 0x024Fu);
}

static uint32_t MirrorBracket(uint32_t cp) {
    switch (cp) {
        case '(': return ')';
        case ')': return '(';
        case '[': return ']';
        case ']': return '[';
        case '{': return '}';
        case '}': return '{';
        default:  return cp;
    }
}

static void ShapeVisualCodepoints(const char* text, std::vector<uint32_t>& out) {
    out.clear();
    if (!text) return;

    // Fast path for pure ASCII strings (skips RTL/Arabic shaping completely)
    bool allAscii = true;
    const unsigned char* s = (const unsigned char*)text;
    size_t len = 0;
    while (s[len] != 0) {
        if (s[len] >= 0x80u) { allAscii = false; break; }
        len++;
    }
    if (allAscii) {
        out.resize(len);
        for (size_t i = 0; i < len; i++) out[i] = (uint32_t)s[i];
        return;
    }

    std::vector<uint32_t> raw;
    raw.reserve(64);
    const char* ptr = text;
    uint32_t cp = 0;
    bool hasRtl = false;
    while ((cp = Utf8NextCodepoint(&ptr)) != 0) {
        if (IsRtlCodepoint(cp)) hasRtl = true;
        raw.push_back(cp);
    }
    if (!hasRtl) {
        out.swap(raw);
        return;
    }

    // 1. Contextual Arabic/Urdu joining + Lam-Alef ligatures
    std::vector<uint32_t> shaped;
    shaped.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); i++) {
        uint32_t cur = raw[i];
        const ArabicForm* curF = FindArabicForm(cur);
        if (!curF) {
            shaped.push_back(cur);
            continue;
        }

        bool prevConnects = false;
        if (i > 0) {
            const ArabicForm* prevF = FindArabicForm(raw[i - 1]);
            if (prevF && prevF->ini != 0) prevConnects = true;
        }

        // Lam-Alef ligatures
        if (cur == 0x0644u && i + 1 < raw.size()) {
            uint32_t nxt = raw[i + 1];
            uint32_t ligIso = 0, ligFin = 0;
            if (nxt == 0x0622u) { ligIso = 0xFEF5u; ligFin = 0xFEF6u; }
            else if (nxt == 0x0623u) { ligIso = 0xFEF7u; ligFin = 0xFEF8u; }
            else if (nxt == 0x0625u) { ligIso = 0xFEF9u; ligFin = 0xFEFAu; }
            else if (nxt == 0x0627u) { ligIso = 0xFEFBu; ligFin = 0xFEFCu; }
            if (ligIso != 0) {
                shaped.push_back(prevConnects ? ligFin : ligIso);
                i++;
                continue;
            }
        }

        bool nextConnects = false;
        if (curF->ini != 0 && i + 1 < raw.size()) {
            const ArabicForm* nextF = FindArabicForm(raw[i + 1]);
            if (nextF && nextF->fin != 0) nextConnects = true;
        }

        uint32_t glyphCp = curF->iso;
        if (prevConnects && nextConnects && curF->med != 0) glyphCp = curF->med;
        else if (prevConnects && curF->fin != 0) glyphCp = curF->fin;
        else if (nextConnects && curF->ini != 0) glyphCp = curF->ini;
        shaped.push_back(glyphCp);
    }

    // 2. Visual RTL reordering: reverse RTL spans while keeping embedded LTR tokens (e.g., USB, PC, 12814) left-to-right
    size_t n = shaped.size();
    size_t idx = 0;
    while (idx < n) {
        if (!IsRtlCodepoint(shaped[idx])) {
            out.push_back(shaped[idx++]);
            continue;
        }
        size_t runEnd = idx;
        while (runEnd < n) {
            uint32_t c = shaped[runEnd];
            if (IsRtlCodepoint(c)) {
                runEnd++;
            } else if (!IsLtrStrongCodepoint(c)) {
                // Keep internal spaces/punctuation inside an RTL span only if followed by another RTL char
                size_t probe = runEnd + 1;
                while (probe < n && !IsRtlCodepoint(shaped[probe]) && !IsLtrStrongCodepoint(shaped[probe])) probe++;
                if (probe < n && IsRtlCodepoint(shaped[probe])) runEnd++;
                else break;
            } else {
                break;
            }
        }
        // Attach trailing closing brackets and sentence punctuation directly following an RTL character
        // so strings like "رجوع (دائرة)" mirror both parentheses cleanly inside the RTL visual run,
        // without pulling ':' ahead of a following LTR token (e.g. "UDP بحث: 12814").
        while (runEnd < n) {
            uint32_t c = shaped[runEnd];
            if (c == ')' || c == ']' || c == '}' || c == '!' || c == '.' || c == '?'
                || c == 0x060Cu || c == 0x061Bu || c == 0x061Fu) {
                runEnd++;
            } else if (c == ':' && runEnd + 1 == n) {
                runEnd++;
            } else {
                break;
            }
        }
        for (size_t k = runEnd; k > idx; k--) {
            out.push_back(MirrorBracket(shaped[k - 1]));
        }
        idx = runEnd;
    }
}

Font::Font(const char* path, int pixelHeight, bool bold)
    : cachedFbEpoch(s_fbEpoch), ascent(0), descent(0), lineGap(0), ttf_buffer(NULL), is_allocated(false), is_bold(bold), scale(0), pixelHeight(pixelHeight) {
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
    : cachedFbEpoch(s_fbEpoch), ascent(0), descent(0), lineGap(0), ttf_buffer(NULL), is_allocated(false), is_bold(bold), scale(0), pixelHeight(pixelHeight) {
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
    if (cachedFbEpoch != s_fbEpoch) {
        for (auto& kv : glyphCache) {
            if (kv.second.bitmap) free(kv.second.bitmap);
        }
        glyphCache.clear();
        cachedFbEpoch = s_fbEpoch;
    }
    auto it = glyphCache.find(cp);
    if (it != glyphCache.end()) {
        return &it->second;
    }
    // Bounded half-eviction (keeps ASCII & common UI glyphs hot instead of full cache wipe)
    if (glyphCache.size() >= 2048) {
        size_t target = 1024;
        for (auto it = glyphCache.begin(); it != glyphCache.end() && glyphCache.size() > target; ) {
            if (it->first >= 0x0080u) {
                if (it->second.bitmap) free(it->second.bitmap);
                it = glyphCache.erase(it);
            } else {
                ++it;
            }
        }
        if (glyphCache.size() >= 2048) {
            for (auto& kv : glyphCache) {
                if (kv.second.bitmap) free(kv.second.bitmap);
            }
            glyphCache.clear();
        }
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
    std::vector<uint32_t> cps;
    ShapeVisualCodepoints(text, cps);
    int width = 0;
    uint32_t prevCp = 0;
    for (size_t i = 0; i < cps.size(); i++) {
        uint32_t cp = cps[i];
        const CachedGlyph* g = GetGlyph(cp);
        if (prevCp != 0 && prevCp < 0x0600u && cp < 0x0600u) {
            width += (int)(stbtt_GetCodepointKernAdvance(&info, (int)prevCp, (int)cp) * scale);
        }
        width += g->advance + (is_bold ? 1 : 0);
        prevCp = cp;
    }
    return width;
}

int Font::DrawText(Scene2D* scene, int x, int y, const char* text, Color color) {
    if (!ttf_buffer || !text || !scene) return 0;

    std::vector<uint32_t> cps;
    ShapeVisualCodepoints(text, cps);

    int baseline = y + (int)(ascent * scale);
    int startX = x;
    uint32_t prevCp = 0;

    uint32_t* fb = scene->GetActiveBuffer();
    const int fbW = scene->GetWidth();
    const int fbH = scene->GetHeight();

    for (size_t i = 0; i < cps.size(); i++) {
        uint32_t cp = cps[i];
        if (prevCp != 0 && prevCp < 0x0600u && cp < 0x0600u) {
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
                    uint8_t alpha = (uint8_t)((ga * (uint32_t)color.a + 127u) / 255u);
                    row[px] = BlendPixel(row[px], color.r, color.g, color.b, alpha);
                    if (is_bold && (px + 1) < fbW) {
                        uint8_t boldAlpha = (uint8_t)((alpha * 192u + 127u) / 255u);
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

    std::vector<size_t> cpEnds;
    cpEnds.reserve(64);
    bool hasRtl = false;
    const char* ptr = text;
    uint32_t cp = 0;
    while ((cp = Utf8NextCodepoint(&ptr)) != 0) {
        if (IsRtlCodepoint(cp)) hasRtl = true;
        cpEnds.push_back((size_t)(ptr - text));
    }

    size_t keepLen = 0;
    if (hasRtl) {
        size_t lo = 0;
        size_t hi = cpEnds.size();
        while (lo < hi) {
            size_t mid = lo + (hi - lo + 1) / 2;
            size_t candLen = cpEnds[mid - 1];
            std::string cand(text, candLen);
            cand += ellipsis;
            if (GetTextWidth(cand.c_str()) <= maxWidth) {
                lo = mid;
            } else {
                hi = mid - 1;
            }
        }
        keepLen = (lo > 0) ? cpEnds[lo - 1] : 0;
    } else {
        int curW = 0;
        ptr = text;
        const char* lastGoodEnd = text;
        uint32_t prevCp = 0;
        while ((cp = Utf8NextCodepoint(&ptr)) != 0) {
            int kern = (prevCp != 0 && prevCp < 0x0600u && cp < 0x0600u)
                ? (int)(stbtt_GetCodepointKernAdvance(&info, (int)prevCp, (int)cp) * scale)
                : 0;
            const CachedGlyph* g = GetGlyph(cp);
            int adv = g->advance + (is_bold ? 1 : 0);
            if (curW + kern + adv + ellipsisW > maxWidth) break;
            curW += kern + adv;
            lastGoodEnd = ptr;
            prevCp = cp;
        }
        keepLen = (size_t)(lastGoodEnd - text);
    }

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
    shadowBuffer = NULL;
    memset(&attr, 0, sizeof(attr));
    frameBufferSize = 0;
    frameBufferCount = 0;
    activeFrameBufferIdx = 0;
    lastError = 0;
    lastFlipResult = 0;
    hasFlipEvent = false;
}

void Scene2D::Cleanup() {
    if (flipQueue) {
        sceKernelDeleteEqueue(flipQueue);
        flipQueue = 0;
    }
    hasFlipEvent = false;
    if (video >= 0) {
        sceVideoOutClose(video);
        video = -1;
    }
    if (frameBuffers) {
        free(frameBuffers);
        frameBuffers = NULL;
    }
    if (shadowBuffer) {
        free(shadowBuffer);
        shadowBuffer = NULL;
    }
    if (videoMem && directMemAllocationSize > 0) {
        sceKernelMunmap(videoMem, directMemAllocationSize);
        videoMem = NULL;
    }
    if (directMemAllocationSize > 0) {
        sceKernelReleaseDirectMemory(directMemOff, directMemAllocationSize);
        directMemAllocationSize = 0;
    }
    directMemOff = 0;
    frameBufferCount = 0;
    activeFrameBufferIdx = 0;
}

Scene2D::~Scene2D() {
    Cleanup();
}

bool Scene2D::Init(size_t memSize, int numFrameBuffers) {
    Cleanup();
    lastError = 0;
    lastFlipResult = 0;

    video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, NULL);
    if (video < 0) {
        lastError = video;
        Log("Graphics: sceVideoOutOpen failed (0x%08X)", video);
        return false;
    }

    // Try requested direct memory size (default 32 MB) and gracefully fall back to 20 MB -> alignedMin
    size_t minNeeded = (size_t)width * (size_t)height * (size_t)depth * (size_t)numFrameBuffers;
    size_t alignedMin = (minNeeded + (2 * 1024 * 1024 - 1)) & ~((size_t)(2 * 1024 * 1024 - 1));
    size_t candidates[3] = { memSize, 0x1400000, alignedMin };
    bool memOk = false;
    for (int i = 0; i < 3; i++) {
        size_t req = candidates[i];
        if (req < alignedMin) req = alignedMin;
        if (i > 0 && req == candidates[i - 1]) continue;
        if (allocateVideoMem(req, 2 * 1024 * 1024)) {
            Log("Graphics: allocated direct video mem = %zu bytes", req);
            memOk = true;
            break;
        }
    }
    if (!memOk) {
        Log("Graphics: allocateVideoMem failed (0x%08X)", lastError);
        Cleanup();
        return false;
    }

    if (!allocateFrameBuffers(numFrameBuffers)) {
        Log("Graphics: allocateFrameBuffers failed");
        Cleanup();
        return false;
    }

    if (!initFlipQueue()) {
        Log("Graphics: initFlipQueue warning (will use timed vsync fallback)");
    }

    int ret = sceVideoOutRegisterBuffers(video, 0, (void **)frameBuffers, numFrameBuffers, &attr);
    if (ret < 0) {
        lastError = ret;
        Log("Graphics: sceVideoOutRegisterBuffers failed (0x%08X)", ret);
        Cleanup();
        return false;
    }

    activeFrameBufferIdx = 0;
    size_t shadowBytes = (size_t)width * (size_t)height * (size_t)depth;
    void* alignedPtr = NULL;
    if (posix_memalign(&alignedPtr, 64, shadowBytes) == 0 && alignedPtr) {
        shadowBuffer = (uint32_t*)alignedPtr;
        memset(shadowBuffer, 0, shadowBytes);
        Log("Graphics: allocated 64B-aligned CPU shadow backbuffer (%zu bytes)", shadowBytes);
    } else {
        shadowBuffer = NULL;
        Log("Graphics: shadow backbuffer fallback to direct video memory");
    }
    FrameBufferClear();
    return true;
}

bool Scene2D::initFlipQueue() {
    hasFlipEvent = false;
    int rc = sceKernelCreateEqueue(&flipQueue, "flipQueue");
    if (rc < 0) {
        lastError = rc;
        flipQueue = 0;
        return false;
    }
    int evRc = sceVideoOutAddFlipEvent(flipQueue, video, 0);
    if (evRc < 0) {
        lastError = evRc;
        Log("Graphics: sceVideoOutAddFlipEvent failed (0x%08X)", evRc);
        return false;
    }
    hasFlipEvent = true;
    return true;
}

bool Scene2D::allocateFrameBuffers(int num) {
    frameBuffers = (char **)malloc((size_t)num * sizeof(char *));
    if (!frameBuffers) return false;
    frameBufferSize = width * height * depth;
    frameBufferCount = num;
    memset(&attr, 0, sizeof(attr));
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, ORBIS_VIDEO_OUT_TILING_MODE_LINEAR, 0, width, height, width);
    for (int i = 0; i < num; i++) {
        frameBuffers[i] = (char *)videoMem + ((size_t)i * (size_t)frameBufferSize);
    }
    return true;
}

bool Scene2D::allocateVideoMem(size_t size, int alignment) {
    int memTypes[2] = { ORBIS_KERNEL_WC_GARLIC, ORBIS_KERNEL_WB_ONION };
    for (int t = 0; t < 2; t++) {
        off_t off = 0;
        int ret = sceKernelAllocateDirectMemory(0,
                                                sceKernelGetDirectMemorySize(),
                                                size,
                                                alignment,
                                                memTypes[t],
                                                &off);
        if (ret < 0) {
            lastError = ret;
            continue;
        }
        void* mapped = NULL;
        int mret = sceKernelMapDirectMemory(&mapped,
                                            size,
                                            ORBIS_KERNEL_PROT_CPU_READ | ORBIS_KERNEL_PROT_CPU_WRITE | ORBIS_KERNEL_PROT_GPU_READ | ORBIS_KERNEL_PROT_GPU_WRITE,
                                            0,
                                            off,
                                            alignment);
        if (mret >= 0 && mapped) {
            directMemOff = off;
            directMemAllocationSize = size;
            videoMem = mapped;
            return true;
        }
        lastError = mret;
        sceKernelReleaseDirectMemory(off, size);
    }
    return false;
}

bool Scene2D::SubmitFlip(int frameID) {
    (void)frameID;
    if (video < 0 || frameBufferCount <= 0) {
        lastFlipResult = -1;
        return false;
    }
    if (shadowBuffer && frameBuffers && frameBuffers[activeFrameBufferIdx]) {
        memcpy(frameBuffers[activeFrameBufferIdx], shadowBuffer, (size_t)width * (size_t)height * (size_t)depth);
    }
    int rc = sceVideoOutSubmitFlip(video, activeFrameBufferIdx, ORBIS_VIDEO_OUT_FLIP_VSYNC, 0);
    lastFlipResult = rc;
    if (rc < 0) {
        lastError = rc;
        return false;
    }
    activeFrameBufferIdx = (activeFrameBufferIdx + 1) % frameBufferCount;
    return true;
}

void Scene2D::FrameWait(int frameID) {
    (void)frameID;
    if (lastFlipResult < 0 || !hasFlipEvent || !flipQueue) {
        sceKernelUsleep(16000);
        return;
    }
    OrbisKernelEvent ev;
    int out = 0;
    // Bounded 100ms timeout so FrameWait can NEVER freeze the main thread forever!
    for (int attempt = 0; attempt < 3; attempt++) {
        OrbisKernelUseconds timeout = 100000;
        int rc = sceKernelWaitEqueue(flipQueue, &ev, 1, &out, &timeout);
        if (rc >= 0) return;
        if (rc != (int)0x80020004) { // Only retry on EINTR
            break;
        }
    }
}

void Scene2D::FrameBufferSwap() {}

void Scene2D::FrameBufferClear() {
    uint32_t* buf = GetActiveBuffer();
    memset(buf, 0, (size_t)width * height * sizeof(uint32_t));
}

void Scene2D::FrameBufferFill(Color color) {
    uint32_t val = 0x80000000u | ((uint32_t)color.r << 16) | ((uint32_t)color.g << 8) | color.b;
    uint32_t *buf = GetActiveBuffer();
    int count = width * height;
    for (int i = 0; i < count; i++) buf[i] = val;
}

void Scene2D::BlitBuffer(const uint32_t* src, int srcW, int srcH) {
    if (!src) return;
    uint32_t* dst = GetActiveBuffer();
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
    uint32_t *buf = GetActiveBuffer();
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

    uint32_t* buffer = GetActiveBuffer();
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
                uint32_t r = (sr + ((bg >> 16) & 0xFFu) * inv + 127u) / 255u;
                uint32_t g = (sg + ((bg >> 8) & 0xFFu) * inv + 127u) / 255u;
                uint32_t b = (sb + (bg & 0xFFu) * inv + 127u) / 255u;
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

static int RoundedCornerInset(int rowOffset, int radius) {
    if (radius <= 0 || rowOffset >= radius) return 0;
    float dy = (float)(radius - rowOffset) - 0.5f;
    float r = (float)radius;
    float dxSq = r * r - dy * dy;
    if (dxSq <= 0.0f) return radius;
    int inset = radius - (int)(sqrtf(dxSq) + 0.5f);
    return (inset < 0) ? 0 : inset;
}

void Scene2D::DrawRoundedRect(int x, int y, int w, int h, int radius, Color color) {
    if (w <= 0 || h <= 0) return;
    if (radius <= 0) {
        DrawRectangle(x, y, w, h, color);
        return;
    }
    if (radius > w / 2) radius = w / 2;
    if (radius > h / 2) radius = h / 2;

    // Middle rectangular band in one fast pass
    int midY = y + radius;
    int midH = h - 2 * radius;
    if (midH > 0) {
        DrawRectangle(x, midY, w, midH, color);
    }

    // Top and bottom rounded corner bands
    for (int i = 0; i < radius; i++) {
        int inset = RoundedCornerInset(i, radius);
        int spanW = w - 2 * inset;
        if (spanW > 0) {
            DrawRectangle(x + inset, y + i, spanW, 1, color);
            DrawRectangle(x + inset, y + h - 1 - i, spanW, 1, color);
        }
    }
}

void Scene2D::DrawRoundedOutline(int x, int y, int w, int h, int radius, int thickness, Color color) {
    if (w <= 0 || h <= 0 || thickness <= 0) return;
    if (radius <= 0) {
        DrawRectangle(x, y, w, thickness, color);
        DrawRectangle(x, y + h - thickness, w, thickness, color);
        DrawRectangle(x, y + thickness, thickness, h - 2 * thickness, color);
        DrawRectangle(x + w - thickness, y + thickness, thickness, h - 2 * thickness, color);
        return;
    }
    if (radius > w / 2) radius = w / 2;
    if (radius > h / 2) radius = h / 2;

    int innerR = radius - thickness;
    if (innerR < 0) innerR = 0;

    for (int row = 0; row < h; row++) {
        int py = y + row;
        if (py < 0 || py >= height) continue;

        int outerDist = (row < radius) ? row : ((row >= h - radius) ? (h - 1 - row) : radius);
        int outerInset = RoundedCornerInset(outerDist, radius);
        int x0 = x + outerInset;
        int x1 = x + w - outerInset;

        if (row < thickness || row >= h - thickness) {
            if (x1 > x0) DrawRectangle(x0, py, x1 - x0, 1, color);
        } else {
            int innerRow = row - thickness;
            int innerH = h - 2 * thickness;
            int innerDist = (innerRow < innerR) ? innerRow : ((innerRow >= innerH - innerR) ? (innerH - 1 - innerRow) : innerR);
            int innerInset = thickness + RoundedCornerInset(innerDist, innerR);
            int ix0 = x + innerInset;
            int ix1 = x + w - innerInset;
            if (ix0 > x0) DrawRectangle(x0, py, ix0 - x0, 1, color);
            if (x1 > ix1) DrawRectangle(ix1, py, x1 - ix1, 1, color);
        }
    }
}

PNG::PNG(const char *path) {
    int n;
    this->thumb72 = NULL;
    this->data = (uint32_t*)stbi_load(path, &this->width, &this->height, &n, 4);
    if (!this->data) {
        Log("PNG: Failed to load %s - %s", path, stbi_failure_reason());
    }
}

PNG::PNG(const uint8_t *buffer, int size) {
    int n;
    this->thumb72 = NULL;
    this->data = (uint32_t*)stbi_load_from_memory(buffer, size, &this->width, &this->height, &n, 4);
}

PNG::~PNG() {
    if (this->thumb72) { free(this->thumb72); this->thumb72 = NULL; }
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
    if (w == 72 && h == 72 && this->width > 0 && this->height > 0) {
        if (!this->thumb72) {
            this->thumb72 = (uint32_t*)malloc(72u * 72u * sizeof(uint32_t));
            if (this->thumb72) {
                // Box-averaged 72x72 pre-scale once on first queue render (keeps original data crisp for 512x512 fullscreen!)
                for (int dy = 0; dy < 72; dy++) {
                    int y0 = (dy * this->height) / 72;
                    int y1 = ((dy + 1) * this->height) / 72;
                    if (y1 <= y0) y1 = y0 + 1;
                    if (y1 > this->height) y1 = this->height;
                    for (int dx = 0; dx < 72; dx++) {
                        int x0 = (dx * this->width) / 72;
                        int x1 = ((dx + 1) * this->width) / 72;
                        if (x1 <= x0) x1 = x0 + 1;
                        if (x1 > this->width) x1 = this->width;
                        uint32_t sr = 0, sg = 0, sb = 0, sa = 0, cnt = 0;
                        for (int sy = y0; sy < y1; sy++) {
                            const uint32_t* row = this->data + sy * this->width;
                            for (int sx = x0; sx < x1; sx++) {
                                uint32_t p = row[sx];
                                uint32_t a = (p >> 24) & 0xFFu;
                                sr += (p & 0xFFu) * a;
                                sg += ((p >> 8) & 0xFFu) * a;
                                sb += ((p >> 16) & 0xFFu) * a;
                                sa += a;
                                cnt++;
                            }
                        }
                        if (sa == 0 || cnt == 0) {
                            this->thumb72[dy * 72 + dx] = 0;
                        } else {
                            uint32_t outA = sa / cnt;
                            uint32_t outR = sr / sa;
                            uint32_t outG = sg / sa;
                            uint32_t outB = sb / sa;
                            this->thumb72[dy * 72 + dx] = (outA << 24) | (outB << 16) | (outG << 8) | outR;
                        }
                    }
                }
            }
        }
        if (this->thumb72) {
            int startX = (x < 0) ? -x : 0;
            int startY = (y < 0) ? -y : 0;
            int endX = (x + 72 > fbW) ? (fbW - x) : 72;
            int endY = (y + 72 > fbH) ? (fbH - y) : 72;
            for (int dy = startY; dy < endY; dy++) {
                uint32_t* dstRow = fb + (y + dy) * fbW + x;
                const uint32_t* srcRow = this->thumb72 + dy * 72;
                for (int dx = startX; dx < endX; dx++) {
                    uint32_t p = srcRow[dx];
                    uint8_t a = (p >> 24) & 0xFF;
                    if (a == 0) continue;
                    dstRow[dx] = BlendPixel(dstRow[dx], p & 0xFF, (p >> 8) & 0xFF, (p >> 16) & 0xFF, a);
                }
            }
            return;
        }
    }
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
