/* Necropane-Setup.exe — Single-file native Win32 installer & uninstaller.
 *
 * Design: Modern minimalist dark-obsidian split-rail UI with restrained arterial-crimson
 * accents: crisp SDF blood-drop mark, volumetric crimson backlight that rises like a dark
 * glass vial as installation progresses, hairline dividers, pill toggle switches, and zero clipart.
 *
 * Engine:
 *   - Static CRT (/MT): zero VCRUNTIME140.dll dependency on the installer itself
 *   - Embedded LZMS-compressed payload (all 20 apps + manifest + NOTICE) via cabinet.dll
 *   - Per-file SHA-256 verification via Windows CNG (bcrypt.dll) before atomic disk write
 *   - Self-installing Uninstall.exe + Add/Remove Programs + COM IShellLinkW Start Menu shortcuts
 *
 * CLI switches:
 *   --uninstall            Open in Uninstall mode
 *   --dir <path>           Override install directory
 *   --reg <hkcu-subkey>    Override uninstall registry subkey under HKCU (for isolated tests)
 *   --no-shortcuts         Skip Start Menu shortcuts
 *   --silent               Unattended install/uninstall (returns 0 on success)
 *   --demo-progress        Visual preview mode showing active 68% install progress (no disk writes)
 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <compressapi.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <emmintrin.h>

#define APP_VERSION_W  L"1.0.0"
#define WIN_W          760
#define WIN_H          512
#define RAIL_W         238
#define TIMER_ANIM     1
#define WM_INSTALL_MSG (WM_USER + 40)

/* Minimalist Obsidian + Arterial Crimson palette (COLORREF = 0x00BBGGRR) */
#define COL_RAIL       0x00080609u  /* near-black obsidian left rail */
#define COL_SURFACE    0x00100D11u  /* matte charcoal right surface */
#define COL_ELEV       0x00171319u  /* elevated card / input */
#define COL_HOVER      0x001F1922u  /* subtle row hover */
#define COL_HAIRLINE   0x00261F2Au  /* crisp 1px border */
#define COL_CRIMSON_DK 0x00130754u  /* deep arterial shadow */
#define COL_CRIMSON    0x00200DB2u  /* signature arterial crimson (#B20D20) */
#define COL_CRIMSON_HI 0x002C18D8u  /* hover / vivid accent (#D8182C) */
#define COL_CRIMSON_LT 0x004A38F4u  /* fine highlight */
#define COL_TEXT       0x00F0EDF2u  /* crisp bone-white */
#define COL_SUB        0x009B93A1u  /* cool ash secondary */
#define COL_DIM        0x00655E6Bu  /* quiet metadata */
#define COL_OK         0x007BC47Fu  /* muted status green */

typedef struct {
    int   x, y, r, d;
    int   checked;
    const wchar_t *title;
    const wchar_t *sub;
} ToggleRow;

enum {
    ST_READY = 0,
    ST_RUNNING = 1,
    ST_DONE = 2,
    ST_ERROR = 3
};

static HWND      g_hwnd = NULL;
static int       g_dpi = 96;
static int       g_w = WIN_W, g_h = WIN_H;
static int       g_uninstall = 0;
static int       g_no_shortcuts = 0;
static int       g_silent = 0;
static int       g_demo = 0;
static int       g_is_admin = 0;
static int       g_has_vcrt = 1;
static int       g_state = ST_READY;
static int       g_hot = 0; /* 1=primary btn, 2=browse, 3=vcrt, 4=close, 5=min, 10..14=toggles */
static volatile LONG g_pct = 0;
static volatile LONG g_done_ok = 0;
static wchar_t   g_status[256] = L"Ready.";
static wchar_t   g_install_dir[MAX_PATH] = {0};
static wchar_t   g_reg_subkey[256] = {0};
static CRITICAL_SECTION g_cs;

static float     g_phase = 0.0f;
static ToggleRow g_opts[5];
static int       g_opt_count = 5;

static HFONT g_fWord = NULL, g_fH1 = NULL, g_fBold = NULL, g_fBody = NULL, g_fSmall = NULL, g_fMono = NULL, g_fBtn = NULL;

/* Double-buffer 32-bit DIB */
static HDC       g_mdc = NULL;
static HBITMAP   g_mbmp = NULL;
static HGDIOBJ   g_mold = NULL;
static uint32_t *g_mbits = NULL;
static int       g_mw = 0, g_mh = 0;

static int px(int v) { return (v * g_dpi + 48) / 96; }

static inline float nf_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    return (float)_mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd((double)x)));
}

static inline uint32_t cr_to_bgra(uint32_t cr) {
    uint32_t r = cr & 0xFFu, g = (cr >> 8) & 0xFFu, b = (cr >> 16) & 0xFFu;
    return (r << 16) | (g << 8) | b;
}

static inline uint32_t blend_bgra(uint32_t dst, uint32_t src, uint32_t a) {
    if (a >= 255) return src;
    if (a == 0) return dst;
    uint32_t ia = 255 - a;
    uint32_t rb = (((dst & 0x00FF00FFu) * ia + (src & 0x00FF00FFu) * a) >> 8) & 0x00FF00FFu;
    uint32_t g  = (((dst & 0x0000FF00u) * ia + (src & 0x0000FF00u) * a) >> 8) & 0x0000FF00u;
    return rb | g;
}

static float approx_sin(float x) {
    while (x > 3.1415926f) x -= 6.2831853f;
    while (x < -3.1415926f) x += 6.2831853f;
    float x2 = x * x;
    return x * (1.0f - x2 / 6.0f + (x2 * x2) / 120.0f);
}

static void fill_rect_a(int x0, int y0, int x1, int y1, uint32_t cr, uint32_t a) {
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > g_mw) x1 = g_mw; if (y1 > g_mh) y1 = g_mh;
    if (x1 <= x0 || y1 <= y0 || !g_mbits) return;
    uint32_t c = cr_to_bgra(cr);
    for (int y = y0; y < y1; y++) {
        uint32_t *row = g_mbits + (size_t)y * (size_t)g_mw;
        if (a >= 255) {
            for (int x = x0; x < x1; x++) row[x] = c;
        } else {
            for (int x = x0; x < x1; x++) row[x] = blend_bgra(row[x], c, a);
        }
    }
}

static void fill_round(int x0, int y0, int x1, int y1, int rad, uint32_t cr, uint32_t a) {
    if (x1 <= x0 || y1 <= y0 || !g_mbits) return;
    float w = (float)(x1 - x0), h = (float)(y1 - y0);
    float r = (float)rad;
    if (r > w * 0.5f) r = w * 0.5f;
    if (r > h * 0.5f) r = h * 0.5f;
    float cx = (float)x0 + w * 0.5f, cy = (float)y0 + h * 0.5f;
    float ax = w * 0.5f - r, ay = h * 0.5f - r;
    uint32_t c = cr_to_bgra(cr);
    int lx = x0 > 0 ? x0 : 0, rx = x1 < g_mw ? x1 : g_mw;
    int ty = y0 > 0 ? y0 : 0, by = y1 < g_mh ? y1 : g_mh;
    for (int y = ty; y < by; y++) {
        float dy = (float)y + 0.5f - cy; if (dy < 0) dy = -dy;
        dy -= ay;
        uint32_t *row = g_mbits + (size_t)y * (size_t)g_mw;
        for (int x = lx; x < rx; x++) {
            float dx = (float)x + 0.5f - cx; if (dx < 0) dx = -dx;
            dx -= ax;
            float dist = (dx > 0.0f && dy > 0.0f) ? nf_sqrtf(dx * dx + dy * dy) : (dx > dy ? dx : dy);
            float cov = r - dist + 0.5f;
            if (cov <= 0.0f) continue;
            uint32_t aa = cov >= 1.0f ? a : (uint32_t)(cov * (float)a);
            row[x] = blend_bgra(row[x], c, aa);
        }
    }
}

static void fill_circle(float cx, float cy, float r, uint32_t cr, uint32_t a) {
    int lx = (int)(cx - r - 1.0f), rx = (int)(cx + r + 2.0f);
    int ty = (int)(cy - r - 1.0f), by = (int)(cy + r + 2.0f);
    if (lx < 0) lx = 0; if (ty < 0) ty = 0;
    if (rx > g_mw) rx = g_mw; if (by > g_mh) by = g_mh;
    uint32_t c = cr_to_bgra(cr);
    for (int y = ty; y < by; y++) {
        float dy = (float)y + 0.5f - cy;
        uint32_t *row = g_mbits + (size_t)y * (size_t)g_mw;
        for (int x = lx; x < rx; x++) {
            float dx = (float)x + 0.5f - cx;
            float d = nf_sqrtf(dx * dx + dy * dy);
            float cov = r - d + 0.5f;
            if (cov <= 0.0f) continue;
            uint32_t aa = cov >= 1.0f ? a : (uint32_t)(cov * (float)a);
            row[x] = blend_bgra(row[x], c, aa);
        }
    }
}

/* Crisp geometric 4-pane obsidian glass prism emblem (zero blood drop) */
static void draw_drop_emblem(float cx, float cy, float scale, float pulse) {
    float half_tot = 22.0f * scale;
    int lx = (int)(cx - half_tot * 2.2f), rx = (int)(cx + half_tot * 2.2f);
    int ty = (int)(cy - half_tot * 2.2f), by = (int)(cy + half_tot * 2.2f);
    if (lx < 0) lx = 0; if (ty < 0) ty = 0;
    if (rx > g_mw) rx = g_mw; if (by > g_mh) by = g_mh;

    float cell = 8.8f * scale;
    float gap  = 3.4f * scale;
    float rad  = 3.0f * scale;
    float off  = cell + gap * 0.5f;

    for (int y = ty; y < by; y++) {
        float fy = (float)y + 0.5f;
        uint32_t *row = g_mbits + (size_t)y * (size_t)g_mw;
        for (int x = lx; x < rx; x++) {
            float fx = (float)x + 0.5f;
            /* Soft atmospheric glow behind the 4-pane emblem */
            float hdx = fx - cx, hdy = fy - cy;
            float hd = nf_sqrtf(hdx * hdx + hdy * hdy) / (half_tot * 2.1f);
            if (hd < 1.0f) {
                float glow = (1.0f - hd);
                glow = glow * glow * (0.20f + 0.05f * pulse);
                row[x] = blend_bgra(row[x], cr_to_bgra(COL_CRIMSON_HI), (uint32_t)(glow * 255.0f));
            }
            /* Four precision rounded glass panes */
            float pcs[4][2] = {
                { cx - off * 0.5f, cy - off * 0.5f },
                { cx + off * 0.5f, cy - off * 0.5f },
                { cx - off * 0.5f, cy + off * 0.5f },
                { cx + off * 0.5f, cy + off * 0.5f }
            };
            for (int k = 0; k < 4; k++) {
                float dx = fx - pcs[k][0]; if (dx < 0) dx = -dx; dx -= (cell * 0.5f - rad);
                float dy = fy - pcs[k][1]; if (dy < 0) dy = -dy; dy -= (cell * 0.5f - rad);
                float ox = dx > 0.0f ? dx : 0.0f, oy = dy > 0.0f ? dy : 0.0f;
                float ind = dx > dy ? dx : dy; if (ind > 0.0f) ind = 0.0f;
                float d = nf_sqrtf(ox * ox + oy * oy) + ind - rad;
                float cov = 0.6f - d;
                if (cov <= 0.0f) continue;
                uint32_t aa = cov >= 1.0f ? 255u : (uint32_t)(cov * 255.0f);
                uint32_t col = (k == 3) ? cr_to_bgra(COL_CRIMSON_HI) : cr_to_bgra(COL_TEXT);
                if (k == 1 || k == 2) col = blend_bgra(col, cr_to_bgra(COL_SUB), 70);
                row[x] = blend_bgra(row[x], col, aa);
            }
        }
    }
}

