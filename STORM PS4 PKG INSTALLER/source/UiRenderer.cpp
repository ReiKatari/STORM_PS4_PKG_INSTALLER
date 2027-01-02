#include "../include/UiRenderer.h"
#include "../include/Localization.h"
#include "../include/WebServer.h"
#include "../include/Common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unordered_map>

// STORM PRISM (5.0.0) - 13 Canonical Themes & 13 Canonical Accents (zero drift from design_tokens_ps4.css)
struct ThemeDef {
    const char* id;
    const char* name;
    bool isLight;
    Color bg;
    Color header;
    Color rowBg;
    Color track;
    Color border;
    Color gridV;
    Color gridH;
};

struct AccentDef {
    const char* name;
    Color accent;
    Color btnTop;
    Color btnBot;
};

static const ThemeDef s_themes[STORM_THEME_COUNT] = {
    // 0: STORM DAY (100% pure #000000 contrast on light)
    {"day", "STORM DAY", true,
     Color(248, 250, 253, 255), Color(237, 242, 248, 255), Color(255, 255, 255, 244),
     Color(226, 232, 240, 255), Color(15, 23, 42, 56), Color(100, 116, 139, 72), Color(100, 116, 139, 44)},
    // 1: STORM NIGHT
    {"night", "STORM NIGHT", false,
     Color(6, 7, 10, 255), Color(13, 16, 22, 255), Color(18, 22, 31, 236),
     Color(11, 14, 20, 255), Color(255, 255, 255, 42), Color(255, 255, 255, 36), Color(255, 255, 255, 22)},
    // 2: STORM MIDNIGHT (canonical STORM PRISM default, DEF-038)
    {"midnight", "STORM MIDNIGHT", false,
     Color(10, 9, 28, 255), Color(18, 16, 48, 255), Color(24, 22, 62, 236),
     Color(15, 13, 40, 255), Color(186, 198, 255, 58), Color(186, 198, 255, 44), Color(186, 198, 255, 26)},
    // 3: STORM DREAM
    {"dream", "STORM DREAM", true,
     Color(228, 210, 252, 255), Color(214, 188, 249, 255), Color(247, 238, 255, 244),
     Color(236, 220, 251, 255), Color(124, 58, 237, 68), Color(109, 40, 217, 72), Color(109, 40, 217, 44)},
    // 4: STORM ELEMENTS
    {"elements", "STORM ELEMENTS", true,
     Color(239, 237, 228, 255), Color(228, 225, 213, 255), Color(252, 251, 247, 246),
     Color(237, 234, 224, 255), Color(45, 62, 48, 62), Color(45, 62, 48, 68), Color(45, 62, 48, 42)},
    // 5: STORM GOTHIC
    {"gothic", "STORM GOTHIC", false,
     Color(16, 11, 20, 255), Color(26, 18, 33, 255), Color(33, 23, 43, 240),
     Color(20, 14, 26, 255), Color(216, 180, 254, 58), Color(216, 180, 254, 44), Color(216, 180, 254, 26)},
    // 6: STORM ENERGY
    {"energy", "STORM ENERGY", false,
     Color(9, 18, 30, 255), Color(16, 30, 48, 255), Color(21, 39, 62, 236),
     Color(12, 23, 38, 255), Color(56, 189, 248, 64), Color(56, 189, 248, 48), Color(56, 189, 248, 28)},
    // 7: STORM BLADE
    {"blade", "STORM BLADE", false,
     Color(15, 18, 22, 255), Color(24, 28, 34, 255), Color(31, 37, 45, 236),
     Color(19, 23, 28, 255), Color(203, 213, 225, 52), Color(203, 213, 225, 42), Color(203, 213, 225, 24)},
    // 8: STORM ELECTRO
    {"electro", "STORM ELECTRO", false,
     Color(6, 21, 34, 255), Color(11, 34, 54, 255), Color(16, 45, 71, 236),
     Color(8, 27, 44, 255), Color(34, 211, 238, 66), Color(34, 211, 238, 50), Color(34, 211, 238, 28)},
    // 9: STORM FANTASY
    {"fantasy", "STORM FANTASY", false,
     Color(19, 14, 36, 255), Color(29, 22, 54, 255), Color(37, 28, 69, 236),
     Color(23, 17, 44, 255), Color(234, 197, 114, 68), Color(234, 197, 114, 52), Color(234, 197, 114, 30)},
    // 10: STORM CYBERPUNK 2077
    {"cyberpunk_2077", "STORM CYBERPUNK 2077", false,
     Color(8, 7, 12, 255), Color(20, 8, 14, 255), Color(29, 12, 20, 240),
     Color(16, 6, 11, 255), Color(252, 238, 10, 96), Color(0, 240, 255, 62), Color(252, 238, 10, 40)},
    // 11: STORM WARHAMMER 40K
    {"warhammer_40k", "STORM WARHAMMER 40K", false,
     Color(11, 9, 8, 255), Color(22, 16, 14, 255), Color(31, 22, 19, 240),
     Color(17, 12, 10, 255), Color(212, 175, 55, 96), Color(212, 175, 55, 58), Color(212, 175, 55, 34)},
    // 12: STORM CITY
    {"city", "STORM CITY", true,
     Color(185, 195, 209, 255), Color(168, 180, 197, 255), Color(211, 220, 231, 242),
     Color(198, 209, 223, 255), Color(30, 41, 59, 86), Color(30, 41, 59, 76), Color(30, 41, 59, 48)}
};

static const AccentDef s_accents[STORM_ACCENT_COUNT] = {
    {"Violet",   Color(139, 92, 246, 255),  Color(124, 58, 237, 255), Color(109, 40, 217, 255)},
    {"Cyan",     Color(6, 182, 212, 255),   Color(14, 116, 144, 255), Color(21, 94, 117, 255)},
    {"Blue",     Color(59, 130, 246, 255),  Color(37, 99, 235, 255),  Color(29, 78, 216, 255)},
    {"Indigo",   Color(99, 102, 241, 255),  Color(79, 70, 229, 255),  Color(67, 56, 202, 255)},
    {"Teal",     Color(20, 184, 166, 255),  Color(15, 118, 110, 255), Color(17, 94, 89, 255)},
    {"Emerald",  Color(16, 185, 129, 255),  Color(4, 120, 87, 255),   Color(6, 95, 70, 255)},
    {"Lime",     Color(132, 204, 22, 255),  Color(77, 124, 15, 255),  Color(63, 98, 18, 255)},
    {"Amber",    Color(245, 158, 11, 255),  Color(180, 83, 9, 255),   Color(146, 64, 14, 255)},
    {"Orange",   Color(249, 115, 22, 255),  Color(194, 65, 12, 255),  Color(154, 52, 18, 255)},
    {"Crimson",  Color(239, 68, 68, 255),   Color(220, 38, 38, 255),  Color(185, 28, 28, 255)},
    {"Rose",     Color(244, 63, 94, 255),   Color(225, 29, 72, 255),  Color(190, 18, 60, 255)},
    {"Pink",     Color(236, 72, 153, 255),  Color(219, 39, 119, 255), Color(190, 24, 93, 255)},
    {"Platinum", Color(226, 232, 240, 255), Color(71, 85, 105, 255),  Color(51, 65, 85, 255)}
};

static Color BlendColor(Color base, Color overlay, uint8_t alpha) {
    uint32_t a = alpha;
    uint32_t inv = 255u - a;
    return Color(
        (uint8_t)((overlay.r * a + base.r * inv + 127u) / 255u),
        (uint8_t)((overlay.g * a + base.g * inv + 127u) / 255u),
        (uint8_t)((overlay.b * a + base.b * inv + 127u) / 255u),
        base.a);
}

const char* UiRenderer_GetThemeId(int themeIndex) {
    if (themeIndex < 0 || themeIndex >= STORM_THEME_COUNT) themeIndex = 2;
    return s_themes[themeIndex].id;
}

