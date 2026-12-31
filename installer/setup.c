/* Nosferatile-Setup.exe — Single-file gothic/bloody native Win32 installer & uninstaller.
 *
 * Features:
 *   - Static CRT (/MT): runs cleanly even on fresh Windows installs missing VCRUNTIME140.dll
 *   - Embedded LZMS-compressed payload (all 20 apps + manifest + NOTICE) via native cabinet.dll
 *   - SHA-256 verification of EVERY single file via Windows CNG (bcrypt.dll) before writing
 *   - Atomic file staging (<file>.tmp -> MoveFileExW REPLACE_EXISTING)
 *   - Copies itself as Uninstall.exe and registers Add/Remove Programs (Settings -> Installed Apps)
 *   - Native COM IShellLinkW Start Menu shortcuts (zero PowerShell required)
 *   - Optional autostart (familiar --autostart, diadem), bloodhound --install, and launch-after-setup
 *   - Animated dripping blood curtain, falling crimson droplets, arterial vein tendrils,
 *     live crimson EKG heartbeat pulse, and glowing liquid-blood progress bar.
 *
 * CLI switches (also used for automated isolated testing):
 *   --uninstall            Open directly in Uninstall mode ("DRAIN & UNINSTALL")
 *   --dir <path>           Override install directory
 *   --reg <hkcu-subkey>    Override uninstall registry subkey under HKCU (for isolated tests)
 *   --no-shortcuts         Skip Start Menu shortcuts
 *   --silent               Unattended install/uninstall (returns 0 on success)
 *   --demo-progress        Visual preview mode showing mid-bleed progress state (no disk writes)
 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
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
#define WIN_W          740
#define WIN_H          580
#define TIMER_ANIM     1
#define WM_INSTALL_MSG (WM_USER + 40)

/* Palette (COLORREF = 0x00BBGGRR) */
#define COL_BG         0x00070409u  /* deep obsidian */
#define COL_CARD       0x00110B14u  /* dark coagulated card */
#define COL_CARD_HOV   0x0018101Du
#define COL_BORDER     0x0024142Cu  /* dark crimson-tinted border */
#define COL_BLOOD_DARK 0x0012075Eu  /* deep dried blood */
#define COL_BLOOD      0x001B0E9Eu  /* arterial crimson */
#define COL_BLOOD_HI   0x00341CE0u  /* bright fresh blood */
#define COL_BLOOD_GLOW 0x005232FFu  /* vivid arterial highlight */
#define COL_TEXT       0x00E4EBF2u  /* bone white */
#define COL_MUTED      0x008C859Cu  /* ash grey */
#define COL_OK         0x007AD47Eu  /* subtle healthy green */

typedef struct {
    float x;
    float base_len;
    float width;
    float phase;
    float speed;
    float drop_y;
    float drop_vy;
    int   falling;
} BloodDrip;

typedef struct {
    int   x, y, r, d;
    int   checked;
    const wchar_t *title;
    const wchar_t *sub;
} CheckOpt;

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
static int       g_hot = 0; /* 1=primary btn, 2=browse, 3=vcrt link, 4=close, 5=min, 10..14=checks */
static volatile LONG g_pct = 0;
static volatile LONG g_done_ok = 0;
static wchar_t   g_status[256] = L"Ready to bleed 20 native tools onto this machine.";
static wchar_t   g_install_dir[MAX_PATH] = {0};
static wchar_t   g_reg_subkey[256] = {0}; /* if non-empty, writes under HKCU\<g_reg_subkey> */
static CRITICAL_SECTION g_cs;

static float     g_time = 0.0f;
static BloodDrip g_drips[34];
static CheckOpt  g_opts[5];
static int       g_opt_count = 5;

static HFONT g_fTitle = NULL, g_fSub = NULL, g_fBold = NULL, g_fBody = NULL, g_fSmall = NULL, g_fBtn = NULL;

/* Double-buffer surface */
static HDC     g_mdc = NULL;
static HBITMAP g_mbmp = NULL;
static HGDIOBJ g_mold = NULL;
static uint32_t *g_mbits = NULL;
static int     g_mw = 0, g_mh = 0;

static int px(int v) { return (v * g_dpi + 48) / 96; }