/* Draws the full background: split obsidian rail + rising dark arterial liquid level + matte right surface */
static void draw_backdrop(int rail_w) {
    LONG pct = g_demo ? 68 : g_pct;
    if (pct > 100) pct = 100;
    float fill_frac = (g_state == ST_READY && !g_demo) ? 0.14f : (0.14f + 0.86f * ((float)pct / 100.0f));
    int liquid_y = g_mh - (int)((float)g_mh * fill_frac);
    float pulse = 0.5f + 0.5f * approx_sin(g_phase);

    uint32_t c_rail = cr_to_bgra(COL_RAIL);
    uint32_t c_surf = cr_to_bgra(COL_SURFACE);

    for (int y = 0; y < g_mh; y++) {
        uint32_t *row = g_mbits + (size_t)y * (size_t)g_mw;
        /* Subtle crimson atmospheric bleed rising in the left rail like a dark glass vial */
        int dy_liq = y - liquid_y;
        uint32_t rail_px = c_rail;
        if (dy_liq >= -px(36)) {
            float t = (float)(dy_liq + px(36)) / (float)px(64);
            if (t > 1.0f) t = 1.0f;
            if (t < 0.0f) t = 0.0f;
            /* Deep dark arterial liquid: rich near the meniscus, deeper toward the base */
            float depth = (float)(y - liquid_y) / (float)(g_mh > 1 ? g_mh : 1);
            if (depth < 0.0f) depth = 0.0f;
            uint32_t lr = 8u + (uint32_t)(t * (54.0f - depth * 18.0f));
            uint32_t lg = 6u + (uint32_t)(t * 3.0f);
            uint32_t lb = 9u + (uint32_t)(t * 8.0f);
            rail_px = (lr << 16) | (lg << 8) | lb;
        }
        /* Subtle 1px film-grain micro-dither on left rail for tactile matte finish */
        uint32_t hrow = (uint32_t)y * 2654435761u;
        for (int x = 0; x < rail_w && x < g_mw; x++) {
            uint32_t gbit = ((hrow ^ ((uint32_t)x * 2246822519u)) >> 30) & 1u;
            row[x] = rail_px + (gbit ? 0x00010101u : 0u);
        }
        for (int x = rail_w; x < g_mw; x++) {
            row[x] = c_surf;
        }
    }

    /* Crisp organic liquid meniscus ripple on the left rail when installing or previewing */
    if (g_state == ST_RUNNING || g_demo || g_state == ST_DONE) {
        for (int x = 1; x < rail_w - 1; x++) {
            float wave = approx_sin((float)x * 0.045f + g_phase * 2.1f) * (float)px(2);
            int my = liquid_y + (int)wave;
            if (my > 2 && my < g_mh - 2) {
                uint32_t *p = g_mbits + (size_t)my * (size_t)g_mw + (size_t)x;
                *p = blend_bgra(*p, cr_to_bgra(COL_CRIMSON_HI), 115);
                uint32_t *p2 = g_mbits + (size_t)(my + 1) * (size_t)g_mw + (size_t)x;
                *p2 = blend_bgra(*p2, cr_to_bgra(COL_CRIMSON), 65);
            }
        }
    }

    /* Hairline vertical separator between left rail and main surface */
    fill_rect_a(rail_w, 0, rail_w + 1, g_mh, COL_HAIRLINE, 255);
    /* Crisp arterial accent notch on the left edge */
    fill_rect_a(0, px(36), px(3), px(108), COL_CRIMSON, 255);

    /* SDF Blood-drop mark in upper left rail */
    draw_drop_emblem((float)rail_w * 0.5f, (float)px(98), (float)g_dpi / 96.0f, pulse);

    /* Subtle 1px dark outer window border */
    fill_rect_a(0, 0, g_mw, 1, COL_HAIRLINE, 255);
    fill_rect_a(0, g_mh - 1, g_mw, g_mh, COL_HAIRLINE, 255);
    fill_rect_a(0, 0, 1, g_mh, COL_HAIRLINE, 255);
    fill_rect_a(g_mw - 1, 0, g_mw, g_mh, COL_HAIRLINE, 255);
}