int UiRenderer_FindThemeIndex(const char* idOrName) {
    if (!idOrName) return 2;
    for (int i = 0; i < STORM_THEME_COUNT; i++) {
        if (strcasecmp(idOrName, s_themes[i].id) == 0 || strcasecmp(idOrName, s_themes[i].name) == 0) {
            return i;
        }
    }
    return 2;
}

UiTheme UiRenderer_GetTheme(int themeIndex, int accentIndex) {
    if (themeIndex < 0 || themeIndex >= STORM_THEME_COUNT) themeIndex = 2;
    if (accentIndex < 0 || accentIndex >= STORM_ACCENT_COUNT) accentIndex = 0;

    const ThemeDef& td = s_themes[themeIndex];
    const AccentDef& ad = s_accents[accentIndex];

    UiTheme t;
    t.themeIndex = themeIndex;
    t.accentIndex = accentIndex;
    t.isLight = td.isLight;
    t.name = td.name;
    t.accentName = ad.name;
    t.bg = td.bg;
    t.header = Color(td.header.r, td.header.g, td.header.b, 224);
    t.accent = ad.accent;
    t.accentBtnTop = ad.btnTop;
    t.accentBtnBot = ad.btnBot;
    t.rowBg = td.rowBg;
    // Soft ~12% accent tint selection (STORM PRISM 5.0.0: no full-flood accent wash)
    t.rowSel = BlendColor(td.rowBg, ad.accent, 31);
    t.rowSel.a = 248;
    t.track = td.track;
    t.border = td.border;
    t.gridV = td.gridV;
    t.gridH = td.gridH;

    if (td.isLight) {
        // Pure #000000 contrast on light themes (zero dim gray!)
        t.text = Color(0, 0, 0, 255);
        t.muted = Color(0, 0, 0, 255);
        t.cyan = Color(14, 116, 144, 255);     // --ico-cyan #0e7490
        t.success = Color(4, 120, 87, 255);    // --ico-emerald #047857
        t.amber = Color(180, 83, 9, 255);      // --ico-amber #b45309
        t.error = Color(190, 18, 60, 255);     // --ico-rose #be123c
        t.icoViolet = Color(109, 40, 217, 255);
        t.icoIndigo = Color(67, 56, 202, 255);
        t.icoSky = Color(3, 105, 161, 255);
        t.icoCyan = Color(14, 116, 144, 255);
        t.icoTeal = Color(15, 118, 110, 255);
        t.icoEmerald = Color(4, 120, 87, 255);
        t.icoLime = Color(63, 98, 18, 255);
        t.icoAmber = Color(180, 83, 9, 255);
        t.icoOrange = Color(194, 65, 12, 255);
        t.icoRose = Color(190, 18, 60, 255);
        t.icoPink = Color(190, 24, 93, 255);
    } else {
        // Pure #ffffff contrast on dark themes
        t.text = Color(255, 255, 255, 255);
        t.muted = Color(255, 255, 255, 255);
        t.cyan = Color(34, 211, 238, 255);     // --ico-cyan #22d3ee
        t.success = Color(52, 211, 153, 255);  // --ico-emerald #34d399
        t.amber = Color(251, 191, 36, 255);    // --ico-amber #fbbf24
        t.error = Color(251, 113, 133, 255);   // --ico-rose #fb7185
        t.icoViolet = Color(192, 132, 252, 255);
        t.icoIndigo = Color(129, 140, 248, 255);
        t.icoSky = Color(56, 189, 248, 255);
        t.icoCyan = Color(34, 211, 238, 255);
        t.icoTeal = Color(45, 212, 191, 255);
        t.icoEmerald = Color(52, 211, 153, 255);
        t.icoLime = Color(163, 230, 53, 255);
        t.icoAmber = Color(251, 191, 36, 255);
        t.icoOrange = Color(251, 146, 60, 255);
        t.icoRose = Color(251, 113, 133, 255);
        t.icoPink = Color(244, 114, 182, 255);
    }
    return t;
}

UiTheme UiRenderer_GetDefaultTheme() {
    return UiRenderer_GetTheme(2, 0); // STORM MIDNIGHT + Violet (DEF-038)
}

// STORM PRISM (5.0.0): 4 directional 1px bevels + crystal top-left specular rim + 2px accent outline when active
static void DrawMonolithPanel(Scene2D* scene, int x, int y, int w, int h, int radius, Color fill, bool active, const UiTheme* th) {
    if (!scene || !th || w <= 4 || h <= 4) return;
    int r = radius;
    if (r < 0) r = 0;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;

    scene->DrawRoundedRect(x, y, w, h, r, fill);
    if (!active) {
        scene->DrawRoundedOutline(x, y, w, h, r, 1, th->border);
    }

    Color bevelTop = th->isLight ? Color(255, 255, 255, 235) : Color(255, 255, 255, 76);
    Color bevelLeft = th->isLight ? Color(255, 255, 255, 190) : Color(255, 255, 255, 52);
    Color bevelRight = th->isLight ? Color(15, 23, 42, 42) : Color(4, 2, 12, 184);
    Color bevelBot = th->isLight ? Color(15, 23, 42, 64) : Color(4, 2, 12, 214);
    Color innerTop = th->isLight ? Color(255, 255, 255, 175) : Color(196, 181, 253, 42);

    int spanW = w - 2 * r;
    int spanH = h - 2 * r;
    if (spanW > 0) {
        scene->DrawRectangle(x + r, y, spanW, 1, bevelTop);
        scene->DrawRectangle(x + r, y + 1, spanW, 1, innerTop);
        // STORM PRISM crystal top-left specular rim highlight
        int rimW = spanW / 3;
        if (rimW > 12) {
            scene->DrawRectangle(x + r, y, rimW, 1, th->isLight ? Color(255, 255, 255, 255) : Color(255, 255, 255, 128));
        }
        scene->DrawRectangle(x + r, y + h - 1, spanW, 1, bevelBot);
    }
    if (spanH > 0) {
        scene->DrawRectangle(x, y + r, 1, spanH, bevelLeft);
        scene->DrawRectangle(x + w - 1, y + r, 1, spanH, bevelRight);
    }

    if (active) {
        scene->DrawRoundedOutline(x, y, w, h, r, 2, th->accent);
        if (spanH > 0) {
            scene->DrawRectangle(x + 2, y + r, 4, spanH, th->accent);
        }
    }
}

// STORM PRISM 5.0.0: Harmonized jewel status/action pill strictly with #FFFFFF text (>=4.5:1)
static void DrawJewelPill(Scene2D* scene, Font* font, int x, int y, int w, int h, Color topFill, Color botFill, const char* label) {
    if (!scene || !font || !label || w <= 8 || h <= 8) return;
    scene->DrawRoundedRect(x, y, w, h, 6, topFill);
    scene->DrawRectangle(x + 2, y + h / 2, w - 4, h / 2 - 2, botFill);
    scene->DrawRoundedOutline(x, y, w, h, 6, 1, Color(255, 255, 255, 64));
    int tw = font->GetTextWidth(label);
    int tx = (tw < w - 16) ? (x + (w - tw) / 2) : (x + 10);
    font->DrawTextClipped(scene, tx, y + (h - font->pixelHeight) / 2 - 1, w - 20, label, Color(255, 255, 255, 255));
}

void UiRenderer_FormatSizeCompact(uint64_t bytes, char* out, size_t outSize) {
    if (bytes == 0) snprintf(out, outSize, "-");
    else if (bytes < 1024ULL * 1024) snprintf(out, outSize, "%.1f %s", (float)bytes / 1024.0f, Loc(STR_UNIT_KB));
    else if (bytes < 1024ULL * 1024 * 1024) snprintf(out, outSize, "%.1f %s", (float)bytes / (1024.0f * 1024.0f), Loc(STR_UNIT_MB));
    else snprintf(out, outSize, "%.2f %s", (float)bytes / (1024.0f * 1024.0f * 1024.0f), Loc(STR_UNIT_GB));
}