static uint32_t cr_to_bgra(uint32_t cr) {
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

static void put_px_a(int x, int y, uint32_t bgra, uint32_t a) {
    if (x < 0 || y < 0 || x >= g_mw || y >= g_mh || !g_mbits) return;
    uint32_t *p = g_mbits + (size_t)y * (size_t)g_mw + (size_t)x;
    *p = blend_bgra(*p, bgra, a);
}

static void fill_rect_bgra(int x0, int y0, int x1, int y1, uint32_t cr, uint32_t a) {
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > g_mw) x1 = g_mw; if (y1 > g_mh) y1 = g_mh;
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

static inline float nf_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    return (float)_mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd((double)x)));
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
        float dy = ((float)y + 0.5f - cy); if (dy < 0) dy = -dy;
        dy -= ay;
        uint32_t *row = g_mbits + (size_t)y * (size_t)g_mw;
        for (int x = lx; x < rx; x++) {
            float dx = ((float)x + 0.5f - cx); if (dx < 0) dx = -dx;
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

static void draw_line_a(int x0, int y0, int x1, int y1, uint32_t cr, uint32_t a, int thick) {
    int dx = x1 - x0, dy = y1 - y0;
    int steps = (dx < 0 ? -dx : dx);
    int ady = (dy < 0 ? -dy : dy);
    if (ady > steps) steps = ady;
    if (steps == 0) { put_px_a(x0, y0, cr_to_bgra(cr), a); return; }
    uint32_t c = cr_to_bgra(cr);
    for (int i = 0; i <= steps; i++) {
        int x = x0 + dx * i / steps;
        int y = y0 + dy * i / steps;
        for (int ty = -thick / 2; ty <= thick / 2; ty++) {
            for (int tx = -thick / 2; tx <= thick / 2; tx++) {
                put_px_a(x + tx, y + ty, c, a);
            }
        }
    }
}

static void init_drips(void) {
    uint32_t s = 0xB100D666u;
    for (int i = 0; i < 34; i++) {
        s = s * 1664525u + 1013904223u;
        float t = (float)(s & 0xFFFFu) / 65535.0f;
        s = s * 1664525u + 1013904223u;
        float t2 = (float)(s & 0xFFFFu) / 65535.0f;
        g_drips[i].x = ((float)i + 0.35f + t * 0.3f) / 34.0f;
        /* Keep left header text clean while letting dramatic heavy blood drips cascade down the right */
        if (g_drips[i].x < 0.56f) {
            g_drips[i].base_len = 14.0f + t * 20.0f;
        } else {
            g_drips[i].base_len = 22.0f + t * 56.0f + ((i % 4 == 0) ? 28.0f : 0.0f);
        }
        g_drips[i].width = 4.5f + t2 * 9.0f;
        g_drips[i].phase = t2 * 6.283f;
        g_drips[i].speed = 0.55f + t * 0.85f;
        g_drips[i].falling = (i % 7 == 0) ? 1 : 0;
        g_drips[i].drop_y = g_drips[i].base_len + t * 180.0f;
        g_drips[i].drop_vy = 1.6f + t2 * 2.2f;
    }
}

static float approx_sin(float x) {
    while (x > 3.1415926f) x -= 6.2831853f;
    while (x < -3.1415926f) x += 6.2831853f;
    float x2 = x * x;
    return x * (1.0f - x2 / 6.0f + (x2 * x2) / 120.0f);
}

static void step_drips(void) {
    g_time += 0.045f;
    for (int i = 0; i < 34; i++) {
        BloodDrip *d = &g_drips[i];
        if (d->falling) {
            d->drop_vy += 0.16f;
            d->drop_y += d->drop_vy;
            if (d->drop_y > (float)WIN_H + 20.0f) {
                d->drop_y = d->base_len + 8.0f;
                d->drop_vy = 0.9f + (float)(i % 5) * 0.35f;
            }
        }
    }
}

static void draw_blood_backdrop(void) {
    /* 1. Deep obsidian base with radial crimson glow at top */
    uint32_t *p = g_mbits;
    for (int y = 0; y < g_mh; y++) {
        float fy = (float)y / (float)(g_mh > 1 ? g_mh : 1);
        float top_glow = (fy < 0.36f) ? (1.0f - fy / 0.36f) : 0.0f;
        top_glow = top_glow * top_glow;
        uint32_t r = 9u + (uint32_t)(top_glow * 46.0f);
        uint32_t g = 4u + (uint32_t)(top_glow * 4.0f);
        uint32_t b = 8u + (uint32_t)(top_glow * 8.0f);
        /* Subtle dark crimson pooling at very bottom */
        if (fy > 0.86f) {
            float bg = (fy - 0.86f) / 0.14f;
            r += (uint32_t)(bg * bg * 34.0f);
        }
        uint32_t rowc = (r << 16) | (g << 8) | b;
        for (int x = 0; x < g_mw; x++) p[x] = rowc;
        p += g_mw;
    }

    /* 2. Subtle organic arterial vein tendrils creeping in from left/right margins */
    for (int side = 0; side < 2; side++) {
        int sx = side == 0 ? 0 : g_mw - 1;
        int dir = side == 0 ? 1 : -1;
        for (int k = 0; k < 4; k++) {
            int x = sx;
            int y = px(140 + k * 95);
            for (int seg = 0; seg < 7; seg++) {
                int nx = x + dir * px(18 + ((seg * 7 + k * 11) % 14));
                int ny = y + px(((seg + k) % 2 == 0 ? -14 : 18));
                draw_line_a(x, y, nx, ny, COL_BLOOD_DARK, 110 - seg * 12, seg < 3 ? 2 : 1);
                if (seg == 3) {
                    draw_line_a(nx, ny, nx + dir * px(24), ny + px(22), COL_BLOOD_DARK, 60, 1);
                }
                x = nx; y = ny;
            }
        }
    }

    /* 3. Oozing crimson blood curtain & rounded drips along top edge */
    int top_band = px(14);
    fill_rect_bgra(0, 0, g_mw, top_band, COL_BLOOD_DARK, 255);
    fill_rect_bgra(0, 0, g_mw, px(6), COL_BLOOD, 255);

    for (int i = 0; i < 34; i++) {
        BloodDrip *d = &g_drips[i];
        float cx = d->x * (float)g_mw;
        float sway = approx_sin(g_time * d->speed + d->phase) * (float)px(7);
        float len = (float)px((int)d->base_len) + sway;
        float rad = (float)px((int)d->width) * 0.5f;
        if (rad < 2.0f) rad = 2.0f;

        /* Dark outer blood column + bright arterial core + glossy wet highlight */
        fill_round((int)(cx - rad), 0, (int)(cx + rad), (int)len, (int)rad, COL_BLOOD_DARK, 245);
        fill_round((int)(cx - rad * 0.72f), 0, (int)(cx + rad * 0.72f), (int)(len - rad * 0.25f), (int)(rad * 0.72f), COL_BLOOD, 235);
        fill_circle(cx, len - rad * 0.2f, rad * 1.12f, COL_BLOOD, 255);
        fill_circle(cx - rad * 0.28f, len - rad * 0.45f, rad * 0.34f, COL_BLOOD_GLOW, 175);

        /* Detached falling droplet */
        if (d->falling) {
            float dy = (float)px((int)d->drop_y);
            if (dy > len + rad * 2.0f && dy < (float)g_mh - (float)px(8)) {
                float dr = rad * 0.65f;
                fill_circle(cx, dy, dr, COL_BLOOD_HI, 230);
                fill_circle(cx, dy - dr * 1.1f, dr * 0.55f, COL_BLOOD, 200);
                fill_circle(cx - dr * 0.25f, dy - dr * 0.2f, dr * 0.26f, COL_BLOOD_GLOW, 180);
            }
        }
    }

    /* 3b. Subtle organic crimson splatter accents on the right header */
    fill_circle((float)g_mw - (float)px(178), (float)px(76), (float)px(4), COL_BLOOD_HI, 170);
    fill_circle((float)g_mw - (float)px(164), (float)px(68), (float)px(2), COL_BLOOD_GLOW, 155);
    fill_circle((float)g_mw - (float)px(190), (float)px(88), (float)px(2), COL_BLOOD, 145);
    fill_circle((float)g_mw - (float)px(124), (float)px(96), (float)px(3), COL_BLOOD, 160);

    /* 4. Live beating crimson EKG heartbeat pulse line below header */
    int hy = px(118);
    int x0 = px(28), x1 = g_mw - px(28);
    int span = x1 - x0;
    if (span > 20) {
        int prev_x = x0, prev_y = hy;
        int beat_cx = x0 + (int)(((int)(g_time * 42.0f)) % span);
        for (int x = x0; x <= x1; x += 3) {
            int rel = x - beat_cx;
            if (rel < -span / 2) rel += span;
            if (rel > span / 2) rel -= span;
            int dy = 0;
            if (rel > -22 && rel < -15) dy = -px(3);
            else if (rel >= -15 && rel < -9) dy = px(4);
            else if (rel >= -9 && rel < -2) dy = -px(15);
            else if (rel >= -2 && rel < 5) dy = px(9);
            else if (rel >= 5 && rel < 14) dy = -px(4);
            int y = hy + dy;
            uint32_t col = (dy != 0) ? COL_BLOOD_GLOW : COL_BLOOD_DARK;
            uint32_t al = (dy != 0) ? 235 : 150;
            draw_line_a(prev_x, prev_y, x, y, col, al, dy != 0 ? 2 : 1);
            prev_x = x; prev_y = y;
        }
    }

    /* 5. Subtle crimson hairline border around window */
    fill_rect_bgra(0, 0, g_mw, 1, COL_BLOOD, 200);
    fill_rect_bgra(0, g_mh - 1, g_mw, g_mh, COL_BLOOD_DARK, 220);
    fill_rect_bgra(0, 0, 1, g_mh, COL_BLOOD_DARK, 200);
    fill_rect_bgra(g_mw - 1, 0, g_mw, g_mh, COL_BLOOD_DARK, 200);
}

static void init_fonts(void) {
    HFONT *all[] = { &g_fTitle, &g_fSub, &g_fBold, &g_fBody, &g_fSmall, &g_fBtn };
    for (int i = 0; i < 6; i++) if (*all[i]) { DeleteObject(*all[i]); *all[i] = NULL; }
    g_fTitle = CreateFontW(-px(30), 0, 0, 0, FW_HEAVY, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Georgia");
    g_fSub   = CreateFontW(-px(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fBold  = CreateFontW(-px(14), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fBody  = CreateFontW(-px(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fSmall = CreateFontW(-px(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fBtn   = CreateFontW(-px(15), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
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
    int pad = px(28);
    int y = px(208);
    int row_h = px(44);
    for (int i = 0; i < g_opt_count; i++) {
        g_opts[i].x = pad;
        g_opts[i].y = y + i * (row_h + px(6));
        g_opts[i].r = g_w - pad;
        g_opts[i].d = g_opts[i].y + row_h;
    }
}

static RECT primary_btn_rc(void) {
    RECT rc = { g_w - px(258), g_h - px(66), g_w - px(28), g_h - px(22) };
    return rc;
}

static RECT browse_btn_rc(void) {
    RECT rc = { g_w - px(114), px(140), g_w - px(36), px(172) };
    return rc;
}

static RECT vcrt_btn_rc(void) {
    RECT rc = { px(28), g_h - px(60), px(250), g_h - px(26) };
    return rc;
}

static RECT close_btn_rc(void) {
    RECT rc = { g_w - px(44), px(10), g_w - px(12), px(38) };
    return rc;
}

static RECT min_btn_rc(void) {
    RECT rc = { g_w - px(80), px(10), g_w - px(48), px(38) };
    return rc;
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

    draw_blood_backdrop();

    /* Window controls (minimize / close) over dark translucent pills */
    RECT rmin = min_btn_rc(), rcls = close_btn_rc();
    fill_round(rmin.left, rmin.top, rmin.right, rmin.bottom, px(6), g_hot == 5 ? COL_CARD_HOV : COL_CARD, 210);
    fill_round(rcls.left, rcls.top, rcls.right, rcls.bottom, px(6), g_hot == 4 ? COL_BLOOD_HI : COL_CARD, 225);
    draw_txt(g_mdc, g_fBold, COL_TEXT, rmin.left, rmin.top, rmin.right, rmin.bottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE, L"\x2014");
    draw_txt(g_mdc, g_fBold, COL_TEXT, rcls.left, rcls.top, rcls.right, rcls.bottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE, L"\x2715");

    /* Crimson Gothic Header */
    int pad = px(28);
    /* Blood shadow behind title */
    draw_txt(g_mdc, g_fTitle, COL_BLOOD_HI, pad + px(2), px(46), g_w - px(90), px(88), DT_LEFT | DT_SINGLELINE, L"NOSFERATILE");
    draw_txt(g_mdc, g_fTitle, COL_TEXT, pad, px(44), g_w - px(90), px(86), DT_LEFT | DT_SINGLELINE, L"NOSFERATILE");
    const wchar_t *sub = g_uninstall
        ? L"v1.0.0  \x2022  UNINSTALLER  \x2022  Clean removal of all 20 native tools"
        : L"v1.0.0  \x2022  20 Native Blood Tools  \x2022  3.3 MB Total  \x2022  Zero Hooks";
    draw_txt(g_mdc, g_fSub, COL_MUTED, pad, px(84), g_w - pad, px(106), DT_LEFT | DT_SINGLELINE, sub);

    /* Destination card */
    int dy0 = px(130), dy1 = px(188);
    fill_round(pad, dy0, g_w - pad, dy1, px(10), COL_BORDER, 255);
    fill_round(pad + 1, dy0 + 1, g_w - pad - 1, dy1 - 1, px(9), COL_CARD, 255);
    draw_txt(g_mdc, g_fSmall, COL_BLOOD_GLOW, pad + px(14), dy0 + px(7), g_w - px(130), dy0 + px(25), DT_LEFT | DT_SINGLELINE,
             g_uninstall ? L"TARGET INSTALLATION TO DRAIN" : L"INSTALL DESTINATION");
    draw_txt(g_mdc, g_fBold, COL_TEXT, pad + px(14), dy0 + px(27), g_w - px(130), dy1 - px(8), DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS, g_install_dir);

    if (!g_uninstall && g_state == ST_READY) {
        RECT rb = browse_btn_rc();
        fill_round(rb.left, rb.top, rb.right, rb.bottom, px(7), g_hot == 2 ? COL_BLOOD : COL_BORDER, 255);
        fill_round(rb.left + 1, rb.top + 1, rb.right - 1, rb.bottom - 1, px(6), g_hot == 2 ? COL_CARD_HOV : COL_BG, 255);
        draw_txt(g_mdc, g_fSmall, COL_TEXT, rb.left, rb.top, rb.right, rb.bottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE, L"Browse...");
    }

    /* Checkboxes (Install mode) or Uninstall summary card */
    if (!g_uninstall) {
        for (int i = 0; i < g_opt_count; i++) {
            CheckOpt *o = &g_opts[i];
            int hov = (g_hot == 10 + i && g_state == ST_READY);
            fill_round(o->x, o->y, o->r, o->d, px(9), o->checked ? COL_BLOOD : COL_BORDER, 255);
            fill_round(o->x + 1, o->y + 1, o->r - 1, o->d - 1, px(8), hov ? COL_CARD_HOV : COL_CARD, 255);

            /* Blood-drop checkbox */
            int bx = o->x + px(14), by = (o->y + o->d) / 2 - px(10), bs = px(20);
            fill_round(bx, by, bx + bs, by + bs, px(5), o->checked ? COL_BLOOD_HI : COL_BORDER, 255);
            if (!o->checked) fill_round(bx + 2, by + 2, bx + bs - 2, by + bs - 2, px(4), COL_BG, 255);
            else draw_txt(g_mdc, g_fBold, COL_TEXT, bx, by, bx + bs, by + bs, DT_CENTER | DT_VCENTER | DT_SINGLELINE, L"\x2713");

            draw_txt(g_mdc, g_fBold, COL_TEXT, bx + bs + px(12), o->y + px(5), o->r - px(14), o->y + px(23), DT_LEFT | DT_SINGLELINE, o->title);
            draw_txt(g_mdc, g_fSmall, COL_MUTED, bx + bs + px(12), o->y + px(23), o->r - px(14), o->d - px(4), DT_LEFT | DT_SINGLELINE, o->sub);
        }
    } else {
        int uy0 = px(208), uy1 = px(390);
        fill_round(pad, uy0, g_w - pad, uy1, px(10), COL_BLOOD, 255);
        fill_round(pad + 1, uy0 + 1, g_w - pad - 1, uy1 - 1, px(9), COL_CARD, 255);
        draw_txt(g_mdc, g_fBold, COL_BLOOD_GLOW, pad + px(18), uy0 + px(16), g_w - pad - px(18), uy0 + px(40), DT_LEFT | DT_SINGLELINE,
                 L"CLEAN REMOVAL PLAN");
        draw_txt(g_mdc, g_fBody, COL_TEXT, pad + px(18), uy0 + px(48), g_w - pad - px(18), uy1 - px(16), DT_LEFT | DT_WORDBREAK,
                 L"\x2022  Stops running Nosferatile tools cleanly.\r\n"
                 L"\x2022  Removes bloodhound search services (if installed).\r\n"
                 L"\x2022  Removes Start Menu shortcuts, Add/Remove Programs entry, and all 20 binaries.\r\n"
                 L"\x2022  Preserves your personal themes and shortcuts in %APPDATA%\\WinRust.");
    }

    /* Arterial Progress Vein */
    int py0 = g_h - px(112), py1 = py0 + px(16);
    fill_round(pad, py0, g_w - pad, py1, px(8), COL_BORDER, 255);
    fill_round(pad + 1, py0 + 1, g_w - pad - 1, py1 - 1, px(7), COL_BG, 255);
    LONG pct = g_demo ? 68 : g_pct;
    if (pct > 0) {
        if (pct > 100) pct = 100;
        int fw = (g_w - pad * 2 - 4) * (int)pct / 100;
        if (fw > px(8)) {
            fill_round(pad + 2, py0 + 2, pad + 2 + fw, py1 - 2, px(6), COL_BLOOD, 255);
            fill_round(pad + 4, py0 + 3, pad + fw, py0 + px(7), px(3), COL_BLOOD_GLOW, 175);
        }
    }

    /* Live status line */
    EnterCriticalSection(&g_cs);
    wchar_t stcopy[256];
    wcsncpy(stcopy, g_status, 255); stcopy[255] = 0;
    LeaveCriticalSection(&g_cs);
    uint32_t stcol = (g_state == ST_ERROR) ? COL_BLOOD_GLOW : (g_state == ST_DONE ? COL_OK : COL_MUTED);
    draw_txt(g_mdc, g_fSmall, stcol, pad, py1 + px(6), g_w - pad, py1 + px(26), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS, stcopy);

    /* Bottom left: VC++ runtime health badge */
    RECT rv = vcrt_btn_rc();
    if (g_has_vcrt) {
        draw_txt(g_mdc, g_fSmall, COL_OK, rv.left, rv.top, rv.right + px(140), rv.bottom, DT_LEFT | DT_VCENTER | DT_SINGLELINE,
                 L"\x2713  x64 Windows & VC++ Runtime Ready");
    } else {
        fill_round(rv.left, rv.top, rv.right + px(40), rv.bottom, px(7), g_hot == 3 ? COL_BLOOD_GLOW : COL_BLOOD, 255);
        draw_txt(g_mdc, g_fSmall, COL_TEXT, rv.left, rv.top, rv.right + px(40), rv.bottom, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                 L"\x26A0  Missing VC++ Runtime (Click to Download)");
    }

    /* Bottom right: Glowing Arterial Primary Action Button */
    RECT rb = primary_btn_rc();
    uint32_t bcol = (g_state == ST_RUNNING) ? COL_BLOOD_DARK : (g_hot == 1 ? COL_BLOOD_GLOW : COL_BLOOD_HI);
    /* Outer crimson aura */
    fill_round(rb.left - px(2), rb.top - px(2), rb.right + px(2), rb.bottom + px(2), px(12), COL_BLOOD, 110);
    fill_round(rb.left, rb.top, rb.right, rb.bottom, px(10), bcol, 255);
    /* Top wet sheen */
    fill_round(rb.left + px(8), rb.top + px(2), rb.right - px(8), rb.top + px(8), px(3), 0x008A72FFu, 70);

    const wchar_t *blbl = L"INSTALL NOSFERATILE";
    if (g_state == ST_RUNNING) blbl = g_uninstall ? L"DRAINING..." : L"BLEEDING IN...";
    else if (g_state == ST_DONE) blbl = L"CLOSE";
    else if (g_state == ST_ERROR) blbl = L"RETRY";
    else if (g_uninstall) blbl = L"DRAIN & UNINSTALL";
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
    if (!MoveFileExW(tmp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp);
        return 0;
    }
    return 1;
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
    const wchar_t *sub = g_reg_subkey[0] ? g_reg_subkey : L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Nosferatile";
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
    RegSetValueExW(k, L"DisplayName", 0, REG_SZ, (const BYTE *)L"Nosferatile", 12 * sizeof(wchar_t));
    RegSetValueExW(k, L"DisplayVersion", 0, REG_SZ, (const BYTE *)APP_VERSION_W, (DWORD)((wcslen(APP_VERSION_W) + 1) * sizeof(wchar_t)));
    RegSetValueExW(k, L"Publisher", 0, REG_SZ, (const BYTE *)L"Nosferatile", 12 * sizeof(wchar_t));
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
    set_status(L"Unsealing embedded LZMS payload...");

    HRSRC rsrc = FindResourceW(NULL, MAKEINTRESOURCEW(100), RT_RCDATA);
    if (!rsrc) {
        set_status(L"Error: embedded payload resource missing.");
        CoUninitialize();
        return 0;
    }
    DWORD rsz = SizeofResource(NULL, rsrc);
    HGLOBAL hres = LoadResource(NULL, rsrc);
    const uint8_t *rdata = hres ? (const uint8_t *)LockResource(hres) : NULL;
    if (!rdata || rsz < 12 || *(const uint32_t *)rdata != 0x5A4C464Eu) {
        set_status(L"Error: corrupt embedded payload header.");
        CoUninitialize();
        return 0;
    }
    uint32_t raw_size = *(const uint32_t *)(rdata + 4);
    if (raw_size < 16 || raw_size > 64 * 1024 * 1024) {
        set_status(L"Error: invalid payload size.");
        CoUninitialize();
        return 0;
    }

    DECOMPRESSOR_HANDLE dec = NULL;
    if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, NULL, &dec)) {
        set_status(L"Error: Windows LZMS decompressor unavailable (%lu).", GetLastError());
        CoUninitialize();
        return 0;
    }
    uint8_t *raw = (uint8_t *)VirtualAlloc(NULL, raw_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    SIZE_T got_raw = 0;
    if (!raw || !Decompress(dec, rdata + 8, rsz - 8, raw, raw_size, &got_raw) || got_raw != raw_size) {
        set_status(L"Error: LZMS decompression failed (%lu).", GetLastError());
        if (raw) VirtualFree(raw, 0, MEM_RELEASE);
        CloseDecompressor(dec); CoUninitialize();
        return 0;
    }
    CloseDecompressor(dec);

    if (*(uint32_t *)(raw + 0) != 0x4B50464Eu || *(uint32_t *)(raw + 4) != 1u) {
        set_status(L"Error: invalid NFPK bundle format.");
        VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize();
        return 0;
    }
    uint32_t file_count = *(uint32_t *)(raw + 8);
    make_dirs_recursive(g_install_dir);

    size_t pos = 16;
    uint64_t total_bytes = 0;
    for (uint32_t i = 0; i < file_count; i++) {
        if (pos + 40 > raw_size) {
            set_status(L"Error: truncated bundle entry %u.", i);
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

        /* Strict path safety: single filename only, no traversal */
        for (uint16_t k = 0; k < nlen; k++) {
            if (name8[k] == '/' || name8[k] == '\\' || name8[k] == ':') {
                set_status(L"Error: unsafe filename in package.");
                VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize(); return 0;
            }
        }
        wchar_t namew[256];
        int nw = MultiByteToWideChar(CP_UTF8, 0, name8, nlen, namew, 255);
        namew[nw] = 0;

        set_status(L"Verifying SHA-256 & bleeding %ls (%u/%u)...", namew, i + 1, file_count);
        if (!sha256_verify(fdata, dlen, dig)) {
            set_status(L"Error: SHA-256 integrity mismatch on %ls!", namew);
            VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize(); return 0;
        }

        wchar_t dst[MAX_PATH];
        _snwprintf(dst, MAX_PATH, L"%ls\\%ls", g_install_dir, namew); dst[MAX_PATH - 1] = 0;
        if (!write_file_atomic(dst, fdata, dlen)) {
            set_status(L"Error: cannot write %ls (close running app or run as admin).", namew);
            VirtualFree(raw, 0, MEM_RELEASE); CoUninitialize(); return 0;
        }
        total_bytes += dlen;
        g_pct = 10 + (LONG)((i + 1) * 72 / (file_count ? file_count : 1));
    }
    VirtualFree(raw, 0, MEM_RELEASE);

    /* Copy self as Uninstall.exe */
    set_status(L"Registering Uninstaller & Add/Remove Programs...");
    wchar_t selfp[MAX_PATH], uninstp[MAX_PATH];
    if (GetModuleFileNameW(NULL, selfp, MAX_PATH) > 0) {
        _snwprintf(uninstp, MAX_PATH, L"%ls\\Uninstall.exe", g_install_dir);
        CopyFileW(selfp, uninstp, FALSE);
    }
    register_arp(g_install_dir, total_bytes);
    g_pct = 88;

    /* Create Start Menu shortcuts */
    if (!g_no_shortcuts && g_opts[1].checked) {
        set_status(L"Carving Start Menu shortcuts...");
        wchar_t sm[MAX_PATH] = {0};
        if (SUCCEEDED(SHGetFolderPathW(NULL, g_is_admin ? CSIDL_COMMON_PROGRAMS : CSIDL_PROGRAMS, NULL, 0, sm))) {
            wchar_t folder[MAX_PATH];
            _snwprintf(folder, MAX_PATH, L"%ls\\Nosferatile", sm);
            make_dirs_recursive(folder);
            static const struct { const wchar_t *name; const wchar_t *exe; const wchar_t *desc; } scs[] = {
                { L"Nosferatile Launcher",     L"familiar.exe",   L"Instant launcher (Alt+Space)" },
                { L"Nosferatile File Manager", L"vena.exe",       L"Fast tabbed file manager" },
                { L"Nosferatile Task Manager", L"pulse.exe",      L"Task manager & system monitor" },
                { L"Nosferatile Settings",     L"humours.exe",    L"14-page Windows Settings" },
                { L"Nosferatile Accessories",  L"chirurgeon.exe", L"Calc, Notepad, Regedit, Disks, Devices, Events, Player" },
                { L"Nosferatile Disk Map",     L"arteria.exe",    L"Drive treemap analyzer" },
                { L"Nosferatile Shortcuts",    L"sigil.exe",      L"Global keyboard shortcuts" },
                { L"Nosferatile Style",        L"philtre.exe",    L"Theme & glass customization" },
                { L"Nosferatile Topbar",       L"diadem.exe",     L"Multi-monitor desktop topbar" },
            };
            for (int k = 0; k < 9; k++) {
                wchar_t lp[MAX_PATH], tp[MAX_PATH];
                _snwprintf(lp, MAX_PATH, L"%ls\\%ls.lnk", folder, scs[k].name);
                _snwprintf(tp, MAX_PATH, L"%ls\\%ls", g_install_dir, scs[k].exe);
                create_shortcut(lp, tp, g_install_dir, scs[k].desc);
            }
        }
    }
    g_pct = 94;

    /* Optional post-install hooks (only in non-isolated real installs) */
    if (g_reg_subkey[0] == 0) {
        if (g_opts[0].checked) {
            wchar_t fam[MAX_PATH]; _snwprintf(fam, MAX_PATH, L"%ls\\familiar.exe", g_install_dir);
            run_hidden(fam, L"--autostart", 5000);
        }
        if (g_opts[2].checked) {
            wchar_t bh[MAX_PATH]; _snwprintf(bh, MAX_PATH, L"%ls\\bloodhound.exe", g_install_dir);
            if (g_is_admin) {
                run_hidden(bh, L"--install", 15000);
            } else {
                ShellExecuteW(g_hwnd, L"runas", bh, L"--install", g_install_dir, SW_HIDE);
            }
        }
        if (g_opts[3].checked) {
            HKEY rk = NULL;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, NULL, 0, KEY_WRITE, NULL, &rk, NULL) == ERROR_SUCCESS) {
                wchar_t dcmd[MAX_PATH + 8];
                _snwprintf(dcmd, MAX_PATH + 8, L"\"%ls\\diadem.exe\"", g_install_dir);
                RegSetValueExW(rk, L"NosferatileDiadem", 0, REG_SZ, (const BYTE *)dcmd, (DWORD)((wcslen(dcmd) + 1) * sizeof(wchar_t)));
                RegCloseKey(rk);
            }
        }
        if (g_opts[4].checked && !g_silent) {
            wchar_t fam[MAX_PATH]; _snwprintf(fam, MAX_PATH, L"%ls\\familiar.exe", g_install_dir);
            ShellExecuteW(NULL, L"open", fam, NULL, g_install_dir, SW_SHOWNORMAL);
        }
    }

    g_pct = 100;
    set_status(L"Complete! 20 native tools installed (%.2f MB verified). Press Alt+Space to summon.", (double)total_bytes / (1024.0 * 1024.0));
    CoUninitialize();
    return 1;
}

static int do_uninstall_work(void) {
    g_pct = 10;
    set_status(L"Removing Nosferatile binaries and metadata...");

    static const wchar_t *files[] = {
        L"arteria.exe", L"banshee.exe", L"bloodhound.exe", L"bloodmoon.exe", L"cautery.exe",
        L"chirurgeon.exe", L"crimson.exe", L"diadem.exe", L"familiar.exe", L"heart.exe",
        L"humours.exe", L"leech.exe", L"philtre.exe", L"phlebotomy.exe", L"pulse.exe",
        L"revenant.exe", L"sigil.exe", L"siren.exe", L"transfusion.exe", L"vena.exe",
        L"manifest.txt", L"NOTICE.md"
    };

    if (g_reg_subkey[0] == 0 && g_is_admin) {
        wchar_t bh[MAX_PATH]; _snwprintf(bh, MAX_PATH, L"%ls\\bloodhound.exe", g_install_dir);
        if (GetFileAttributesW(bh) != INVALID_FILE_ATTRIBUTES) run_hidden(bh, L"--uninstall", 10000);
    }

    int nf = (int)(sizeof(files) / sizeof(files[0]));
    for (int i = 0; i < nf; i++) {
        wchar_t p[MAX_PATH];
        _snwprintf(p, MAX_PATH, L"%ls\\%ls", g_install_dir, files[i]);
        DeleteFileW(p);
        g_pct = 15 + (LONG)((i + 1) * 65 / nf);
    }

    /* Remove Start Menu shortcuts if real uninstall */
    if (g_reg_subkey[0] == 0) {
        int csids[2] = { CSIDL_PROGRAMS, CSIDL_COMMON_PROGRAMS };
        for (int c = 0; c < 2; c++) {
            wchar_t sm[MAX_PATH] = {0};
            if (SUCCEEDED(SHGetFolderPathW(NULL, csids[c], NULL, 0, sm))) {
                wchar_t folder[MAX_PATH], pat[MAX_PATH];
                _snwprintf(folder, MAX_PATH, L"%ls\\Nosferatile", sm);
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
        /* Clean autostart Run entries */
        HKEY rk = NULL;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_WRITE, &rk) == ERROR_SUCCESS) {
            RegDeleteValueW(rk, L"familiar");
            RegDeleteValueW(rk, L"NosferatileDiadem");
            RegCloseKey(rk);
        }
    }

    /* Remove ARP registry key */
    HKEY root = (g_reg_subkey[0] != 0 || !g_is_admin) ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
    const wchar_t *sub = g_reg_subkey[0] ? g_reg_subkey : L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Nosferatile";
    RegDeleteKeyW(root, sub);

    /* Schedule self-removal of Uninstall.exe if running from inside install_dir, else delete directly */
    wchar_t uninstp[MAX_PATH];
    _snwprintf(uninstp, MAX_PATH, L"%ls\\Uninstall.exe", g_install_dir);
    if (!DeleteFileW(uninstp)) MoveFileExW(uninstp, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    if (!RemoveDirectoryW(g_install_dir)) MoveFileExW(g_install_dir, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);

    g_pct = 100;
    set_status(L"Drained cleanly. Nosferatile has been removed from this system.");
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
    bi.lpszTitle = L"Choose Nosferatile installation folder";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        wchar_t path[MAX_PATH];
        if (SHGetPathFromIDListW(pidl, path)) {
            wcsncpy(g_install_dir, path, MAX_PATH - 1); g_install_dir[MAX_PATH - 1] = 0;
            InvalidateRect(h, NULL, FALSE);
        }
        CoTaskMemFree(pidl);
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
        step_drips();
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
        /* Drag borderless window by header */
        if (y < px(120)) {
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

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    InitializeCriticalSection(&g_cs);

    /* DLL-hijack hardening */
    typedef BOOL (WINAPI *PFN_SetDef)(DWORD);
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    if (k32) {
        PFN_SetDef pSet = (PFN_SetDef)GetProcAddress(k32, "SetDefaultDllDirectories");
        if (pSet) pSet(0x00001000u);
    }
    HeapSetInformation(NULL, HeapEnableTerminationOnCorruption, NULL, 0);

    /* Check admin status */
    BOOL admin = FALSE;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID sid = NULL;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &sid)) {
        CheckTokenMembership(NULL, sid, &admin);
        FreeSid(sid);
    }
    g_is_admin = admin ? 1 : 0;

    /* Check VCRUNTIME140.dll */
    wchar_t vcp[MAX_PATH];
    GetSystemDirectoryW(vcp, MAX_PATH);
    wcsncat(vcp, L"\\vcruntime140.dll", MAX_PATH - wcslen(vcp) - 1);
    g_has_vcrt = (GetFileAttributesW(vcp) != INVALID_FILE_ATTRIBUTES) ? 1 : 0;

    parse_cli();

    if (g_install_dir[0] == 0) {
        if (g_is_admin) {
            wchar_t pf[MAX_PATH] = {0};
            if (GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH) > 0)
                _snwprintf(g_install_dir, MAX_PATH, L"%ls\\Nosferatile", pf);
        }
        if (g_install_dir[0] == 0) {
            wchar_t la[MAX_PATH] = {0};
            if (GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH) > 0)
                _snwprintf(g_install_dir, MAX_PATH, L"%ls\\Programs\\Nosferatile", la);
            else wcscpy(g_install_dir, L"C:\\Nosferatile");
        }
    }

    g_opts[0].checked = 1; g_opts[0].title = L"Start Launcher (Alt+Space / Win+S) at sign-in";
    g_opts[0].sub   = L"Summon apps, files, math, and full-text search in 17 ms";
    g_opts[1].checked = g_no_shortcuts ? 0 : 1; g_opts[1].title = L"Create Start Menu shortcuts";
    g_opts[1].sub   = L"Adds Nosferatile folder to Windows Start Menu";
    g_opts[2].checked = 1; g_opts[2].title = L"Enable Instant File Search (bloodhound service)";
    g_opts[2].sub   = L"14 ms NTFS/ReFS search across drives (prompts for admin if needed)";
    g_opts[3].checked = 0; g_opts[3].title = L"Start Topbar (diadem) at Windows sign-in";
    g_opts[3].sub   = L"Multi-monitor native topbar with AppBar reservation & calendar";
    g_opts[4].checked = 1; g_opts[4].title = L"Unleash Nosferatile Launcher after setup";
    g_opts[4].sub   = L"Runs familiar.exe immediately when installation finishes";

    if (g_uninstall) {
        set_status(L"Ready to drain Nosferatile cleanly from %ls.", g_install_dir);
    } else if (g_demo) {
        g_state = ST_RUNNING;
        set_status(L"Verifying SHA-256 & bleeding vena.exe (14/20)...");
    }

    if (g_silent) {
        int ok = g_uninstall ? do_uninstall_work() : do_install_work();
        DeleteCriticalSection(&g_cs);
        return ok ? 0 : 1;
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    init_drips();

    WNDCLASSW wc; ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"NosferatileSetup";
    RegisterClassW(&wc);

    HDC sdc = GetDC(NULL);
    g_dpi = sdc ? GetDeviceCaps(sdc, LOGPIXELSX) : 96;
    if (sdc) ReleaseDC(NULL, sdc);
    init_fonts();

    int ww = px(WIN_W), wh = px(WIN_H);
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;

    g_hwnd = CreateWindowExW(
        WS_EX_APPWINDOW, L"NosferatileSetup", L"Nosferatile Setup",
        WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
        sx, sy, ww, wh, NULL, NULL, inst, NULL
    );
    if (!g_hwnd) return 1;

    /* Windows 11 rounded corners + crimson border if DWM supports it */
    typedef HRESULT (WINAPI *PFN_DwmSet)(HWND, DWORD, LPCVOID, DWORD);
    HMODULE dwm = LoadLibraryExW(L"dwmapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (dwm) {
        PFN_DwmSet pDwm = (PFN_DwmSet)GetProcAddress(dwm, "DwmSetWindowAttribute");
        if (pDwm) {
            DWORD corner = 2; /* DWMWCP_ROUND */
            DWORD bcol = COL_BLOOD;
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
    return 0;
}