static void init_fonts(void) {
    HFONT *all[] = { &g_fWord, &g_fH1, &g_fBold, &g_fBody, &g_fSmall, &g_fMono, &g_fBtn };
    for (int i = 0; i < 7; i++) if (*all[i]) { DeleteObject(*all[i]); *all[i] = NULL; }
    g_fWord  = CreateFontW(-px(17), 0, 0, 0, FW_BOLD,     0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fH1    = CreateFontW(-px(22), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fBold  = CreateFontW(-px(13), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fBody  = CreateFontW(-px(13), 0, 0, 0, FW_NORMAL,   0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fSmall = CreateFontW(-px(11), 0, 0, 0, FW_NORMAL,   0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fMono  = CreateFontW(-px(12), 0, 0, 0, FW_NORMAL,   0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");
    g_fBtn   = CreateFontW(-px(14), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}

static void draw_txt(HDC dc, HFONT f, uint32_t col, int x, int y, int r, int d, UINT fmt, const wchar_t *s) {
    SelectObject(dc, f);
    SetTextColor(dc, col);
    RECT rc = { x, y, r, d };
    DrawTextW(dc, s, -1, &rc, fmt | DT_NOPREFIX);
}

static void ensure_surface(HDC screen, int w, int h) {
    if (g_mdc && g_mbmp && g_mw == w && g_mh == h) return;
    if (g_mold && g_mdc) SelectObject(g_mdc, g_mold);
    if (g_mbmp) DeleteObject(g_mbmp);
    if (g_mdc) DeleteDC(g_mdc);
    g_mdc = CreateCompatibleDC(screen);
    BITMAPINFO bi; ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    g_mbmp = CreateDIBSection(g_mdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    g_mold = SelectObject(g_mdc, g_mbmp);
    g_mbits = (uint32_t *)bits;
    g_mw = w; g_mh = h;
}

static void layout_controls(void) {
    int rx = px(RAIL_W) + px(28);
    int rr = g_w - px(28);
    int y = px(158);
    int rh = px(48);
    for (int i = 0; i < g_opt_count; i++) {
        g_opts[i].x = rx;
        g_opts[i].y = y + i * rh;
        g_opts[i].r = rr;
        g_opts[i].d = g_opts[i].y + rh;
    }
}

static RECT primary_btn_rc(void) {
    RECT rc = { g_w - px(164), g_h - px(62), g_w - px(28), g_h - px(24) };
    return rc;
}

static RECT browse_btn_rc(void) {
    RECT rc = { g_w - px(102), px(102), g_w - px(34), px(130) };
    return rc;
}

static RECT vcrt_btn_rc(void) {
    RECT rc = { px(24), g_h - px(52), px(RAIL_W) - px(24), g_h - px(22) };
    return rc;
}

static RECT close_btn_rc(void) {
    RECT rc = { g_w - px(40), px(12), g_w - px(12), px(38) };
    return rc;
}

static RECT min_btn_rc(void) {
    RECT rc = { g_w - px(72), px(12), g_w - px(44), px(38) };
    return rc;
}

static void draw_toggle_pill(int x, int y, int on) {
    int w = px(36), h = px(20);
    fill_round(x, y, x + w, y + h, h / 2, on ? COL_CRIMSON : COL_HAIRLINE, 255);
    if (!on) fill_round(x + 1, y + 1, x + w - 1, y + h - 1, h / 2 - 1, COL_RAIL, 255);
    float kr = (float)px(7);
    float kx = on ? (float)(x + w - px(10)) : (float)(x + px(10));
    float ky = (float)(y + h / 2);
    fill_circle(kx, ky, kr, on ? COL_TEXT : COL_SUB, 255);
}

static void paint_window(HWND h) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(h, &ps);
    RECT cr; GetClientRect(h, &cr);
    g_w = cr.right; g_h = cr.bottom;
    if (g_w <= 0 || g_h <= 0) { EndPaint(h, &ps); return; }
    ensure_surface(hdc, g_w, g_h);
    layout_controls();
    SetBkMode(g_mdc, TRANSPARENT);

    int rw = px(RAIL_W);
    draw_backdrop(rw);

    /* ---- LEFT RAIL: Editorial Identity & Specs ---- */
    draw_txt(g_mdc, g_fWord, COL_TEXT, 0, px(142), rw, px(166), DT_CENTER | DT_SINGLELINE, L"N E C R O P A N E");

    /* Monospace version pill */
    int pv_w = px(96), pv_x = (rw - pv_w) / 2, pv_y = px(174);
    fill_round(pv_x, pv_y, pv_x + pv_w, pv_y + px(22), px(11), COL_HAIRLINE, 220);
    fill_round(pv_x + 1, pv_y + 1, pv_x + pv_w - 1, pv_y + px(21), px(10), COL_RAIL, 235);
    draw_txt(g_mdc, g_fMono, COL_SUB, pv_x, pv_y, pv_x + pv_w, pv_y + px(22), DT_CENTER | DT_VCENTER | DT_SINGLELINE, L"v1.0.0 \x00B7 x64");

    /* Clean spec rows in lower left rail */
    int sy = px(274);
    static const wchar_t *k_lbl[] = { L"PROGRAMS", L"FOOTPRINT", L"UI LOCALES", L"ROLLBACK" };
    static const wchar_t *k_val[] = { L"20 (Blood)", L"3.3 MB", L"15", L"1-click clean" };
    for (int i = 0; i < 4; i++) {
        int y = sy + i * px(34);
        fill_rect_a(px(24), y, rw - px(24), y + 1, COL_HAIRLINE, 120);
        draw_txt(g_mdc, g_fSmall, COL_DIM,  px(24), y + px(8), rw - px(24), y + px(28), DT_LEFT  | DT_SINGLELINE, k_lbl[i]);
        draw_txt(g_mdc, g_fMono,  COL_TEXT, px(24), y + px(7), rw - px(24), y + px(28), DT_RIGHT | DT_SINGLELINE, k_val[i]);
    }

    /* Runtime check dot in left rail footer */
    RECT rv = vcrt_btn_rc();
    if (g_has_vcrt) {
        fill_circle((float)rv.left + (float)px(6), (float)(rv.top + rv.bottom) * 0.5f, 3.5f * (float)g_dpi / 96.0f, COL_OK, 255);
        draw_txt(g_mdc, g_fSmall, COL_SUB, rv.left + px(16), rv.top, rv.right, rv.bottom, DT_LEFT | DT_VCENTER | DT_SINGLELINE, L"VC++ x64 runtime ready");
    } else {
        fill_round(rv.left, rv.top, rv.right, rv.bottom, px(6), g_hot == 3 ? COL_CRIMSON_HI : COL_CRIMSON, 255);
        draw_txt(g_mdc, g_fSmall, COL_TEXT, rv.left, rv.top, rv.right, rv.bottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE, L"Get VC++ x64 Runtime");
    }

    /* ---- RIGHT SURFACE: Clean Installer Controls ---- */
    int rx = rw + px(28);
    int rr = g_w - px(28);

    /* Minimal window controls */
    RECT rmin = min_btn_rc(), rcls = close_btn_rc();
    if (g_hot == 5) fill_round(rmin.left, rmin.top, rmin.right, rmin.bottom, px(6), COL_HOVER, 255);
    if (g_hot == 4) fill_round(rcls.left, rcls.top, rcls.right, rcls.bottom, px(6), COL_CRIMSON, 255);
    draw_txt(g_mdc, g_fBody, g_hot == 5 ? COL_TEXT : COL_SUB, rmin.left, rmin.top, rmin.right, rmin.bottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE, L"\x2013");
    draw_txt(g_mdc, g_fBody, g_hot == 4 ? COL_TEXT : COL_SUB, rcls.left, rcls.top, rcls.right, rcls.bottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE, L"\x2715");

    /* Section Heading */
    draw_txt(g_mdc, g_fH1, COL_TEXT, rx, px(28), rr - px(80), px(58), DT_LEFT | DT_SINGLELINE,
             g_uninstall ? L"Uninstall Necropane" : L"Install Necropane");
    draw_txt(g_mdc, g_fBody, COL_SUB, rx, px(58), rr, px(80), DT_LEFT | DT_SINGLELINE,
             g_uninstall ? L"Clean removal of binaries, services, and shortcuts."
                         : L"Twenty native Windows utilities, verified with SHA-256.");

    /* Destination input bar */
    int dy0 = px(94), dy1 = px(138);
    fill_round(rx, dy0, rr, dy1, px(8), COL_HAIRLINE, 255);
    fill_round(rx + 1, dy0 + 1, rr - 1, dy1 - 1, px(7), COL_ELEV, 255);
    draw_txt(g_mdc, g_fMono, COL_TEXT, rx + px(14), dy0, rr - px(84), dy1, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS, g_install_dir);

    if (!g_uninstall && g_state == ST_READY) {
        RECT rb = browse_btn_rc();
        fill_round(rb.left, rb.top, rb.right, rb.bottom, px(6), g_hot == 2 ? COL_CRIMSON : COL_HAIRLINE, 255);
        fill_round(rb.left + 1, rb.top + 1, rb.right - 1, rb.bottom - 1, px(5), g_hot == 2 ? COL_HOVER : COL_SURFACE, 255);
        draw_txt(g_mdc, g_fSmall, COL_TEXT, rb.left, rb.top, rb.right, rb.bottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE, L"Change");
    }

    /* Unified options container with hairline dividers */
    if (!g_uninstall) {
        int list_y0 = g_opts[0].y;
        int list_y1 = g_opts[g_opt_count - 1].d;
        fill_round(rx, list_y0, rr, list_y1, px(10), COL_HAIRLINE, 255);
        fill_round(rx + 1, list_y0 + 1, rr - 1, list_y1 - 1, px(9), COL_ELEV, 255);

        for (int i = 0; i < g_opt_count; i++) {
            ToggleRow *o = &g_opts[i];
            if (g_hot == 10 + i && g_state == ST_READY) {
                fill_round(o->x + 2, o->y + 2, o->r - 2, o->d - 2, px(7), COL_HOVER, 255);
            }
            if (i > 0) {
                fill_rect_a(o->x + px(14), o->y, o->r - px(14), o->y + 1, COL_HAIRLINE, 160);
            }
            draw_txt(g_mdc, g_fBold,  COL_TEXT, o->x + px(14), o->y + px(8),  o->r - px(64), o->y + px(26), DT_LEFT | DT_SINGLELINE, o->title);
            draw_txt(g_mdc, g_fSmall, COL_SUB,  o->x + px(14), o->y + px(26), o->r - px(64), o->d - px(6),  DT_LEFT | DT_SINGLELINE, o->sub);
            draw_toggle_pill(o->r - px(50), (o->y + o->d) / 2 - px(10), o->checked);
        }
    } else {
        int uy0 = px(158), uy1 = px(352);
        fill_round(rx, uy0, rr, uy1, px(10), COL_HAIRLINE, 255);
        fill_round(rx + 1, uy0 + 1, rr - 1, uy1 - 1, px(9), COL_ELEV, 255);
        draw_txt(g_mdc, g_fBold, COL_TEXT, rx + px(18), uy0 + px(16), rr - px(18), uy0 + px(38), DT_LEFT | DT_SINGLELINE, L"What will be removed");
        draw_txt(g_mdc, g_fBody, COL_SUB, rx + px(18), uy0 + px(46), rr - px(18), uy1 - px(16), DT_LEFT | DT_WORDBREAK,
                 L"\x2022  All 20 Necropane executables and Uninstall.exe\r\n\r\n"
                 L"\x2022  bloodhound scheduled search services (if installed)\r\n\r\n"
                 L"\x2022  Start Menu shortcuts, sign-in entries, and Installed Apps record\r\n\r\n"
                 L"Your personal themes and shortcuts in %APPDATA%\\WinRust are kept.");
    }

    /* Razor-thin 3px arterial progress bar */
    int py = g_h - px(82);
    fill_round(rx, py, rr, py + px(4), px(2), COL_HAIRLINE, 220);
    LONG pct = g_demo ? 68 : g_pct;
    if (pct > 0) {
        if (pct > 100) pct = 100;
        int fw = (rr - rx) * (int)pct / 100;
        if (fw > px(4)) {
            fill_round(rx, py, rx + fw, py + px(4), px(2), COL_CRIMSON_HI, 255);
            /* Specular arterial pulse traveling across the progress bar */
            int sw = px(44);
            int sx = rx + (int)(((int)(g_phase * 56.0f)) % (fw > 1 ? fw : 1)) - sw / 2;
            int sx0 = sx > rx ? sx : rx;
            int sx1 = (sx + sw) < (rx + fw) ? (sx + sw) : (rx + fw);
            if (sx1 > sx0) fill_round(sx0, py, sx1, py + px(4), px(2), COL_CRIMSON_LT, 170);
        }
    }

    /* Quiet status text + primary CTA button */
    EnterCriticalSection(&g_cs);
    wchar_t stcopy[256];
    wcsncpy(stcopy, g_status, 255); stcopy[255] = 0;
    LeaveCriticalSection(&g_cs);
    uint32_t stcol = (g_state == ST_ERROR) ? COL_CRIMSON_LT : (g_state == ST_DONE ? COL_OK : COL_SUB);
    RECT rb = primary_btn_rc();
    draw_txt(g_mdc, g_fSmall, stcol, rx, rb.top, rb.left - px(14), rb.bottom, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, stcopy);

    /* Sharp matte arterial crimson CTA button */
    uint32_t bcol = (g_state == ST_RUNNING) ? COL_CRIMSON_DK : (g_hot == 1 ? COL_CRIMSON_HI : COL_CRIMSON);
    fill_round(rb.left, rb.top, rb.right, rb.bottom, px(8), bcol, 255);
    /* 1px crisp inner top highlight */
    fill_rect_a(rb.left + px(8), rb.top + 1, rb.right - px(8), rb.top + 2, COL_CRIMSON_LT, 90);

    const wchar_t *blbl = L"Install";
    if (g_state == ST_RUNNING) blbl = g_uninstall ? L"Removing\x2026" : L"Installing\x2026";
    else if (g_state == ST_DONE) blbl = L"Done";
    else if (g_state == ST_ERROR) blbl = L"Retry";
    else if (g_uninstall) blbl = L"Uninstall";
    draw_txt(g_mdc, g_fBtn, COL_TEXT, rb.left, rb.top, rb.right, rb.bottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE, blbl);

    BitBlt(hdc, 0, 0, g_w, g_h, g_mdc, 0, 0, SRCCOPY);
    EndPaint(h, &ps);
}

static void set_status(const wchar_t *fmt, ...) {
    wchar_t buf[256];
    va_list ap; va_start(ap, fmt);
    _vsnwprintf(buf, 255, fmt, ap); buf[255] = 0;
    va_end(ap);
    EnterCriticalSection(&g_cs);
    wcsncpy(g_status, buf, 255); g_status[255] = 0;
    LeaveCriticalSection(&g_cs);
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, FALSE);
}

static int sha256_verify(const uint8_t *data, size_t len, const uint8_t want[32]) {
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    uint8_t got[32];
    int ok = 0;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0) {
        if (BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0) == 0) {
            if (BCryptHashData(hash, (PUCHAR)data, (ULONG)len, 0) == 0 &&
                BCryptFinishHash(hash, got, 32, 0) == 0) {
                ok = (memcmp(got, want, 32) == 0);
            }
            BCryptDestroyHash(hash);
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    return ok;
}

static void make_dirs_recursive(const wchar_t *dir) {
    wchar_t tmp[MAX_PATH];
    wcsncpy(tmp, dir, MAX_PATH - 1); tmp[MAX_PATH - 1] = 0;
    for (wchar_t *p = tmp + 3; *p; p++) {
        if (*p == L'\\' || *p == L'/') {
            wchar_t save = *p; *p = 0;
            CreateDirectoryW(tmp, NULL);
            *p = save;
        }
    }
    CreateDirectoryW(tmp, NULL);
}

static int write_file_atomic(const wchar_t *dst, const uint8_t *data, size_t len) {
    wchar_t tmp[MAX_PATH];
    _snwprintf(tmp, MAX_PATH, L"%ls.installing", dst); tmp[MAX_PATH - 1] = 0;
    HANDLE h = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    size_t wrote_all = 0;
    while (wrote_all < len) {
        DWORD w = 0;
        if (!WriteFile(h, data + wrote_all, (DWORD)(len - wrote_all), &w, NULL) || w == 0) {
            CloseHandle(h); DeleteFileW(tmp); return 0;
        }
        wrote_all += w;
    }
    FlushFileBuffers(h);
    CloseHandle(h);
    wchar_t oldp[MAX_PATH + 12];
    _snwprintf(oldp, MAX_PATH + 12, L"%ls.old", dst);
    DeleteFileW(oldp);
    if (!MoveFileExW(tmp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        /* Running binaries can be renamed aside on Windows even when locked for write. */
        if (MoveFileExW(dst, oldp, MOVEFILE_REPLACE_EXISTING)) {
            MoveFileExW(oldp, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
            if (MoveFileExW(tmp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                return 1;
            }
        }
        DeleteFileW(tmp);
        return 0;
    }
    return 1;
}

static void stop_processes_in_dir(const wchar_t *dir) {
    size_t dlen = wcslen(dir);
    if (dlen == 0 || dlen >= MAX_PATH - 2) return;
    wchar_t prefix[MAX_PATH];
    wcsncpy(prefix, dir, MAX_PATH - 2);
    prefix[MAX_PATH - 2] = 0;
    if (prefix[dlen - 1] != L'\\') { prefix[dlen] = L'\\'; prefix[dlen + 1] = 0; dlen++; }

    DWORD self_pid = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe; ZeroMemory(&pe, sizeof(pe)); pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == 0 || pe.th32ProcessID == self_pid) continue;
            HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
            if (!hp) continue;
            wchar_t img[MAX_PATH * 2]; DWORD sz = MAX_PATH * 2;
            if (QueryFullProcessImageNameW(hp, 0, img, &sz) && sz > dlen && _wcsnicmp(img, prefix, dlen) == 0) {
                TerminateProcess(hp, 0);
                WaitForSingleObject(hp, 2000);
            }
            CloseHandle(hp);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

static void prune_empty_reg_key(HKEY root, const wchar_t *subkey) {
    HKEY k = NULL;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &k) != ERROR_SUCCESS) return;
    DWORD nsub = 0, nval = 0;
    LONG ok = RegQueryInfoKeyW(k, NULL, NULL, NULL, &nsub, NULL, NULL, &nval, NULL, NULL, NULL, NULL);
    RegCloseKey(k);
    if (ok == ERROR_SUCCESS && nsub == 0 && nval == 0) {
        RegDeleteKeyW(root, subkey);
    }
}

static void delete_verb_if_vena(const wchar_t *verb_key) {
    wchar_t cmd_key[320];
    _snwprintf(cmd_key, 320, L"%ls\\command", verb_key);
    cmd_key[319] = 0;
    HKEY k = NULL;
    int ours = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, cmd_key, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        wchar_t cur[MAX_PATH * 2] = {0}; DWORD csz = sizeof(cur);
        if (RegQueryValueExW(k, NULL, NULL, NULL, (BYTE *)cur, &csz) == ERROR_SUCCESS && wcsstr(cur, L"vena.exe")) {
            ours = 1;
        }
        RegCloseKey(k);
    } else if (RegOpenKeyExW(HKEY_CURRENT_USER, verb_key, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        DWORD nsub = 0, nval = 0;
        if (RegQueryInfoKeyW(k, NULL, NULL, NULL, &nsub, NULL, NULL, &nval, NULL, NULL, NULL, NULL) == ERROR_SUCCESS && nsub == 0 && nval == 0) {
            ours = 1;
        }
        RegCloseKey(k);
    }
    if (ours) {
        RegDeleteTreeW(HKEY_CURRENT_USER, verb_key);
    }
}

static void set_explorer_replacement(const wchar_t *install_dir, int enable) {
    /* IMPORTANT: Never hijack Folder\shell\explore! Windows Explorer's `explore` verb must stay intact
     * so Control Panel, Printers, Network Connections, and other virtual shell namespaces open cleanly
     * when Vena forwards them via ShellExecuteExW(verb="explore"). */
    static const wchar_t *verbs[] = {
        L"Software\\Classes\\Folder\\shell\\open",
        L"Software\\Classes\\Directory\\shell\\open",
        L"Software\\Classes\\Drive\\shell\\open"
    };
    const wchar_t *old_explore_verb = L"Software\\Classes\\Folder\\shell\\explore";
    const wchar_t *wine_root = L"Software\\Classes\\CLSID\\{52205fd8-5dfb-447d-801a-d0b52f2e83e1}";
    const wchar_t *wine_verb = L"Software\\Classes\\CLSID\\{52205fd8-5dfb-447d-801a-d0b52f2e83e1}\\shell\\opennewwindow";

    /* Always clean up legacy Folder\shell\explore hijack if present from an older install. */
    delete_verb_if_vena(old_explore_verb);

    wchar_t cmd[MAX_PATH + 32];
    _snwprintf(cmd, MAX_PATH + 32, L"\"%ls\\vena.exe\" \"%%1\"", install_dir);
    wchar_t cmd_wine[MAX_PATH + 16];
    _snwprintf(cmd_wine, MAX_PATH + 16, L"\"%ls\\vena.exe\"", install_dir);

    for (int i = 0; i < 3; i++) {
        if (enable) {
            wchar_t cmd_key[320];
            _snwprintf(cmd_key, 320, L"%ls\\command", verbs[i]);
            HKEY k = NULL;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, cmd_key, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
                RegSetValueExW(k, NULL, 0, REG_SZ, (const BYTE *)cmd, (DWORD)((wcslen(cmd) + 1) * sizeof(wchar_t)));
                RegSetValueExW(k, L"DelegateExecute", 0, REG_SZ, (const BYTE *)L"", sizeof(wchar_t));
                RegCloseKey(k);
            }
        } else {
            delete_verb_if_vena(verbs[i]);
        }
    }
    if (enable) {
        wchar_t cmd_key[320];
        _snwprintf(cmd_key, 320, L"%ls\\command", wine_verb);
        HKEY k = NULL;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, cmd_key, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
            RegSetValueExW(k, NULL, 0, REG_SZ, (const BYTE *)cmd_wine, (DWORD)((wcslen(cmd_wine) + 1) * sizeof(wchar_t)));
            RegSetValueExW(k, L"DelegateExecute", 0, REG_SZ, (const BYTE *)L"", sizeof(wchar_t));
            RegCloseKey(k);
        }
    } else {
        delete_verb_if_vena(wine_verb);
        prune_empty_reg_key(HKEY_CURRENT_USER, L"Software\\Classes\\CLSID\\{52205fd8-5dfb-447d-801a-d0b52f2e83e1}\\shell");
        prune_empty_reg_key(HKEY_CURRENT_USER, wine_root);
        prune_empty_reg_key(HKEY_CURRENT_USER, L"Software\\Classes\\Folder\\shell");
        prune_empty_reg_key(HKEY_CURRENT_USER, L"Software\\Classes\\Folder");
        prune_empty_reg_key(HKEY_CURRENT_USER, L"Software\\Classes\\Directory\\shell");
        prune_empty_reg_key(HKEY_CURRENT_USER, L"Software\\Classes\\Drive\\shell");
        prune_empty_reg_key(HKEY_CURRENT_USER, L"Software\\Classes\\Drive");
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
}

static void reg_set_sz(HKEY root, const wchar_t *sub, const wchar_t *name, const wchar_t *val) {
    HKEY k = NULL;
    if (RegCreateKeyExW(root, sub, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
        RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)val, (DWORD)((wcslen(val) + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
    }
}

/* Register Bloodmoon (Photo Viewer) and Chirurgeon (Notepad & Media Player) cleanly in Default Apps
 * without clobbering existing UserChoice associations, and remove cleanly on uninstall. */
static void set_app_associations(const wchar_t *install_dir, int enable) {
    HKEY root = g_is_admin ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    static const wchar_t *photo_exts[] = { L".png", L".jpg", L".jpeg", L".webp", L".bmp", L".gif", L".tif", L".tiff", L".ico" };
    static const wchar_t *text_exts[]  = { L".txt", L".log", L".md", L".ini", L".cfg", L".json" };

    if (!enable) {
        RegDeleteTreeW(root, L"Software\\Classes\\Necropane.Photo");
        RegDeleteTreeW(root, L"Software\\Classes\\Necropane.Text");
        RegDeleteTreeW(root, L"Software\\Necropane");
        HKEY rk = NULL;
        if (RegOpenKeyExW(root, L"Software\\RegisteredApplications", 0, KEY_WRITE, &rk) == ERROR_SUCCESS) {
            RegDeleteValueW(rk, L"Necropane Photo Viewer");
            RegDeleteValueW(rk, L"Necropane Notepad");
            RegCloseKey(rk);
        }
        for (int i = 0; i < 9; i++) {
            wchar_t ok[128]; _snwprintf(ok, 128, L"Software\\Classes\\%ls\\OpenWithProgids", photo_exts[i]);
            HKEY k = NULL;
            if (RegOpenKeyExW(root, ok, 0, KEY_WRITE, &k) == ERROR_SUCCESS) { RegDeleteValueW(k, L"Necropane.Photo"); RegCloseKey(k); }
        }
        for (int i = 0; i < 6; i++) {
            wchar_t ok[128]; _snwprintf(ok, 128, L"Software\\Classes\\%ls\\OpenWithProgids", text_exts[i]);
            HKEY k = NULL;
            if (RegOpenKeyExW(root, ok, 0, KEY_WRITE, &k) == ERROR_SUCCESS) { RegDeleteValueW(k, L"Necropane.Text"); RegCloseKey(k); }
        }
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
        return;
    }

    wchar_t bm_cmd[MAX_PATH + 32], bm_ico[MAX_PATH + 16];
    _snwprintf(bm_cmd, MAX_PATH + 32, L"\"%ls\\bloodmoon.exe\" \"%%1\"", install_dir);
    _snwprintf(bm_ico, MAX_PATH + 16, L"\"%ls\\bloodmoon.exe\",0", install_dir);
    reg_set_sz(root, L"Software\\Classes\\Necropane.Photo", NULL, L"Image");
    reg_set_sz(root, L"Software\\Classes\\Necropane.Photo\\DefaultIcon", NULL, bm_ico);
    reg_set_sz(root, L"Software\\Classes\\Necropane.Photo\\shell\\open\\command", NULL, bm_cmd);
    reg_set_sz(root, L"Software\\Necropane\\PhotoViewer\\Capabilities", L"ApplicationName", L"Necropane Photo Viewer");
    reg_set_sz(root, L"Software\\Necropane\\PhotoViewer\\Capabilities", L"ApplicationDescription", L"Fast native image viewer");
    reg_set_sz(root, L"Software\\Necropane\\PhotoViewer\\Capabilities", L"ApplicationIcon", bm_ico);
    for (int i = 0; i < 9; i++) {
        reg_set_sz(root, L"Software\\Necropane\\PhotoViewer\\Capabilities\\FileAssociations", photo_exts[i], L"Necropane.Photo");
        wchar_t ok[128]; _snwprintf(ok, 128, L"Software\\Classes\\%ls\\OpenWithProgids", photo_exts[i]);
        HKEY k = NULL;
        if (RegCreateKeyExW(root, ok, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
            RegSetValueExW(k, L"Necropane.Photo", 0, REG_NONE, NULL, 0);
            RegCloseKey(k);
        }
    }
    reg_set_sz(root, L"Software\\RegisteredApplications", L"Necropane Photo Viewer", L"Software\\Necropane\\PhotoViewer\\Capabilities");

    wchar_t nt_cmd[MAX_PATH + 48], nt_ico[MAX_PATH + 16];
    _snwprintf(nt_cmd, MAX_PATH + 48, L"\"%ls\\chirurgeon.exe\" notepad \"%%1\"", install_dir);
    _snwprintf(nt_ico, MAX_PATH + 16, L"\"%ls\\chirurgeon.exe\",0", install_dir);
    reg_set_sz(root, L"Software\\Classes\\Necropane.Text", NULL, L"Text Document");
    reg_set_sz(root, L"Software\\Classes\\Necropane.Text\\DefaultIcon", NULL, nt_ico);
    reg_set_sz(root, L"Software\\Classes\\Necropane.Text\\shell\\open\\command", NULL, nt_cmd);
    reg_set_sz(root, L"Software\\Necropane\\Notepad\\Capabilities", L"ApplicationName", L"Necropane Notepad");
    reg_set_sz(root, L"Software\\Necropane\\Notepad\\Capabilities", L"ApplicationDescription", L"Lightweight native text editor");
    reg_set_sz(root, L"Software\\Necropane\\Notepad\\Capabilities", L"ApplicationIcon", nt_ico);
    for (int i = 0; i < 6; i++) {
        reg_set_sz(root, L"Software\\Necropane\\Notepad\\Capabilities\\FileAssociations", text_exts[i], L"Necropane.Text");
        wchar_t ok[128]; _snwprintf(ok, 128, L"Software\\Classes\\%ls\\OpenWithProgids", text_exts[i]);
        HKEY k = NULL;
        if (RegCreateKeyExW(root, ok, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
            RegSetValueExW(k, L"Necropane.Text", 0, REG_NONE, NULL, 0);
            RegCloseKey(k);
        }
    }
    reg_set_sz(root, L"Software\\RegisteredApplications", L"Necropane Notepad", L"Software\\Necropane\\Notepad\\Capabilities");
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
}

static void set_taskmgr_replacement(const wchar_t *install_dir, int enable) {
    if (!g_is_admin) return;
    const wchar_t *sub = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\taskmgr.exe";
    if (enable) {
        HKEY k = NULL;
        if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, sub, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
            wchar_t cmd[MAX_PATH + 16];
            _snwprintf(cmd, MAX_PATH + 16, L"\"%ls\\pulse.exe\"", install_dir);
            RegSetValueExW(k, L"Debugger", 0, REG_SZ, (const BYTE *)cmd, (DWORD)((wcslen(cmd) + 1) * sizeof(wchar_t)));
            RegCloseKey(k);
        }
    } else {
        HKEY k = NULL;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, sub, 0, KEY_READ | KEY_WRITE, &k) == ERROR_SUCCESS) {
            wchar_t cur[MAX_PATH * 2] = {0}; DWORD csz = sizeof(cur);
            if (RegQueryValueExW(k, L"Debugger", NULL, NULL, (BYTE *)cur, &csz) == ERROR_SUCCESS && wcsstr(cur, L"pulse.exe")) {
                RegDeleteValueW(k, L"Debugger");
            }
            RegCloseKey(k);
        }
    }
}

static void set_autorestart_shell(int enable_restart) {
    if (!g_is_admin) return;
    DWORD val = enable_restart ? 1u : 0u;
    RegSetKeyValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon",
        L"AutoRestartShell", REG_DWORD, &val, sizeof(val));
}

static BOOL CALLBACK close_cabinet_cb(HWND h, LPARAM lp) {
    (void)lp;
    wchar_t cls[40] = {0};
    if (GetClassNameW(h, cls, 40) > 0 && lstrcmpiW(cls, L"CabinetWClass") == 0) {
        PostMessageW(h, WM_CLOSE, 0, 0);
    }
    return TRUE;
}

static void stop_windows_explorer_shell(void) {
    /* First close any pre-existing stock Explorer folder windows so two Explorers never sit side-by-side */
    EnumWindows(close_cabinet_cb, 0);
    set_autorestart_shell(0);
    HWND tray = FindWindowW(L"Shell_TrayWnd", NULL);
    /* Only send clean shutdown to Explorer's real Shell_TrayWnd (not Diadem's tray host!) */
    while (tray) {
        DWORD pid = 0;
        GetWindowThreadProcessId(tray, &pid);
        HANDLE hp = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
        int is_exp = 0;
        if (hp) {
            wchar_t img[MAX_PATH] = {0}; DWORD sz = MAX_PATH;
            if (QueryFullProcessImageNameW(hp, 0, img, &sz) && wcsstr(img, L"explorer.exe")) is_exp = 1;
            CloseHandle(hp);
        }
        if (is_exp) {
            PostMessageW(tray, 0x05B4, 0, 0); /* WM_USER+436: Explorer's official graceful exit */
            break;
        }
        tray = FindWindowExW(NULL, tray, L"Shell_TrayWnd", NULL);
    }
    Sleep(700);
    /* Cleanly end any remaining shell explorer.exe process so 0 MB Explorer RAM remains */
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe; ZeroMemory(&pe, sizeof(pe)); pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, L"explorer.exe") == 0) {
                    HANDLE hp = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
                    if (hp) {
                        TerminateProcess(hp, 0);
                        WaitForSingleObject(hp, 1000);
                        CloseHandle(hp);
                    }
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
    }
}

static void ensure_windows_explorer(void) {
    set_autorestart_shell(1);
    HWND tray = FindWindowW(L"Shell_TrayWnd", NULL);
    if (tray) {
        APPBARDATA abd; ZeroMemory(&abd, sizeof(abd)); abd.cbSize = sizeof(abd); abd.hWnd = tray;
        abd.lParam = 0; /* restore non-autohide */
        SHAppBarMessage(ABM_SETSTATE, &abd);
        ShowWindow(tray, SW_SHOWNA);
        return;
    }
    wchar_t exp[MAX_PATH] = {0};
    UINT n = GetWindowsDirectoryW(exp, MAX_PATH - 16);
    if (n > 0) {
        wcscat(exp, L"\\explorer.exe");
        STARTUPINFOW si; ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
        PROCESS_INFORMATION pi; ZeroMemory(&pi, sizeof(pi));
        if (CreateProcessW(exp, NULL, NULL, NULL, FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        } else {
            ShellExecuteW(NULL, L"open", exp, NULL, NULL, SW_SHOWNORMAL);
        }
    }
}

static void create_shortcut(const wchar_t *lnk_path, const wchar_t *target, const wchar_t *workdir, const wchar_t *desc) {
    static const GUID CLSID_SL = {0x00021401, 0, 0, {0xC0,0,0,0,0,0,0,0x46}};
    static const GUID IID_SLW  = {0x000214F9, 0, 0, {0xC0,0,0,0,0,0,0,0x46}};
    static const GUID IID_PF   = {0x0000010b, 0, 0, {0xC0,0,0,0,0,0,0,0x46}};
    IShellLinkW *sl = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_SL, NULL, CLSCTX_INPROC_SERVER, &IID_SLW, (void **)&sl)) && sl) {
        IShellLinkW_SetPath(sl, target);
        IShellLinkW_SetWorkingDirectory(sl, workdir);
        IShellLinkW_SetDescription(sl, desc);
        IPersistFile *pf = NULL;
        if (SUCCEEDED(IShellLinkW_QueryInterface(sl, &IID_PF, (void **)&pf)) && pf) {
            IPersistFile_Save(pf, lnk_path, TRUE);
            IPersistFile_Release(pf);
        }
        IShellLinkW_Release(sl);
    }
}

static void register_arp(const wchar_t *install_dir, uint64_t total_bytes) {
    HKEY root = (g_reg_subkey[0] != 0 || !g_is_admin) ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
    const wchar_t *sub = g_reg_subkey[0] ? g_reg_subkey : L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Necropane";
    HKEY k = NULL;
    if (RegCreateKeyExW(root, sub, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) != ERROR_SUCCESS) return;

    wchar_t uninst_cmd[MAX_PATH * 2];
    if (g_reg_subkey[0]) {
        _snwprintf(uninst_cmd, MAX_PATH * 2, L"\"%ls\\Uninstall.exe\" --uninstall --dir \"%ls\" --reg \"%ls\"", install_dir, install_dir, g_reg_subkey);
    } else {
        _snwprintf(uninst_cmd, MAX_PATH * 2, L"\"%ls\\Uninstall.exe\" --uninstall --dir \"%ls\"", install_dir, install_dir);
    }
    wchar_t icon[MAX_PATH];
    _snwprintf(icon, MAX_PATH, L"%ls\\vena.exe", install_dir);

    DWORD kb = (DWORD)((total_bytes + 1023) / 1024);
    DWORD one = 1;
    RegSetValueExW(k, L"DisplayName", 0, REG_SZ, (const BYTE *)L"Necropane", 10 * sizeof(wchar_t));
    RegSetValueExW(k, L"DisplayVersion", 0, REG_SZ, (const BYTE *)APP_VERSION_W, (DWORD)((wcslen(APP_VERSION_W) + 1) * sizeof(wchar_t)));
    RegSetValueExW(k, L"Publisher", 0, REG_SZ, (const BYTE *)L"Necropane", 10 * sizeof(wchar_t));
    RegSetValueExW(k, L"InstallLocation", 0, REG_SZ, (const BYTE *)install_dir, (DWORD)((wcslen(install_dir) + 1) * sizeof(wchar_t)));
    RegSetValueExW(k, L"DisplayIcon", 0, REG_SZ, (const BYTE *)icon, (DWORD)((wcslen(icon) + 1) * sizeof(wchar_t)));
    RegSetValueExW(k, L"UninstallString", 0, REG_SZ, (const BYTE *)uninst_cmd, (DWORD)((wcslen(uninst_cmd) + 1) * sizeof(wchar_t)));
    RegSetValueExW(k, L"EstimatedSize", 0, REG_DWORD, (const BYTE *)&kb, sizeof(kb));
    RegSetValueExW(k, L"NoModify", 0, REG_DWORD, (const BYTE *)&one, sizeof(one));
    RegSetValueExW(k, L"NoRepair", 0, REG_DWORD, (const BYTE *)&one, sizeof(one));
    RegCloseKey(k);
}

static void run_hidden(const wchar_t *exe, const wchar_t *args, DWORD wait_ms) {
    wchar_t cmd[MAX_PATH * 2];
    _snwprintf(cmd, MAX_PATH * 2, L"\"%ls\" %ls", exe, args ? args : L"");
    STARTUPINFOW si; ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
    PROCESS_INFORMATION pi; ZeroMemory(&pi, sizeof(pi));
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, g_install_dir, &si, &pi)) {
        if (wait_ms > 0) WaitForSingleObject(pi.hProcess, wait_ms);
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    }
}