// Pre-bake 1920x1080 STORM PRISM background per active theme+accent ONCE (~1.5ms memcpy per frame)
uint32_t* UiRenderer_BuildPrebakedBackground(PNG* bgPng, const UiTheme* theme) {
    const int total = FRAME_WIDTH * FRAME_HEIGHT;
    uint32_t* buf = (uint32_t*)malloc((size_t)total * sizeof(uint32_t));
    if (!buf) return NULL;

    UiTheme fallbackTheme = UiRenderer_GetDefaultTheme();
    const UiTheme* th = theme ? theme : &fallbackTheme;

    if (bgPng && bgPng->data && bgPng->width > 0 && bgPng->height > 0) {
        // Light themes use a strong translucent frosted veil (215/255) so #000000 text stays crystal clear
        const uint32_t veilA = th->isLight ? 215u : 185u;
        const uint32_t imgA = 255u - veilA;
        for (int y = 0; y < FRAME_HEIGHT; y++) {
            int sy = (y * bgPng->height) / FRAME_HEIGHT;
            for (int x = 0; x < FRAME_WIDTH; x++) {
                int sx = (x * bgPng->width) / FRAME_WIDTH;
                uint32_t p = bgPng->data[sy * bgPng->width + sx];
                uint32_t r = p & 0xFFu;
                uint32_t g = (p >> 8) & 0xFFu;
                uint32_t b = (p >> 16) & 0xFFu;
                r = (r * imgA + th->bg.r * veilA) / 255u;
                g = (g * imgA + th->bg.g * veilA) / 255u;
                b = (b * imgA + th->bg.b * veilA) / 255u;
                buf[y * FRAME_WIDTH + x] = 0x80000000u | (r << 16) | (g << 8) | b;
            }
        }
    } else {
        for (int y = 0; y < FRAME_HEIGHT; y++) {
            uint32_t r = (uint32_t)th->bg.r + (uint32_t)(((int)th->header.r - (int)th->bg.r) * y / FRAME_HEIGHT);
            uint32_t g = (uint32_t)th->bg.g + (uint32_t)(((int)th->header.g - (int)th->bg.g) * y / FRAME_HEIGHT);
            uint32_t b = (uint32_t)th->bg.b + (uint32_t)(((int)th->header.b - (int)th->bg.b) * y / FRAME_HEIGHT);
            uint32_t col = 0x80000000u | (r << 16) | (g << 8) | b;
            uint32_t* row = buf + y * FRAME_WIDTH;
            for (int x = 0; x < FRAME_WIDTH; x++) row[x] = col;
        }
    }

    // Authentic STORM CITY subtle 28px architectural blueprint grid
    if (th->themeIndex == 12) {
        for (int y = 0; y < FRAME_HEIGHT; y++) {
            bool hy = (y % 28 == 0);
            uint32_t* row = buf + y * FRAME_WIDTH;
            for (int x = 0; x < FRAME_WIDTH; x++) {
                if (hy || (x % 28 == 0)) {
                    uint32_t p = row[x];
                    uint32_t dr = (p >> 16) & 0xFFu;
                    uint32_t dg = (p >> 8) & 0xFFu;
                    uint32_t db = p & 0xFFu;
                    dr = (dr * 238u + 15u * 17u) / 255u;
                    dg = (dg * 238u + 23u * 17u) / 255u;
                    db = (db * 238u + 42u * 17u) / 255u;
                    row[x] = 0x80000000u | (dr << 16) | (dg << 8) | db;
                }
            }
        }
    }

    // Dual soft radial studio glow (accent RGB top-left + cyan RGB mid-right) + 22x22 px optical dot-field on ALL 13 themes
    const int cx1 = 260, cy1 = 160, r1Sq = 680 * 680;
    const int cx2 = 1640, cy2 = 540, r2Sq = 720 * 720;
    const uint32_t peak1 = th->isLight ? 30u : 44u;
    const uint32_t peak2 = th->isLight ? 24u : 36u;
    const uint32_t dotR = th->isLight ? 15u : 255u;
    const uint32_t dotG = th->isLight ? 23u : 255u;
    const uint32_t dotB = th->isLight ? 42u : 255u;
    const uint32_t dotA = th->isLight ? 22u : 14u;
    const uint32_t dotInv = 255u - dotA;

    for (int y = 0; y < FRAME_HEIGHT; y++) {
        int dy1 = y - cy1;
        int dy2 = y - cy2;
        int dy1Sq = dy1 * dy1;
        int dy2Sq = dy2 * dy2;
        bool dotY = ((y % 22) == 11);
        uint32_t* row = buf + y * FRAME_WIDTH;
        for (int x = 0; x < FRAME_WIDTH; x++) {
            uint32_t p = row[x];
            uint32_t pr = (p >> 16) & 0xFFu;
            uint32_t pg = (p >> 8) & 0xFFu;
            uint32_t pb = p & 0xFFu;

            int dx1 = x - cx1;
            int d1Sq = dx1 * dx1 + dy1Sq;
            if (d1Sq < r1Sq) {
                uint32_t f = (uint32_t)(r1Sq - d1Sq) * 255u / (uint32_t)r1Sq;
                uint32_t a1 = (f * f * peak1) / (255u * 255u);
                if (a1 > 0) {
                    uint32_t inv1 = 255u - a1;
                    pr = (pr * inv1 + th->accent.r * a1 + 127u) / 255u;
                    pg = (pg * inv1 + th->accent.g * a1 + 127u) / 255u;
                    pb = (pb * inv1 + th->accent.b * a1 + 127u) / 255u;
                }
            }

            int dx2 = x - cx2;
            int d2Sq = dx2 * dx2 + dy2Sq;
            if (d2Sq < r2Sq) {
                uint32_t f = (uint32_t)(r2Sq - d2Sq) * 255u / (uint32_t)r2Sq;
                uint32_t a2 = (f * f * peak2) / (255u * 255u);
                if (a2 > 0) {
                    uint32_t inv2 = 255u - a2;
                    pr = (pr * inv2 + th->cyan.r * a2 + 127u) / 255u;
                    pg = (pg * inv2 + th->cyan.g * a2 + 127u) / 255u;
                    pb = (pb * inv2 + th->cyan.b * a2 + 127u) / 255u;
                }
            }

            if (dotY && ((x % 22) == 11)) {
                pr = (pr * dotInv + dotR * dotA + 127u) / 255u;
                pg = (pg * dotInv + dotG * dotA + 127u) / 255u;
                pb = (pb * dotInv + dotB * dotA + 127u) / 255u;
            }

            row[x] = 0x80000000u | (pr << 16) | (pg << 8) | pb;
        }
    }
    return buf;
}

struct TableLayout {
    int tableX;
    int tableY;
    int tableW;
    int hdrH;
    int rowH;
    int rowGap;
    int xID;
    int xCAT;
    int xICON;
    int xTITLE;
    int xTITLEID;
    int xSIZE;
    int xSTATUS;
    int xPROG;
};

static TableLayout MakeTableLayout() {
    TableLayout l;
    l.tableX = 48;
    l.tableY = 222;
    l.tableW = 1824;
    l.hdrH = 38;
    l.rowH = 90;
    l.rowGap = 6;
    l.xID = l.tableX + 12;
    l.xCAT = l.tableX + 114;
    l.xICON = l.tableX + 216;
    l.xTITLE = l.tableX + 320;
    l.xTITLEID = l.tableX + 1094;
    l.xSIZE = l.tableX + 1292;
    l.xSTATUS = l.tableX + 1456;
    l.xPROG = l.tableX + 1676;
    return l;
}

static void DrawCenteredColHeader(Scene2D* scene, Font* font, int x0, int x1, int y, int h, const char* label, const UiTheme* th) {
    int colW = x1 - x0;
    if (colW <= 8) return;
    int tw = font->GetTextWidth(label);
    int tx = (tw < colW - 8) ? (x0 + (colW - tw) / 2) : (x0 + 4);
    font->DrawTextClipped(scene, tx, y + (h - font->pixelHeight) / 2 - 1, colW - 8, label, th->text);
}