static int do_install_work(void) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    g_pct = 5;
    set_status(L"Decompressing LZMS payload\x2026");

    HRSRC rsrc = FindResourceW(NULL, MAKEINTRESOURCEW(100), RT_RCDATA);
    if (!rsrc) { set_status(L"Error: embedded payload missing."); CoUninitialize(); return 0; }
    DWORD rsz = SizeofResource(NULL, rsrc);
    HGLOBAL hres = LoadResource(NULL, rsrc);
    const uint8_t *rdata = hres ? (const uint8_t *)LockResource(hres) : NULL;
    if (!rdata || rsz < 12 || *(const uint32_t *)rdata != 0x5A4C464Eu) {
        set_status(L"Error: corrupt payload header."); CoUninitialize(); return 0;
    }
    uint32_t raw_size = *(const uint32_t *)(rdata + 4);
    if (raw_size < 16 || raw_size > 64 * 1024 * 1024) {
        set_status(L"Error: invalid payload size."); CoUninitialize(); return 0;
    }

    DECOMPRESSOR_HANDLE dec = NULL;
    if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, NULL, &dec)) {
        set_status(L"Error: LZMS decompressor failed (%lu).", GetLastError()); CoUninitialize(); return 0;
    }
    uint8_t *raw = (uint8_t *)VirtualAlloc(NULL, raw_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    SIZE_T got_raw = 0;
    if (!raw || !Decompress(dec, rdata + 8, rsz - 8, raw, raw_size, &got_raw) || got_raw != raw_size) {
        set_status(L"Error: decompression failed (%lu).", GetLastError());
        if (raw) VirtualFree(raw, 0, MEM_RELEASE);
        CloseDecompressor(dec); CoUninitialize(); return 0;
    }
    CloseDecompressor(dec);

    if (*(uint32_t *)(raw + 0) != 0x4B50464Eu || *(uint32_t *)(raw + 4) != 1u) {
        set_status(L"Error: invalid package format.");
        VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize(); return 0;
    }
    uint32_t file_count = *(uint32_t *)(raw + 8);
    make_dirs_recursive(g_install_dir);

    /* Stop any running binaries in g_install_dir cleanly before writing (supports live upgrades/reinstalls) */
    if (g_reg_subkey[0] == 0) {
        set_status(L"Stopping running Necropane services\x2026");
        HWND hf = FindWindowW(L"familiar", NULL);
        if (hf) { PostMessageW(hf, WM_CLOSE, 0, 0); for (int w = 0; w < 15 && IsWindow(hf); w++) Sleep(50); }
        HWND hd = FindWindowW(L"Diadem", L"Diadem");
        if (hd) { PostMessageW(hd, WM_CLOSE, 0, 0); for (int w = 0; w < 30 && IsWindow(hd); w++) Sleep(50); }
        if (g_is_admin) {
            wchar_t bh[MAX_PATH]; _snwprintf(bh, MAX_PATH, L"%ls\\bloodhound.exe", g_install_dir);
            if (GetFileAttributesW(bh) != INVALID_FILE_ATTRIBUTES) {
                run_hidden(bh, L"--uninstall", 8000);
                Sleep(200);
            }
        }
    }
    stop_processes_in_dir(g_install_dir);

    size_t pos = 16;
    uint64_t total_bytes = 0;
    for (uint32_t i = 0; i < file_count; i++) {
        if (pos + 40 > raw_size) {
            set_status(L"Error: truncated entry %u.", i);
            VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize(); return 0;
        }
        uint16_t nlen = *(uint16_t *)(raw + pos);
        uint32_t dlen = *(uint32_t *)(raw + pos + 4);
        const uint8_t *dig = raw + pos + 8;
        pos += 40;
        if (nlen == 0 || nlen > 200 || pos + nlen + dlen > raw_size) {
            set_status(L"Error: corrupt entry bounds.");
            VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize(); return 0;
        }
        const char *name8 = (const char *)(raw + pos);
        const uint8_t *fdata = raw + pos + nlen;
        pos += (size_t)nlen + (size_t)dlen;

        for (uint16_t k = 0; k < nlen; k++) {
            if (name8[k] == '/' || name8[k] == '\\' || name8[k] == ':') {
                set_status(L"Error: unsafe filename in package.");
                VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize(); return 0;
            }
        }
        wchar_t namew[256];
        int nw = MultiByteToWideChar(CP_UTF8, 0, name8, nlen, namew, 255);
        namew[nw] = 0;

        set_status(L"Verifying SHA-256 \x00B7 %ls (%u/%u)", namew, i + 1, file_count);
        if (!sha256_verify(fdata, dlen, dig)) {
            set_status(L"Error: SHA-256 mismatch on %ls.", namew);
            VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize(); return 0;
        }

        wchar_t dst[MAX_PATH];
        _snwprintf(dst, MAX_PATH, L"%ls\\%ls", g_install_dir, namew); dst[MAX_PATH - 1] = 0;
        if (!write_file_atomic(dst, fdata, dlen)) {
            set_status(L"Error: cannot write %ls (close app or run as admin).", namew);
            VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize(); return 0;
        }
        total_bytes += dlen;
        g_pct = 10 + (LONG)((i + 1) * 72 / (file_count ? file_count : 1));
    }
    VirtualFree(raw, 0, MEM_RELEASE);

    set_status(L"Registering uninstaller\x2026");
    wchar_t selfp[MAX_PATH], uninstp[MAX_PATH];
    if (GetModuleFileNameW(NULL, selfp, MAX_PATH) > 0) {
        _snwprintf(uninstp, MAX_PATH, L"%ls\\Uninstall.exe", g_install_dir);
        CopyFileW(selfp, uninstp, FALSE);
    }
    register_arp(g_install_dir, total_bytes);
    g_pct = 88;

    if (!g_no_shortcuts) {
        set_status(L"Creating Start Menu shortcuts\x2026");
        wchar_t sm[MAX_PATH] = {0};
        if (SUCCEEDED(SHGetFolderPathW(NULL, g_is_admin ? CSIDL_COMMON_PROGRAMS : CSIDL_PROGRAMS, NULL, 0, sm))) {
            wchar_t folder[MAX_PATH];
            _snwprintf(folder, MAX_PATH, L"%ls\\Necropane", sm);
            make_dirs_recursive(folder);
            static const struct { const wchar_t *name; const wchar_t *exe; const wchar_t *desc; } scs[] = {
                { L"Necropane Launcher",     L"familiar.exe",   L"Instant launcher (Alt+Space)" },
                { L"Necropane File Manager", L"vena.exe",       L"Fast tabbed file manager" },
                { L"Necropane Task Manager", L"pulse.exe",      L"Task manager & system monitor" },
                { L"Necropane Settings",     L"humours.exe",    L"14-page Windows Settings" },
                { L"Necropane Accessories",  L"chirurgeon.exe", L"Calc, Notepad, Regedit, Disks, Devices, Events, Player" },
                { L"Necropane Disk Map",     L"arteria.exe",    L"Drive treemap analyzer" },
                { L"Necropane Shortcuts",    L"sigil.exe",      L"Global keyboard shortcuts" },
                { L"Necropane Style",        L"philtre.exe",    L"Theme & glass customization" },
                { L"Necropane Topbar",       L"diadem.exe",     L"Multi-monitor desktop topbar" },
            };
            for (int k = 0; k < 9; k++) {
                wchar_t lp[MAX_PATH], tp[MAX_PATH];
                _snwprintf(lp, MAX_PATH, L"%ls\\%ls.lnk", folder, scs[k].name);
                _snwprintf(tp, MAX_PATH, L"%ls\\%ls", g_install_dir, scs[k].exe);
                create_shortcut(lp, tp, g_install_dir, scs[k].desc);
            }
        }
    }
    g_pct = 92;

    if (g_reg_subkey[0] == 0) {
        /* 1. Replace File Explorer with Vena (preserving Folder\shell\explore for Control Panel!) */
        set_explorer_replacement(g_install_dir, g_opts[0].checked);

        /* 1b. Register Bloodmoon Photo Viewer & Chirurgeon Notepad in Windows Default Apps */
        set_app_associations(g_install_dir, 1);

        /* 2. Replace Task Manager with Pulse */
        set_taskmgr_replacement(g_install_dir, g_opts[2].checked);

        /* 3. Instant Launcher & NTFS Search */
        if (g_opts[3].checked) {
            set_status(L"Enabling instant launcher and NTFS index\x2026");
            wchar_t fam[MAX_PATH]; _snwprintf(fam, MAX_PATH, L"%ls\\familiar.exe", g_install_dir);
            run_hidden(fam, L"--autostart", 5000);
            wchar_t bh[MAX_PATH]; _snwprintf(bh, MAX_PATH, L"%ls\\bloodhound.exe", g_install_dir);
            if (g_is_admin) run_hidden(bh, L"--install", 15000);
            else ShellExecuteW(g_hwnd, L"runas", bh, L"--install", g_install_dir, SW_HIDE);
        }

        /* 4. Replace Windows Taskbar & Desktop Shell (0 MB Explorer RAM; Heart supervises Diadem + Win+D/E/R; Diadem handles Win+Shift+S, PrtSc, Start, Tray & Alt+Tab!) */
        if (g_opts[1].checked) {
            set_status(L"Configuring Diadem Liquid Glass bar & desktop\x2026");
            HKEY rk = NULL;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, NULL, 0, KEY_WRITE, NULL, &rk, NULL) == ERROR_SUCCESS) {
                RegDeleteValueW(rk, L"NecropaneDiadem"); /* owned by NecropaneHeart supervisor */
                wchar_t vcmd[MAX_PATH + 24];
                _snwprintf(vcmd, MAX_PATH + 24, L"\"%ls\\vena.exe\" --desktop", g_install_dir);
                RegSetValueExW(rk, L"NecropaneDesktop", 0, REG_SZ, (const BYTE *)vcmd, (DWORD)((wcslen(vcmd) + 1) * sizeof(wchar_t)));
                wchar_t hcmd[MAX_PATH + 24];
                _snwprintf(hcmd, MAX_PATH + 24, L"\"%ls\\heart.exe\" --overlay", g_install_dir);
                RegSetValueExW(rk, L"NecropaneHeart", 0, REG_SZ, (const BYTE *)hcmd, (DWORD)((wcslen(hcmd) + 1) * sizeof(wchar_t)));
                RegCloseKey(rk);
            }
            /* Ensure HKCU Winlogon Shell is never stuck pointing at heart.exe */
            HKEY wk = NULL;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon", 0, KEY_READ | KEY_WRITE, &wk) == ERROR_SUCCESS) {
                wchar_t sh[MAX_PATH * 2] = {0}; DWORD ssz = sizeof(sh);
                if (RegQueryValueExW(wk, L"Shell", NULL, NULL, (BYTE *)sh, &ssz) == ERROR_SUCCESS && wcsstr(sh, L"heart.exe")) {
                    RegDeleteValueW(wk, L"Shell");
                }
                RegCloseKey(wk);
            }
        }
        g_pct = 97;

        /* 5. Live activation on interactive install */
        if (!g_silent) {
            HWND old_rs = FindWindowW(L"rs_launcher", NULL);
            if (old_rs) { PostMessageW(old_rs, WM_CLOSE, 0, 0); Sleep(150); }
            HWND old_fam = FindWindowW(L"familiar", NULL);
            if (old_fam) { PostMessageW(old_fam, WM_CLOSE, 0, 0); Sleep(150); }

            if (g_opts[3].checked) {
                wchar_t fam[MAX_PATH]; _snwprintf(fam, MAX_PATH, L"%ls\\familiar.exe", g_install_dir);
                ShellExecuteW(NULL, L"open", fam, NULL, g_install_dir, SW_SHOWNORMAL);
            }
            if (g_opts[1].checked) {
                wchar_t vd[MAX_PATH]; _snwprintf(vd, MAX_PATH, L"%ls\\vena.exe", g_install_dir);
                ShellExecuteW(NULL, L"open", vd, L"--desktop", g_install_dir, SW_SHOWNORMAL);
                wchar_t hrt[MAX_PATH]; _snwprintf(hrt, MAX_PATH, L"%ls\\heart.exe", g_install_dir);
                ShellExecuteW(NULL, L"open", hrt, L"--overlay", g_install_dir, SW_SHOWNORMAL);
                /* Wait briefly for Diadem bar to appear before stopping stock Explorer */
                for (int w = 0; w < 30 && !FindWindowW(L"Diadem", L"Diadem"); w++) Sleep(50);
                stop_windows_explorer_shell();
                /* Re-apply Diadem workarea cleanly after Explorer exits */
                UINT sm = RegisterWindowMessageW(L"WinRustStyleChanged");
                if (sm) SendNotifyMessageW(HWND_BROADCAST, sm, 0, 0);
            } else if (g_opts[0].checked) {
                EnumWindows(close_cabinet_cb, 0);
            }
            if (g_opts[4].checked) {
                wchar_t vena[MAX_PATH]; _snwprintf(vena, MAX_PATH, L"%ls\\vena.exe", g_install_dir);
                ShellExecuteW(NULL, L"open", vena, NULL, g_install_dir, SW_SHOWNORMAL);
            }
        }
    }

    g_pct = 100;
    set_status(L"Necropane active (%.2f MB). Alt+Space \x00B7 Win+E \x00B7 Ctrl+Shift+Esc", (double)total_bytes / (1024.0 * 1024.0));
    CoUninitialize();
    return 1;
}