static void DrawCenteredInCell(Scene2D* scene, Font* font, int x0, int x1, int y, const char* text, Color color) {
    if (!scene || !font || !text) return;
    int colW = x1 - x0;
    if (colW <= 8) return;
    int tw = font->GetTextWidth(text);
    int tx = (tw < colW - 8) ? (x0 + (colW - tw) / 2) : (x0 + 4);
    font->DrawTextClipped(scene, tx, y, colW - 8, text, color);
}

static void FormatSpeedAndEta(uint32_t speedBps, int32_t etaSec, char* out, size_t outSize) {
    if (speedBps == 0) {
        snprintf(out, outSize, "-");
        return;
    }
    char spdBuf[32];
    if (speedBps < 1024u * 1024u) {
        snprintf(spdBuf, sizeof(spdBuf), "%.0f %s/s", (float)speedBps / 1024.0f, Loc(STR_UNIT_KB));
    } else {
        snprintf(spdBuf, sizeof(spdBuf), "%.1f %s/s", (float)speedBps / (1024.0f * 1024.0f), Loc(STR_UNIT_MB));
    }
    if (etaSec >= 0) {
        if (etaSec >= 3600) {
            int h = etaSec / 3600;
            int m = (etaSec % 3600) / 60;
            int s = etaSec % 60;
            snprintf(out, outSize, "%s  %d:%02d:%02d", spdBuf, h, m, s);
        } else {
            int m = etaSec / 60;
            int s = etaSec % 60;
            snprintf(out, outSize, "%s  %02d:%02d", spdBuf, m, s);
        }
    } else {
        snprintf(out, outSize, "%s", spdBuf);
    }
}

static void DrawHeader(Scene2D* scene, const UiFonts* fonts, const UiTheme* th, const UiRenderState* st) {
    // Frosted translucent STORM PRISM header bar (116px, a=224) + specular rim + 2px accent signature line
    scene->DrawRectangle(0, 0, FRAME_WIDTH, 116, Color(th->header.r, th->header.g, th->header.b, 224));
    scene->DrawRectangle(0, 0, FRAME_WIDTH, 1, th->isLight ? Color(255, 255, 255, 210) : Color(196, 181, 253, 64));
    scene->DrawRectangle(0, 113, FRAME_WIDTH, 1, th->isLight ? Color(255, 255, 255, 180) : Color(255, 255, 255, 36));
    scene->DrawRectangle(0, 114, FRAME_WIDTH, 1, th->border);
    scene->DrawRectangle(0, 115, FRAME_WIDTH, 2, th->accent);

    int titleMaxW = 368;
    fonts->header->DrawTextClipped(scene, 48, 20, titleMaxW, Loc(STR_APP_TITLE), th->text);
    // DEF-045: clean semver badge immediately right of title (no STORM PRISM badge in main header)
    int titleW = fonts->header->GetTextWidth(Loc(STR_APP_TITLE));
    if (titleW > titleMaxW) titleW = titleMaxW;
    int badgeX = 48 + titleW + 12;
    if (badgeX > 426) badgeX = 426;
    DrawJewelPill(scene, fonts->small, badgeX, 26, 68, 26, Color(51, 65, 85, 255), Color(30, 41, 59, 255), APP_VERSION);

    // Live localized APU / SoC Temperature Readout with colored indicator dot + WCAG contrast on light themes
    char cpuBuf[16], socBuf[16], tempLine[96];
    if (st->cpuTempC >= 0) snprintf(cpuBuf, sizeof(cpuBuf), "%dC", st->cpuTempC);
    else strcpy(cpuBuf, "-");
    if (st->socTempC >= 0) snprintf(socBuf, sizeof(socBuf), "%dC", st->socTempC);
    else strcpy(socBuf, "-");
    snprintf(tempLine, sizeof(tempLine), "%s: %s / SoC: %s", Loc(STR_APU_TEMP), cpuBuf, socBuf);
    int maxTemp = (st->cpuTempC > st->socTempC) ? st->cpuTempC : st->socTempC;
    Color tempCol = (maxTemp < 0) ? th->icoCyan : ((maxTemp < 75) ? th->success : ((maxTemp <= 80) ? th->amber : th->error));
    scene->DrawRoundedRect(640, 34, 10, 10, 5, tempCol);
    fonts->bold->DrawTextClipped(scene, 658, 28, 412, tempLine, th->isLight ? th->text : tempCol);

    const SystemModelInfo* sysInfo = SystemInfo_Get();
    char sysLine[192];
    snprintf(sysLine, sizeof(sysLine), "%s  |  %s %s  |  %s %s  |  %s",
             sysInfo->modelName, Loc(STR_FW_SHORT), sysInfo->firmwareStr,
             sysInfo->henName, sysInfo->henVersion, Loc(STR_DISCOVERY));
    fonts->small->DrawTextClipped(scene, 48, 76, 574, sysLine, th->text);

    char langThemeLine[128];
    snprintf(langThemeLine, sizeof(langThemeLine), "\xE2\x96\xB3 [%s] %s  |  %s",
             Localization_GetLanguageCode(), Loc(STR_LANG_NAME), th->name);
    scene->DrawRoundedRect(640, 80, 10, 10, 5, th->icoCyan);
    fonts->small->DrawTextClipped(scene, 658, 76, 412, langThemeLine, th->isLight ? th->text : th->icoCyan);

    // Compact IP/ports + header status pills: [Online :12813] + [Queue: N | Host: <ip>]
    char ipPortsLine[96];
    snprintf(ipPortsLine, sizeof(ipPortsLine), "%s : %d/%d/%d",
             st->ipAddr ? st->ipAddr : "0.0.0.0", st->primaryPort, WebServer_GetRpiPort(), WebServer_GetPkgFlowPort());
    fonts->small->DrawTextClipped(scene, 1086, 28, 304, ipPortsLine, th->text);

    char netPill[64];
    if (st->daemonAttached) {
        snprintf(netPill, sizeof(netPill), "%s :%d", Loc(STR_ONLINE), st->primaryPort);
    } else {
        snprintf(netPill, sizeof(netPill), "%s :%d",
                 st->serverRunning ? Loc(STR_ONLINE) : Loc(STR_OFFLINE), st->primaryPort);
    }
    bool netGreen = st->daemonAttached || st->serverRunning;
    DrawJewelPill(scene, fonts->small, 1396, 20, 188, 34,
                  netGreen ? Color(4, 120, 87, 255) : Color(220, 38, 38, 255),
                  netGreen ? Color(6, 95, 70, 255) : Color(185, 28, 28, 255),
                  netPill);

    const char* senderIp = (st->lastSenderIp && st->lastSenderIp[0]) ? st->lastSenderIp : "-";
    char bgftPill[64];
    snprintf(bgftPill, sizeof(bgftPill), "%s: %d | %s", Loc(STR_TAB_QUEUE), st->activeBgftCount, senderIp);
    Color bgTop = (st->activeBgftCount > 0) ? Color(14, 116, 144, 255)
        : ((senderIp[0] != '-') ? Color(79, 70, 229, 255) : Color(71, 85, 105, 255));
    Color bgBot = (st->activeBgftCount > 0) ? Color(21, 94, 117, 255)
        : ((senderIp[0] != '-') ? Color(67, 56, 202, 255) : Color(51, 65, 85, 255));
    DrawJewelPill(scene, fonts->small, 1594, 20, 278, 34, bgTop, bgBot, bgftPill);

    // Multi-volume storage badge with localized Internal/External labels
    char volBadge[180] = {0};
    int vbPos = 0;
    for (int v = 0; v < st->volumeCount && vbPos + 44 < (int)sizeof(volBadge); v++) {
        const char* label = NULL;
        if (strcmp(st->volumes[v].id, "user") == 0) label = Loc(STR_VOL_INT);
        else if (strcmp(st->volumes[v].id, "ext0") == 0) label = Loc(STR_VOL_EXT);
        else if (strcmp(st->volumes[v].id, "usb0") == 0) label = "USB0";
        else if (strcmp(st->volumes[v].id, "usb1") == 0) label = "USB1";
        else continue;
        Storm_AppendSnprintf(volBadge, sizeof(volBadge), &vbPos,
                             "%s%s %.0f %s", vbPos > 0 ? "  |  " : "", label, st->volumes[v].freeGB, Loc(STR_UNIT_GB));
    }
    if (volBadge[0] == '\0') snprintf(volBadge, sizeof(volBadge), "%s: -", Loc(STR_STORAGE));
    bool lowSpace = (st->userStorage && st->userStorage->isLowSpace);
    scene->DrawRoundedRect(1086, 80, 10, 10, 5, lowSpace ? th->error : th->icoEmerald);
    fonts->small->DrawTextClipped(scene, 1104, 76, 492, volBadge,
                                  (lowSpace && !th->isLight) ? th->error : th->text);

    // Rounded storage gauge bar (Law 72)
    int barX = 1610, barY = 78, barW = 200, barH = 14;
    scene->DrawRoundedRect(barX, barY, barW, barH, 6, th->track);
    scene->DrawRoundedOutline(barX, barY, barW, barH, 6, 1, th->border);
    bool userAvail = (st->userStorage && st->userStorage->available);
    int fillW = userAvail ? ((barW - 4) * (100 - st->userStorage->percentUsed)) / 100 : 0;
    if (fillW < 0) fillW = 0;
    if (fillW > barW - 4) fillW = barW - 4;
    if (fillW > 2) {
        scene->DrawRoundedRect(barX + 2, barY + 2, fillW, barH - 4, 4,
                               lowSpace ? th->error : th->success);
    }

    char pctStr[16];
    snprintf(pctStr, sizeof(pctStr), "%d%%", userAvail ? (100 - st->userStorage->percentUsed) : 0);
    fonts->bold->DrawText(scene, barX + barW + 10, 72, pctStr, th->text);
}