static int do_uninstall_work(void) {
    g_pct = 10;
    set_status(L"Removing binaries and shortcuts\x2026");

    static const wchar_t *files[] = {
        L"arteria.exe", L"banshee.exe", L"bloodhound.exe", L"bloodmoon.exe", L"cautery.exe",
        L"chirurgeon.exe", L"crimson.exe", L"diadem.exe", L"familiar.exe", L"heart.exe",
        L"humours.exe", L"leech.exe", L"philtre.exe", L"phlebotomy.exe", L"pulse.exe",
        L"revenant.exe", L"sigil.exe", L"siren.exe", L"transfusion.exe", L"vena.exe",
        L"manifest.txt", L"NOTICE.md"
    };

    if (g_reg_subkey[0] == 0) {
        HWND hf = FindWindowW(L"familiar", NULL);
        if (hf) { PostMessageW(hf, WM_CLOSE, 0, 0); for (int w = 0; w < 15 && IsWindow(hf); w++) Sleep(50); }
        HWND hd = FindWindowW(L"Diadem", L"Diadem");
        if (hd) { PostMessageW(hd, WM_CLOSE, 0, 0); for (int w = 0; w < 30 && IsWindow(hd); w++) Sleep(50); }
        if (g_is_admin) {
            wchar_t bh[MAX_PATH]; _snwprintf(bh, MAX_PATH, L"%ls\\bloodhound.exe", g_install_dir);
            if (GetFileAttributesW(bh) != INVALID_FILE_ATTRIBUTES) run_hidden(bh, L"--uninstall", 10000);
        }
    }
    stop_processes_in_dir(g_install_dir);

    int nf = (int)(sizeof(files) / sizeof(files[0]));
    for (int i = 0; i < nf; i++) {
        wchar_t p[MAX_PATH];
        _snwprintf(p, MAX_PATH, L"%ls\\%ls", g_install_dir, files[i]);
        DeleteFileW(p);
        g_pct = 15 + (LONG)((i + 1) * 65 / nf);
    }

    if (g_reg_subkey[0] == 0) {
        int csids[2] = { CSIDL_PROGRAMS, CSIDL_COMMON_PROGRAMS };
        for (int c = 0; c < 2; c++) {
            wchar_t sm[MAX_PATH] = {0};
            if (SUCCEEDED(SHGetFolderPathW(NULL, csids[c], NULL, 0, sm))) {
                wchar_t folder[MAX_PATH], pat[MAX_PATH];
                _snwprintf(folder, MAX_PATH, L"%ls\\Necropane", sm);
                _snwprintf(pat, MAX_PATH, L"%ls\\*.lnk", folder);
                WIN32_FIND_DATAW fd;
                HANDLE hf = FindFirstFileW(pat, &fd);
                if (hf != INVALID_HANDLE_VALUE) {
                    do {
                        wchar_t f[MAX_PATH]; _snwprintf(f, MAX_PATH, L"%ls\\%ls", folder, fd.cFileName);
                        DeleteFileW(f);
                    } while (FindNextFileW(hf, &fd));
                    FindClose(hf);
                }
                RemoveDirectoryW(folder);
            }
        }
        HKEY rk = NULL;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_WRITE, &rk) == ERROR_SUCCESS) {
            RegDeleteValueW(rk, L"familiar");
            RegDeleteValueW(rk, L"NecropaneDiadem");
            RegDeleteValueW(rk, L"NecropaneDesktop");
            RegDeleteValueW(rk, L"NecropaneHeart");
            RegCloseKey(rk);
        }
        /* Restore default Windows Shell, File Explorer, and Task Manager cleanly */
        HKEY wk = NULL;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon", 0, KEY_READ | KEY_WRITE, &wk) == ERROR_SUCCESS) {
            wchar_t sh[MAX_PATH * 2] = {0}; DWORD ssz = sizeof(sh);
            if (RegQueryValueExW(wk, L"Shell", NULL, NULL, (BYTE *)sh, &ssz) == ERROR_SUCCESS && wcsstr(sh, L"heart.exe")) {
                RegDeleteValueW(wk, L"Shell");
            }
            RegCloseKey(wk);
        }
        set_explorer_replacement(g_install_dir, 0);
        set_app_associations(g_install_dir, 0);
        set_taskmgr_replacement(g_install_dir, 0);
        ensure_windows_explorer();
    }

    HKEY root = (g_reg_subkey[0] != 0 || !g_is_admin) ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
    const wchar_t *sub = g_reg_subkey[0] ? g_reg_subkey : L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Necropane";
    RegDeleteKeyW(root, sub);

    wchar_t uninstp[MAX_PATH];
    _snwprintf(uninstp, MAX_PATH, L"%ls\\Uninstall.exe", g_install_dir);
    if (!DeleteFileW(uninstp)) {
        MoveFileExW(uninstp, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    }
    if (!RemoveDirectoryW(g_install_dir)) MoveFileExW(g_install_dir, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);

    g_pct = 100;
    set_status(L"Necropane has been removed.");
    return 1;
}