// STORM PRISM sculpted_toy_hd: Unboxed volumetric 22x22 tab icons (0=Queue, 1=USB, 2=Catalog)
static void DrawMonolithStudio3DIcon(Scene2D* scene, int x, int y, int sz, int iconKind, const UiTheme* th) {
    if (!scene || !th || sz < 16) return;
    Color shCol = Color(2, 6, 23, th->isLight ? 52 : 110);
    Color specCol = Color(255, 255, 255, th->isLight ? 210 : 128);

    if (iconKind == 0) {
        // Queue: 3 unboxed sculpted 3D progress bars (cyan, sky, emerald) with drop shadow + top sheen
        int bw = sz - 4;
        int bx = x + 2;
        scene->DrawRoundedRect(bx, y + 4, bw, 4, 2, shCol);
        scene->DrawRoundedRect(bx, y + 3, bw, 4, 2, th->icoCyan);
        scene->DrawRectangle(bx + 2, y + 3, bw - 4, 1, specCol);

        scene->DrawRoundedRect(bx, y + 10, bw, 4, 2, shCol);
        scene->DrawRoundedRect(bx, y + 9, bw, 4, 2, th->icoSky);
        scene->DrawRectangle(bx + 2, y + 9, bw - 4, 1, specCol);

        scene->DrawRoundedRect(bx, y + 16, bw, 4, 2, shCol);
        scene->DrawRoundedRect(bx, y + 15, bw, 4, 2, th->icoEmerald);
        scene->DrawRectangle(bx + 2, y + 15, bw - 4, 1, specCol);
    } else if (iconKind == 1) {
        // USB: unboxed 3D metallic amber connector + dual pins + sculpted orange body + emerald LED
        scene->DrawRoundedRect(x + 5, y + 3, sz - 10, 7, 1, shCol);
        scene->DrawRoundedRect(x + 5, y + 2, sz - 10, 7, 1, th->icoAmber);
        scene->DrawRectangle(x + 6, y + 2, sz - 12, 1, specCol);
        scene->DrawRectangle(x + 7, y + 4, 2, 3, Color(15, 23, 42, 225));
        scene->DrawRectangle(x + sz - 9, y + 4, 2, 3, Color(15, 23, 42, 225));
        scene->DrawRoundedRect(x + 3, y + 10, sz - 6, sz - 11, 3, shCol);
        scene->DrawRoundedRect(x + 3, y + 9, sz - 6, sz - 11, 3, th->icoOrange);
        scene->DrawRectangle(x + 5, y + 9, sz - 10, 1, specCol);
        scene->DrawRoundedRect(x + (sz - 6) / 2, y + 13, 6, 3, 1, th->icoEmerald);
    } else {
        // Catalog: unboxed symmetric 2x2 sculpted volumetric 3D tiles (2+8+2+8+2 = 22)
        int tile = (sz - 6) / 2;
        if (tile < 6) tile = 6;
        int x1 = x + 2;
        int x2 = x + sz - 2 - tile;
        int y1 = y + 2;
        int y2 = y + sz - 2 - tile;
        Color c[4] = { th->icoViolet, th->icoSky, th->icoCyan, th->icoEmerald };
        int px[4] = { x1, x2, x1, x2 };
        int py[4] = { y1, y1, y2, y2 };
        for (int i = 0; i < 4; i++) {
            scene->DrawRoundedRect(px[i], py[i] + 1, tile, tile, 2, shCol);
            scene->DrawRoundedRect(px[i], py[i], tile, tile, 2, c[i]);
            scene->DrawRectangle(px[i] + 2, py[i], tile - 4, 1, specCol);
        }
    }
}

static void DrawTabBar(Scene2D* scene, const UiFonts* fonts, const UiTheme* th, const UiRenderState* st) {
    int tabY = 128, tabH = 44, tabW = 300, tabGap = 14;
    const char* tabLabels[3] = { Loc(STR_TAB_QUEUE), Loc(STR_TAB_USB), Loc(STR_TAB_CATALOG) };
    int tabCounts[3] = { st->taskCount, st->usbCount, st->catalogCount };
    for (int t = 0; t < 3; t++) {
        int tx = 48 + t * (tabW + tabGap);
        bool active = (t == st->activeTab);
        DrawMonolithPanel(scene, tx, tabY, tabW, tabH, 6, active ? th->rowSel : th->rowBg, active, th);
        // STORM PRISM sculpted_toy_hd unboxed volumetric icon per tab (>=6px gap before label)
        DrawMonolithStudio3DIcon(scene, tx + 12, tabY + (tabH - 22) / 2, 22, t, th);
        char tl[96];
        snprintf(tl, sizeof(tl), "%s (%d)", tabLabels[t], tabCounts[t]);
        fonts->bold->DrawTextClipped(scene, tx + 42, tabY + 10, tabW - 54, tl, th->text);
    }
    // Deduplicated: no redundant "L2 / R2" badge next to tabs (shown once in bottom hint bar)
}

struct IconFailState {
    uint64_t nextRetryUs;
    int attempts;
    std::string path;
};
static std::unordered_map<int, IconFailState> s_iconFailBackoff;

void UiRenderer_PruneIconFailCache(const InstallTask* tasks, int taskCount) {
    for (auto it = s_iconFailBackoff.begin(); it != s_iconFailBackoff.end(); ) {
        bool exists = false;
        for (int k = 0; k < taskCount; k++) {
            if (tasks[k].taskId == it->first && it->second.path == tasks[k].iconPath) {
                exists = true;
                break;
            }
        }
        if (!exists) it = s_iconFailBackoff.erase(it);
        else ++it;
    }
}