static DWORD WINAPI worker_thread(LPVOID unused) {
    (void)unused;
    int ok = g_uninstall ? do_uninstall_work() : do_install_work();
    g_done_ok = ok;
    if (g_hwnd) PostMessageW(g_hwnd, WM_INSTALL_MSG, (WPARAM)ok, 0);
    return 0;
}

static void browse_folder(HWND h) {
    BROWSEINFOW bi; ZeroMemory(&bi, sizeof(bi));
    bi.hwndOwner = h;
    bi.lpszTitle = L"Select installation folder";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        wchar_t path[MAX_PATH];
        if (SHGetPathFromIDListW(pidl, path)) {
            wcsncpy(g_install_dir, path, MAX_PATH - 1); g_install_dir[MAX_PATH - 1] = 0;
            InvalidateRect(h, NULL, FALSE);
        }
        CoTaskMemFree((void *)pidl);
    }
}

static int pt_in(RECT r, int x, int y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }

static int hit_test(int x, int y) {
    if (pt_in(close_btn_rc(), x, y)) return 4;
    if (pt_in(min_btn_rc(), x, y)) return 5;
    if (pt_in(primary_btn_rc(), x, y)) return 1;
    if (!g_uninstall && g_state == ST_READY && pt_in(browse_btn_rc(), x, y)) return 2;
    if (!g_has_vcrt && pt_in(vcrt_btn_rc(), x, y)) return 3;
    if (!g_uninstall && g_state == ST_READY) {
        for (int i = 0; i < g_opt_count; i++) {
            if (x >= g_opts[i].x && x < g_opts[i].r && y >= g_opts[i].y && y < g_opts[i].d) return 10 + i;
        }
    }
    return 0;
}