static void DrawQueueTab(
    Scene2D* scene,
    const UiFonts* fonts,
    const UiTheme* th,
    const UiRenderState* st,
    const TableLayout& l,
    std::map<int, PNG*>& iconCache)
{
    uint64_t totalDoneBytes = 0, totalQueueBytes = 0;
    int doneCount = 0, queueCount = 0;
    for (int i = 0; i < st->taskCount; i++) {
        if (strstr(st->tasks[i].status, "Completed") || strstr(st->tasks[i].status, "Installed")) {
            doneCount++;
            totalDoneBytes += st->tasks[i].totalSize;
        } else {
            queueCount++;
            totalQueueBytes += st->tasks[i].totalSize;
        }
    }
    char qLine[96];
    snprintf(qLine, sizeof(qLine), "%s: %d  |  %.2f %s",
             Loc(STR_PENDING), queueCount,
             (float)totalQueueBytes / (1024.0f * 1024.0f * 1024.0f), Loc(STR_UNIT_GB));
    scene->DrawRoundedRect(l.xID, l.tableY - 30, 10, 10, 5, th->icoCyan);
    fonts->bold->DrawText(scene, l.xID + 18, l.tableY - 36, qLine, th->isLight ? th->text : th->icoCyan);

    char dLine[96];
    snprintf(dLine, sizeof(dLine), "%s: %d  |  %.2f %s",
             Loc(STR_COMPLETED), doneCount,
             (float)totalDoneBytes / (1024.0f * 1024.0f * 1024.0f), Loc(STR_UNIT_GB));
    scene->DrawRoundedRect(l.xSIZE, l.tableY - 30, 10, 10, 5, th->success);
    fonts->bold->DrawText(scene, l.xSIZE + 18, l.tableY - 36, dLine, th->isLight ? th->text : th->success);

    // Table Header Bar: bold centered Sentence-case column labels + crisp vertical gridlines
    DrawMonolithPanel(scene, l.tableX, l.tableY, l.tableW, l.hdrH, 6, th->header, false, th);
    int cols[9] = { l.tableX, l.xCAT - 6, l.xICON - 6, l.xTITLE - 8, l.xTITLEID - 8, l.xSIZE - 8, l.xSTATUS - 8, l.xPROG - 8, l.tableX + l.tableW };
    const char* hdrs[8] = {
        Loc(STR_COL_ID), Loc(STR_COL_CAT), Loc(STR_COL_ICON), Loc(STR_COL_TITLE),
        Loc(STR_COL_TITLE_ID), Loc(STR_COL_SIZE), Loc(STR_COL_STATUS), Loc(STR_COL_PROGRESS)
    };
    for (int c = 0; c < 8; c++) {
        DrawCenteredColHeader(scene, fonts->bold, cols[c], cols[c + 1], l.tableY, l.hdrH, hdrs[c], th);
        if (c > 0) scene->DrawRectangle(cols[c], l.tableY + 2, 1, l.hdrH - 4, th->gridV);
    }

    if (st->taskCount == 0) {
        DrawMonolithPanel(scene, l.tableX, l.tableY + l.hdrH + 8, l.tableW, 120, 8, th->rowBg, false, th);
        fonts->bold->DrawText(scene, l.tableX + 60, l.tableY + l.hdrH + 56, Loc(STR_WAITING_PACKAGES), th->text);
    }

    for (int i = st->scrollOffsets[0]; i < st->taskCount && i < st->scrollOffsets[0] + st->rowsPerPage; i++) {
        int vis = i - st->scrollOffsets[0];
        int rowY = l.tableY + l.hdrH + 6 + vis * (l.rowH + l.rowGap);
        bool sel = (i == st->selectedRows[0]);
        DrawMonolithPanel(scene, l.tableX, rowY, l.tableW, l.rowH, 6, sel ? th->rowSel : th->rowBg, sel, th);

        // Law 72 vertical cell dividers (bottom bevel preserved intact without redundant gridH overwrite)
        for (int c = 1; c < 8; c++) {
            scene->DrawRectangle(cols[c], rowY + 4, 1, l.rowH - 16, th->gridV);
        }

        // Negative-cache corrupt/missing icons with backoff, pruned by UiRenderer_PruneIconFailCache & capped at 256
        int tid = st->tasks[i].taskId;
        auto icIt = iconCache.find(tid);
        if (icIt == iconCache.end() && strlen(st->tasks[i].iconPath) > 0) {
            uint64_t nowUs = sceKernelGetProcessTime();
            auto fit = s_iconFailBackoff.find(tid);
            if (fit != s_iconFailBackoff.end() && fit->second.path != st->tasks[i].iconPath) {
                s_iconFailBackoff.erase(fit);
                fit = s_iconFailBackoff.end();
            }
            bool canTry = (fit == s_iconFailBackoff.end()) || (fit->second.attempts < 5 && nowUs >= fit->second.nextRetryUs);
            if (canTry) {
                PNG* loaded = new PNG(st->tasks[i].iconPath);
                if (loaded && loaded->data) {
                    iconCache[tid] = loaded;
                    s_iconFailBackoff.erase(tid);
                    icIt = iconCache.find(tid);
                } else {
                    if (loaded) delete loaded;
                    if (s_iconFailBackoff.size() >= 256 && fit == s_iconFailBackoff.end()) {
                        s_iconFailBackoff.erase(s_iconFailBackoff.begin());
                    }
                    int nextAtt = (fit == s_iconFailBackoff.end()) ? 1 : (fit->second.attempts + 1);
                    uint64_t backoffUs = 5000000ULL * (uint64_t)(1 << (nextAtt - 1));
                    s_iconFailBackoff[tid] = { nowUs + backoffUs, nextAtt, std::string(st->tasks[i].iconPath) };
                }
            }
        }
        PNG* ic = (icIt != iconCache.end()) ? icIt->second : NULL;
        int iconX = cols[2] + (cols[3] - cols[2] - 72) / 2;
        if (ic) ic->Draw(scene, iconX, rowY + 4, 72, 72);
        else DrawMonolithPanel(scene, iconX, rowY + 4, 72, 72, 6, th->track, false, th);

        char idStr[16];
        snprintf(idStr, sizeof(idStr), "#%d", tid);
        char szStr[32];
        UiRenderer_FormatSizeCompact(st->tasks[i].totalSize, szStr, sizeof(szStr));
        char progStr[16];
        snprintf(progStr, sizeof(progStr), "%d%%", (int)(st->tasks[i].progress * 100.0f));
        char spdEtaStr[48];
        FormatSpeedAndEta(st->tasks[i].speedBytesPerSec, st->tasks[i].etaSeconds, spdEtaStr, sizeof(spdEtaStr));

        const char* stTxt = st->tasks[i].status;
        Color stCol = th->text;
        Color pillTop(71, 85, 105, 255), pillBot(51, 65, 85, 255);
        char errPillBuf[32];
        if (strstr(st->tasks[i].status, "Downloading")) {
            stTxt = Loc(STR_DOWNLOADING); stCol = th->icoCyan;
            pillTop = Color(14, 116, 144, 255); pillBot = Color(21, 94, 117, 255);
        } else if (strstr(st->tasks[i].status, "Installing")) {
            stTxt = Loc(STR_INSTALLING); stCol = th->accent;
            pillTop = th->accentBtnTop; pillBot = th->accentBtnBot;
        } else if (strstr(st->tasks[i].status, "Paused")) {
            stTxt = Loc(STR_PAUSED); stCol = th->amber;
            pillTop = Color(180, 83, 9, 255); pillBot = Color(146, 64, 14, 255);
        } else if (strstr(st->tasks[i].status, "Stopped")) {
            stTxt = Loc(STR_STOPPED); stCol = th->error;
            pillTop = Color(220, 38, 38, 255); pillBot = Color(185, 28, 28, 255);
        } else if (strstr(st->tasks[i].status, "Completed") || strstr(st->tasks[i].status, "Installed")) {
            stTxt = Loc(STR_COMPLETED); stCol = th->success;
            pillTop = Color(4, 120, 87, 255); pillBot = Color(6, 95, 70, 255);
        } else if (strstr(st->tasks[i].status, "Err") || strstr(st->tasks[i].status, "Error")) {
            if (st->tasks[i].errorCode != 0) {
                snprintf(errPillBuf, sizeof(errPillBuf), "0x%08X", (unsigned int)st->tasks[i].errorCode);
                stTxt = errPillBuf;
            } else {
                stTxt = Loc(STR_ERROR);
            }
            stCol = th->error;
            pillTop = Color(220, 38, 38, 255); pillBot = Color(185, 28, 28, 255);
        } else if (strstr(st->tasks[i].status, "Preparing")) {
            stTxt = Loc(STR_PREPARING); stCol = th->icoIndigo;
            pillTop = Color(79, 70, 229, 255); pillBot = Color(67, 56, 202, 255);
        } else if (strstr(st->tasks[i].status, "Pending")) {
            stTxt = Loc(STR_PENDING); stCol = th->text;
            pillTop = Color(71, 85, 105, 255); pillBot = Color(51, 65, 85, 255);
        }

        char cleanTitle[128];
        Storm_SanitizeTitleCopy(st->tasks[i].title, cleanTitle, sizeof(cleanTitle));
        int textY = rowY + 26;
        DrawCenteredInCell(scene, fonts->regular, cols[0], cols[1], textY, idStr, th->text);
        DrawCenteredInCell(scene, fonts->regular, cols[1], cols[2], textY, LocCategory(st->tasks[i].category), th->isLight ? th->text : th->icoCyan);
        fonts->regular->DrawTextClipped(scene, l.xTITLE, textY, cols[4] - l.xTITLE - 10, cleanTitle, th->text);
        DrawCenteredInCell(scene, fonts->regular, cols[4], cols[5], textY, st->tasks[i].titleId, th->text);
        DrawCenteredInCell(scene, fonts->regular, cols[5], cols[6], textY, szStr, th->text);
        int pillX = cols[6] + 10;
        int pillW = (cols[7] - cols[6]) - 20;
        DrawJewelPill(scene, fonts->small, pillX, rowY + 20, pillW, 36, pillTop, pillBot, stTxt);
        DrawCenteredInCell(scene, fonts->bold, cols[7], cols[8], rowY + 14, progStr, th->isLight ? th->text : stCol);
        DrawCenteredInCell(scene, fonts->small, cols[7], cols[8], rowY + 42, spdEtaStr, th->text);

        // Crisp 8px framed progress bar
        int pBarX = l.tableX + 12;
        int pBarY = rowY + l.rowH - 12;
        int pBarW = l.tableW - 24;
        int pFill = (int)((pBarW - 2) * st->tasks[i].progress);
        scene->DrawRoundedRect(pBarX, pBarY, pBarW, 8, 4, th->track);
        scene->DrawRoundedOutline(pBarX, pBarY, pBarW, 8, 4, 1, th->border);
        if (pFill > 2) scene->DrawRoundedRect(pBarX + 1, pBarY + 1, pFill, 6, 3, stCol);
    }
}