static LRESULT CALLBACK wnd_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) { paint_window(h); return 0; }
    if (m == WM_TIMER && w == TIMER_ANIM) {
        g_phase += 0.055f;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (m == WM_INSTALL_MSG) {
        g_state = (w != 0) ? ST_DONE : ST_ERROR;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (m == WM_MOUSEMOVE) {
        int x = (int)(short)LOWORD(l), y = (int)(short)HIWORD(l);
        int nh = hit_test(x, y);
        if (nh != g_hot) { g_hot = nh; InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    if (m == WM_SETCURSOR && LOWORD(l) == HTCLIENT) {
        SetCursor(LoadCursorW(NULL, g_hot != 0 ? IDC_HAND : IDC_ARROW));
        return TRUE;
    }
    if (m == WM_LBUTTONDOWN) {
        int x = (int)(short)LOWORD(l), y = (int)(short)HIWORD(l);
        int hit = hit_test(x, y);
        if (hit == 4) { if (g_state != ST_RUNNING) DestroyWindow(h); return 0; }
        if (hit == 5) { ShowWindow(h, SW_MINIMIZE); return 0; }
        if (hit == 2) { browse_folder(h); return 0; }
        if (hit == 3) {
            ShellExecuteW(h, L"open", L"https://aka.ms/vs/17/release/vc_redist.x64.exe", NULL, NULL, SW_SHOWNORMAL);
            return 0;
        }
        if (hit >= 10 && hit < 10 + g_opt_count) {
            g_opts[hit - 10].checked = !g_opts[hit - 10].checked;
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (hit == 1) {
            if (g_state == ST_DONE) { DestroyWindow(h); return 0; }
            if (g_state == ST_READY || g_state == ST_ERROR) {
                g_state = ST_RUNNING; g_pct = 2;
                HANDLE th = CreateThread(NULL, 0, worker_thread, NULL, 0, NULL);
                if (th) CloseHandle(th);
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        }
        if (y < px(88) || x < px(RAIL_W)) {
            ReleaseCapture();
            SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        return 0;
    }
    if (m == WM_KEYDOWN && w == VK_ESCAPE && g_state != ST_RUNNING) {
        DestroyWindow(h);
        return 0;
    }
    if (m == WM_DESTROY) {
        KillTimer(h, TIMER_ANIM);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void parse_cli(void) {
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return;
    for (int i = 1; i < argc; i++) {
        if (wcscmp(argv[i], L"--uninstall") == 0) g_uninstall = 1;
        else if (wcscmp(argv[i], L"--no-shortcuts") == 0) g_no_shortcuts = 1;
        else if (wcscmp(argv[i], L"--silent") == 0) g_silent = 1;
        else if (wcscmp(argv[i], L"--demo-progress") == 0) g_demo = 1;
        else if (wcscmp(argv[i], L"--dir") == 0 && i + 1 < argc) {
            wcsncpy(g_install_dir, argv[++i], MAX_PATH - 1); g_install_dir[MAX_PATH - 1] = 0;
        } else if (wcscmp(argv[i], L"--reg") == 0 && i + 1 < argc) {
            wcsncpy(g_reg_subkey, argv[++i], 255); g_reg_subkey[255] = 0;
        }
    }
    LocalFree(argv);
}

static void schedule_self_delete_if_uninstalled(void) {
    if (!g_uninstall || !g_done_ok) return;
    wchar_t selfp[MAX_PATH] = {0}, uninstp[MAX_PATH] = {0};
    _snwprintf(uninstp, MAX_PATH, L"%ls\\Uninstall.exe", g_install_dir);
    if (GetModuleFileNameW(NULL, selfp, MAX_PATH) > 0 && _wcsicmp(selfp, uninstp) == 0) {
        wchar_t cmd[MAX_PATH * 3 + 128];
        _snwprintf(cmd, MAX_PATH * 3 + 128,
            L"cmd.exe /c \"ping 127.0.0.1 -n 2 >nul & del /f /q \"%ls\" & rmdir \"%ls\"\"",
            uninstp, g_install_dir);
        STARTUPINFOW si; ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
        PROCESS_INFORMATION pi; ZeroMemory(&pi, sizeof(pi));
        if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, L"C:\\", &si, &pi)) {
            CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
        }
    }
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    InitializeCriticalSection(&g_cs);

    typedef BOOL (WINAPI *PFN_SetDef)(DWORD);
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    if (k32) {
        PFN_SetDef pSet = (PFN_SetDef)GetProcAddress(k32, "SetDefaultDllDirectories");
        if (pSet) pSet(0x00001000u);
    }
    HeapSetInformation(NULL, HeapEnableTerminationOnCorruption, NULL, 0);

    BOOL admin = FALSE;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID sid = NULL;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &sid)) {
        CheckTokenMembership(NULL, sid, &admin);
        FreeSid(sid);
    }
    g_is_admin = admin ? 1 : 0;

    wchar_t vcp[MAX_PATH];
    GetSystemDirectoryW(vcp, MAX_PATH);
    wcsncat(vcp, L"\\vcruntime140.dll", MAX_PATH - wcslen(vcp) - 1);
    g_has_vcrt = (GetFileAttributesW(vcp) != INVALID_FILE_ATTRIBUTES) ? 1 : 0;

    parse_cli();

    if (g_install_dir[0] == 0) {
        if (g_is_admin) {
            wchar_t pf[MAX_PATH] = {0};
            if (GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH) > 0)
                _snwprintf(g_install_dir, MAX_PATH, L"%ls\\Necropane", pf);
        }
        if (g_install_dir[0] == 0) {
            wchar_t la[MAX_PATH] = {0};
            if (GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH) > 0)
                _snwprintf(g_install_dir, MAX_PATH, L"%ls\\Programs\\Necropane", la);
            else wcscpy(g_install_dir, L"C:\\Necropane");
        }
    }

    g_opts[0].checked = 1; g_opts[0].title = L"Replace File Explorer with Vena";
    g_opts[0].sub   = L"Open folders, drives, and Win+E in Necropane Vena";
    g_opts[1].checked = 1; g_opts[1].title = L"Replace Taskbar & Desktop (0 MB Explorer)";
    g_opts[1].sub   = L"Diadem Liquid Glass bar + Vena desktop + native Win+Shift+S";
    g_opts[2].checked = 1; g_opts[2].title = L"Replace Task Manager with Pulse";
    g_opts[2].sub   = L"Open Necropane Pulse on Ctrl+Shift+Esc and taskmgr.exe";
    g_opts[3].checked = 1; g_opts[3].title = L"Instant Launcher & NTFS Search";
    g_opts[3].sub   = L"Alt+Space / Win+S via familiar + bloodhound (~14 ms)";
    g_opts[4].checked = 1; g_opts[4].title = L"Open Necropane when done";
    g_opts[4].sub   = L"Open Vena file manager immediately after installation";

    if (g_uninstall) {
        set_status(L"Ready to remove from %ls.", g_install_dir);
    } else if (g_demo) {
        g_state = ST_RUNNING;
        set_status(L"Verifying SHA-256 \x00B7 vena.exe (14/20)");
    }

    if (g_silent) {
        int ok = g_uninstall ? do_uninstall_work() : do_install_work();
        g_done_ok = ok;
        DeleteCriticalSection(&g_cs);
        schedule_self_delete_if_uninstalled();
        return ok ? 0 : 1;
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    WNDCLASSW wc; ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"NecropaneSetup";
    RegisterClassW(&wc);

    HDC sdc = GetDC(NULL);
    g_dpi = sdc ? GetDeviceCaps(sdc, LOGPIXELSX) : 96;
    if (sdc) ReleaseDC(NULL, sdc);
    init_fonts();

    int ww = px(WIN_W), wh = px(WIN_H);
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;

    g_hwnd = CreateWindowExW(
        WS_EX_APPWINDOW, L"NecropaneSetup", L"Necropane Setup",
        WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
        sx, sy, ww, wh, NULL, NULL, inst, NULL
    );
    if (!g_hwnd) return 1;

    typedef HRESULT (WINAPI *PFN_DwmSet)(HWND, DWORD, LPCVOID, DWORD);
    HMODULE dwm = LoadLibraryExW(L"dwmapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (dwm) {
        PFN_DwmSet pDwm = (PFN_DwmSet)GetProcAddress(dwm, "DwmSetWindowAttribute");
        if (pDwm) {
            DWORD corner = 2; /* DWMWCP_ROUND */
            DWORD bcol = COL_HAIRLINE;
            pDwm(g_hwnd, 33, &corner, sizeof(corner));
            pDwm(g_hwnd, 34, &bcol, sizeof(bcol));
        }
        FreeLibrary(dwm);
    }

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    SetTimer(g_hwnd, TIMER_ANIM, 33, NULL);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_mold && g_mdc) SelectObject(g_mdc, g_mold);
    if (g_mbmp) DeleteObject(g_mbmp);
    if (g_mdc) DeleteDC(g_mdc);
    DeleteCriticalSection(&g_cs);

    schedule_self_delete_if_uninstalled();
    return 0;
}