static void DrawUsbTab(Scene2D* scene, const UiFonts* fonts, const UiTheme* th, const UiRenderState* st, const TableLayout& l) {
    scene->DrawRoundedRect(l.xID, l.tableY - 30, 10, 10, 5, th->icoCyan);
    fonts->bold->DrawText(scene, l.xID + 18, l.tableY - 36, st->usbScanning ? Loc(STR_SCANNING_USB) : "/mnt/usb0  |  /mnt/usb1", th->isLight ? th->text : th->icoCyan);

    DrawMonolithPanel(scene, l.tableX, l.tableY, l.tableW, l.hdrH, 6, th->header, false, th);
    int cols[6] = { l.tableX, l.xCAT - 6, l.xTITLE - 8, l.xSIZE - 8, l.xSTATUS - 8, l.tableX + l.tableW };
    const char* hdrs[5] = {
        Loc(STR_COL_ID), Loc(STR_COL_CAT), Loc(STR_COL_TITLE), Loc(STR_COL_SIZE), Loc(STR_COL_STATUS)
    };
    for (int c = 0; c < 5; c++) {
        DrawCenteredColHeader(scene, fonts->bold, cols[c], cols[c + 1], l.tableY, l.hdrH, hdrs[c], th);
        if (c > 0) scene->DrawRectangle(cols[c], l.tableY + 2, 1, l.hdrH - 4, th->gridV);
    }

    if (st->usbCount == 0) {
        DrawMonolithPanel(scene, l.tableX, l.tableY + l.hdrH + 8, l.tableW, 120, 8, th->rowBg, false, th);
        fonts->bold->DrawText(scene, l.tableX + 60, l.tableY + l.hdrH + 56,
                              st->usbScanning ? Loc(STR_SCANNING_USB) : Loc(STR_NO_USB_PKGS), th->text);
    }

    for (int i = st->scrollOffsets[1]; i < st->usbCount && i < st->scrollOffsets[1] + st->rowsPerPage; i++) {
        int vis = i - st->scrollOffsets[1];
        int rowY = l.tableY + l.hdrH + 6 + vis * (l.rowH + l.rowGap);
        bool sel = (i == st->selectedRows[1]);
        DrawMonolithPanel(scene, l.tableX, rowY, l.tableW, l.rowH, 6, sel ? th->rowSel : th->rowBg, sel, th);

        for (int c = 1; c < 5; c++) {
            scene->DrawRectangle(cols[c], rowY + 4, 1, l.rowH - 8, th->gridV);
        }

        char idStr[16];
        snprintf(idStr, sizeof(idStr), "#%d", i + 1);
        char szStr[32];
        UiRenderer_FormatSizeCompact(st->usbPkgs[i].size, szStr, sizeof(szStr));
        const char* drive = strstr(st->usbPkgs[i].path, "usb1") ? "USB1" : "USB0";
        char cleanName[128];
        Storm_SanitizeTitleCopy(st->usbPkgs[i].name, cleanName, sizeof(cleanName));

        int textY = rowY + 32;
        DrawCenteredInCell(scene, fonts->regular, cols[0], cols[1], textY, idStr, th->text);
        DrawCenteredInCell(scene, fonts->regular, cols[1], cols[2], textY, drive, th->isLight ? th->text : th->icoAmber);
        fonts->regular->DrawTextClipped(scene, l.xTITLE, textY, cols[3] - l.xTITLE - 10, cleanName, th->text);
        DrawCenteredInCell(scene, fonts->regular, cols[3], cols[4], textY, szStr, th->text);
        int pillX = cols[4] + 12;
        int pillW = (cols[5] - cols[4]) - 24;
        if (sel) {
            DrawJewelPill(scene, fonts->small, pillX, rowY + 25, pillW, 38,
                          Color(4, 120, 87, 255), Color(6, 95, 70, 255), Loc(STR_ACTION_INSTALL));
        } else {
            DrawCenteredInCell(scene, fonts->bold, cols[4], cols[5], textY, Loc(STR_STATUS_LOCAL_PKG), th->text);
        }
    }
}

static void DrawCatalogTab(Scene2D* scene, const UiFonts* fonts, const UiTheme* th, const UiRenderState* st, const TableLayout& l) {
    char headInfo[192];
    if (st->catFetching) snprintf(headInfo, sizeof(headInfo), "%s", Loc(STR_LOADING_CATALOG));
    else if (st->catStatus && st->catStatus[0]) snprintf(headInfo, sizeof(headInfo), "SENDER: %s", st->catStatus);
    else snprintf(headInfo, sizeof(headInfo), "%s", Loc(STR_CONNECT_SENDER));
    Color headDot = st->catConnected ? th->icoCyan : th->amber;
    scene->DrawRoundedRect(l.xID, l.tableY - 30, 10, 10, 5, headDot);
    fonts->bold->DrawTextClipped(scene, l.xID + 18, l.tableY - 36, l.tableW - 50, headInfo, th->isLight ? th->text : headDot);

    DrawMonolithPanel(scene, l.tableX, l.tableY, l.tableW, l.hdrH, 6, th->header, false, th);
    int cols[7] = { l.tableX, l.xCAT - 6, l.xTITLE - 8, l.xTITLEID - 8, l.xSIZE - 8, l.xSTATUS - 8, l.tableX + l.tableW };
    const char* hdrs[6] = {
        Loc(STR_COL_ID), Loc(STR_COL_CAT), Loc(STR_COL_TITLE), Loc(STR_COL_TITLE_ID), Loc(STR_COL_SIZE), Loc(STR_COL_STATUS)
    };
    for (int c = 0; c < 6; c++) {
        DrawCenteredColHeader(scene, fonts->bold, cols[c], cols[c + 1], l.tableY, l.hdrH, hdrs[c], th);
        if (c > 0) scene->DrawRectangle(cols[c], l.tableY + 2, 1, l.hdrH - 4, th->gridV);
    }

    if (st->catalogCount == 0) {
        DrawMonolithPanel(scene, l.tableX, l.tableY + l.hdrH + 8, l.tableW, 120, 8, th->rowBg, false, th);
        fonts->bold->DrawText(scene, l.tableX + 60, l.tableY + l.hdrH + 56,
                              st->catConnected ? (st->catFetching ? Loc(STR_LOADING) : Loc(STR_WAITING_PACKAGES)) : Loc(STR_CONNECT_SENDER),
                              th->text);
    }

    for (int i = st->scrollOffsets[2]; i < st->catalogCount && i < st->scrollOffsets[2] + st->rowsPerPage; i++) {
        int vis = i - st->scrollOffsets[2];
        int rowY = l.tableY + l.hdrH + 6 + vis * (l.rowH + l.rowGap);
        bool sel = (i == st->selectedRows[2]);
        DrawMonolithPanel(scene, l.tableX, rowY, l.tableW, l.rowH, 6, sel ? th->rowSel : th->rowBg, sel, th);

        for (int c = 1; c < 6; c++) {
            scene->DrawRectangle(cols[c], rowY + 4, 1, l.rowH - 8, th->gridV);
        }

        char idStr[16];
        snprintf(idStr, sizeof(idStr), "#%d", i + 1);
        char szStr[32];
        UiRenderer_FormatSizeCompact(st->catalogItems[i].size, szStr, sizeof(szStr));
        char cleanTitle[128];
        Storm_SanitizeTitleCopy(st->catalogItems[i].title, cleanTitle, sizeof(cleanTitle));

        int textY = rowY + 32;
        DrawCenteredInCell(scene, fonts->regular, cols[0], cols[1], textY, idStr, th->text);
        DrawCenteredInCell(scene, fonts->regular, cols[1], cols[2], textY, LocCategory(st->catalogItems[i].category), th->isLight ? th->text : th->icoViolet);
        fonts->regular->DrawTextClipped(scene, l.xTITLE, textY, cols[3] - l.xTITLE - 10, cleanTitle, th->text);
        DrawCenteredInCell(scene, fonts->regular, cols[3], cols[4], textY, st->catalogItems[i].titleId, th->text);
        DrawCenteredInCell(scene, fonts->regular, cols[4], cols[5], textY, szStr, th->text);
        int pillX = cols[5] + 12;
        int pillW = (cols[6] - cols[5]) - 24;
        if (sel) {
            DrawJewelPill(scene, fonts->small, pillX, rowY + 25, pillW, 38,
                          th->accentBtnTop, th->accentBtnBot, Loc(STR_ACTION_QUEUE));
        } else {
            DrawCenteredInCell(scene, fonts->bold, cols[5], cols[6], textY, Loc(STR_STATUS_REMOTE), th->text);
        }
    }
}

static void DrawOverlaysAndFooter(
    Scene2D* scene,
    const UiFonts* fonts,
    const UiTheme* th,
    const UiRenderState* st,
    std::map<int, PNG*>& iconCache)
{
    // Frosted translucent STORM PRISM footer bar (56px, a=224) + top specular highlight & border
    scene->DrawRectangle(0, FRAME_HEIGHT - 56, FRAME_WIDTH, 56, Color(th->header.r, th->header.g, th->header.b, 224));
    scene->DrawRectangle(0, FRAME_HEIGHT - 56, FRAME_WIDTH, 1, th->border);
    scene->DrawRectangle(0, FRAME_HEIGHT - 55, FRAME_WIDTH, 1, th->isLight ? Color(255, 255, 255, 160) : Color(196, 181, 253, 42));
    fonts->bold->DrawTextClipped(scene, 48, FRAME_HEIGHT - 38, FRAME_WIDTH - 96, Loc(STR_CONTROLS_HINT), th->text);

    if (st->showMenu) {
        scene->DrawRectangle(0, 0, FRAME_WIDTH, FRAME_HEIGHT, Color(0, 0, 0, 175));
        int mx = 640, my = 290, mw = 640, mh = 448;
        Color modalBg(th->header.r, th->header.g, th->header.b, 238);
        DrawMonolithPanel(scene, mx, my, mw, mh, 8, modalBg, true, th);
        scene->DrawRoundedRect(mx + 32, my + 30, 10, 10, 5, th->icoCyan);
        fonts->bold->DrawTextClipped(scene, mx + 50, my + 24, mw - 86, Loc(STR_MENU_MANAGE), th->isLight ? th->text : th->icoCyan);

        const char* opts[5] = {
            Loc(STR_MENU_PAUSE_RESUME),
            Loc(STR_MENU_STOP),
            Loc(STR_MENU_REMOVE),
            Loc(STR_MENU_CLEAR_FINISHED),
            Loc(STR_MENU_BACK)
        };
        for (int m = 0; m < st->menuCount && m < 5; m++) {
            int oy = my + 78 + m * 68;
            bool isSel = (st->menuOption == m);
            if (isSel) {
                DrawJewelPill(scene, fonts->bold, mx + 32, oy, mw - 64, 56, th->accentBtnTop, th->accentBtnBot, opts[m]);
            } else {
                DrawMonolithPanel(scene, mx + 32, oy, mw - 64, 56, 6, th->rowBg, false, th);
                fonts->regular->DrawTextClipped(scene, mx + 52, oy + 16, mw - 104, opts[m], th->text);
            }
        }
    }

    if (st->showFullscreenIcon && st->activeTab == 0 && st->selectedRows[0] >= 0 && st->selectedRows[0] < st->taskCount) {
        scene->DrawRectangle(0, 0, FRAME_WIDTH, FRAME_HEIGHT, Color(0, 0, 0, 215));
        int selTid = st->tasks[st->selectedRows[0]].taskId;
        auto icIt = iconCache.find(selTid);
        PNG* ic = (icIt != iconCache.end()) ? icIt->second : NULL;
        if (ic) ic->Draw(scene, (FRAME_WIDTH - 512) / 2, (FRAME_HEIGHT - 512) / 2 - 20, 512, 512);
        else fonts->bold->DrawText(scene, 820, 520, Loc(STR_NO_ICON), Color(255, 255, 255, 255));
        fonts->small->DrawText(scene, 740, 820, Loc(STR_HELP_CLOSE), Color(255, 255, 255, 255));
    }
}

void UiRenderer_RenderFrame(
    Scene2D* scene,
    const UiFonts* fonts,
    const UiTheme* theme,
    const UiRenderState* st,
    std::map<int, PNG*>& iconCache)
{
    if (!scene || !fonts || !theme || !st) return;

    if (st->bgCache) scene->BlitBuffer((uint32_t*)st->bgCache, FRAME_WIDTH, FRAME_HEIGHT);
    else scene->FrameBufferFill(theme->bg);

    DrawHeader(scene, fonts, theme, st);
    DrawTabBar(scene, fonts, theme, st);

    TableLayout layout = MakeTableLayout();
    if (st->activeTab == 0) {
        DrawQueueTab(scene, fonts, theme, st, layout, iconCache);
    } else if (st->activeTab == 1) {
        DrawUsbTab(scene, fonts, theme, st, layout);
    } else {
        DrawCatalogTab(scene, fonts, theme, st, layout);
    }

    DrawOverlaysAndFooter(scene, fonts, theme, st, iconCache);
}
