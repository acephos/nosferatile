// Native helpers for `diadem`: EnumWindows, EnumDisplayMonitors, real window HICON extraction,
// anti-aliased SDF vector glyph rendering, DWM rounded flyouts, Core Audio volume, and brightness.
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <stdint.h>
#include <emmintrin.h>

typedef struct {
    uint64_t self_hwnd;
    uint64_t *hwnds;
    uint64_t *mons;
    uint16_t *titles;
    uint32_t *lens;
    uint32_t cap;
    uint32_t count;
} EnumCtx;

static BOOL CALLBACK on_win(HWND h, LPARAM lp) {
    EnumCtx *c = (EnumCtx *)lp;
    if (c->count >= c->cap || (uint64_t)(uintptr_t)h == c->self_hwnd) return TRUE;
    if (!IsWindowVisible(h)) return TRUE;
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return TRUE;
    if (GetWindow(h, GW_OWNER) != NULL && !(ex & WS_EX_APPWINDOW)) return TRUE;
    DWORD cloaked = 0;
    if (DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked)) == S_OK && cloaked) return TRUE;
    /* Skip Diadem's own bar/flyout windows and desktop Progman */
    wchar_t cls[32] = {0};
    GetClassNameW(h, cls, 32);
    if (lstrcmpiW(cls, L"Diadem") == 0 || lstrcmpiW(cls, L"Progman") == 0 || lstrcmpiW(cls, L"WorkerW") == 0) return TRUE;
    uint16_t *dst = c->titles + (size_t)c->count * 64;
    int n = GetWindowTextW(h, (LPWSTR)dst, 64);
    if (n <= 0) return TRUE;
    c->hwnds[c->count] = (uint64_t)(uintptr_t)h;
    if (c->mons) c->mons[c->count] = (uint64_t)(uintptr_t)MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST);
    c->lens[c->count] = (uint32_t)(n * 2);
    c->count++;
    return TRUE;
}

uint32_t diadem_enum_windows(uint64_t self_hwnd, uint64_t *hwnds, uint64_t *mons, uint16_t *titles, uint32_t *lens, uint32_t cap) {
    EnumCtx ctx = { self_hwnd, hwnds, mons, titles, lens, cap, 0 };
    EnumWindows(on_win, (LPARAM)&ctx);
    return ctx.count;
}

uint64_t diadem_win_monitor(uint64_t hwnd) {
    if (!hwnd) return 0;
    return (uint64_t)(uintptr_t)MonitorFromWindow((HWND)(uintptr_t)hwnd, MONITOR_DEFAULTTONEAREST);
}

/* Reserve top or bottom desktop work area via SHAppBarMessage so maximized windows never overlap or gap. */
int32_t diadem_appbar_set_edge(uint64_t hwnd, int32_t x, int32_t y, int32_t w, int32_t h, int32_t bottom) {
    if (!hwnd || w <= 0 || h <= 0) return 0;
    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = (HWND)(uintptr_t)hwnd;
    abd.uCallbackMessage = WM_USER + 77;
    SHAppBarMessage(ABM_REMOVE, &abd);
    SHAppBarMessage(ABM_NEW, &abd);
    abd.uEdge = bottom ? ABE_BOTTOM : ABE_TOP;
    abd.rc.left = x;
    abd.rc.top = y;
    abd.rc.right = x + w;
    abd.rc.bottom = y + h;
    SHAppBarMessage(ABM_QUERYPOS, &abd);
    if (bottom) {
        abd.rc.top = abd.rc.bottom - h;
    } else {
        abd.rc.bottom = abd.rc.top + h;
    }
    SHAppBarMessage(ABM_SETPOS, &abd);
    MoveWindow(abd.hWnd, abd.rc.left, abd.rc.top, abd.rc.right - abd.rc.left, abd.rc.bottom - abd.rc.top, TRUE);
    SetWindowPos(abd.hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return 1;
}

int32_t diadem_appbar_set(uint64_t hwnd, int32_t x, int32_t y, int32_t w, int32_t h) {
    return diadem_appbar_set_edge(hwnd, x, y, w, h, 0);
}

static int diadem_cfg_path(wchar_t *out, DWORD cap) {
    wchar_t ad[MAX_PATH] = {0};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", ad, MAX_PATH);
    if (n == 0 || n >= MAX_PATH - 32) return 0;
    wchar_t dir[MAX_PATH];
    wsprintfW(dir, L"%ls\\WinRust", ad);
    CreateDirectoryW(dir, NULL);
    if (cap < MAX_PATH) return 0;
    wsprintfW(out, L"%ls\\diadem.ini", dir);
    return 1;
}

int32_t diadem_load_edge(void) {
    wchar_t p[MAX_PATH];
    if (!diadem_cfg_path(p, MAX_PATH)) return 0;
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    char buf[128] = {0};
    DWORD got = 0;
    ReadFile(h, buf, sizeof(buf) - 1, &got, NULL);
    CloseHandle(h);
    for (DWORD i = 0; i + 6 <= got; i++) {
        if ((buf[i] == 'b' || buf[i] == 'B') &&
            (buf[i+1] == 'o' || buf[i+1] == 'O') &&
            (buf[i+2] == 't' || buf[i+2] == 'T') &&
            (buf[i+3] == 't' || buf[i+3] == 'T') &&
            (buf[i+4] == 'o' || buf[i+4] == 'O') &&
            (buf[i+5] == 'm' || buf[i+5] == 'M')) {
            return 1;
        }
    }
    return 0;
}

void diadem_save_edge(int32_t bottom) {
    wchar_t p[MAX_PATH];
    if (!diadem_cfg_path(p, MAX_PATH)) return;
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    const char *s = bottom ? "edge=bottom\r\n" : "edge=top\r\n";
    DWORD w = 0;
    WriteFile(h, s, (DWORD)lstrlenA(s), &w, NULL);
    CloseHandle(h);
}

void diadem_appbar_remove(uint64_t hwnd) {
    if (!hwnd) return;
    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = (HWND)(uintptr_t)hwnd;
    SHAppBarMessage(ABM_REMOVE, &abd);
}

static BOOL CALLBACK toggle_sec_tray(HWND h, LPARAM show_flag) {
    wchar_t cls[40] = {0};
    if (GetClassNameW(h, cls, 40) > 0 && lstrcmpiW(cls, L"Shell_SecondaryTrayWnd") == 0) {
        BOOL vis = IsWindowVisible(h);
        if (show_flag && !vis) ShowWindow(h, SW_SHOWNA);
        else if (!show_flag && vis) ShowWindow(h, SW_HIDE);
    }
    return TRUE;
}

/* Cleanly hide Windows's bottom taskbar WITHOUT killing explorer.exe (preserves Win+Shift+S, PrtSc,
 * Win+V, notifications, and wallpaper):
 *   1. Tell Explorer's taskbar ABM_SETSTATE(ABS_AUTOHIDE) so Windows releases the bottom 48px work area.
 *   2. Hide Shell_TrayWnd (+ secondary trays) so hovering the bottom edge never pops it back up.
 *   3. Register Diadem's top bar via SHAppBarMessage(ABE_TOP) so maximized windows sit flush at Y=bar_h..bottom! */
static int g_saved_tray_state = -1;

void diadem_hide_taskbar(int32_t bar_h) {
    (void)bar_h;
    HWND tray = FindWindowW(L"Shell_TrayWnd", NULL);
    if (tray) {
        APPBARDATA abd;
        ZeroMemory(&abd, sizeof(abd));
        abd.cbSize = sizeof(abd);
        abd.hWnd = tray;
        if (g_saved_tray_state < 0) {
            g_saved_tray_state = (int)SHAppBarMessage(ABM_GETSTATE, &abd);
        }
        if ((SHAppBarMessage(ABM_GETSTATE, &abd) & ABS_AUTOHIDE) == 0) {
            abd.lParam = ABS_AUTOHIDE;
            SHAppBarMessage(ABM_SETSTATE, &abd);
        }
        if (IsWindowVisible(tray)) {
            ShowWindow(tray, SW_HIDE);
        }
    }
    EnumWindows(toggle_sec_tray, 0);
}

/* Restore Windows's native taskbar and bottom work area cleanly when Diadem exits or uninstalls. */
void diadem_show_taskbar(void) {
    HWND tray = FindWindowW(L"Shell_TrayWnd", NULL);
    if (tray) {
        APPBARDATA abd;
        ZeroMemory(&abd, sizeof(abd));
        abd.cbSize = sizeof(abd);
        abd.hWnd = tray;
        abd.lParam = (g_saved_tray_state >= 0) ? (LPARAM)(g_saved_tray_state & ~ABS_AUTOHIDE) : 0;
        SHAppBarMessage(ABM_SETSTATE, &abd);
        ShowWindow(tray, SW_SHOWNA);
    }
    EnumWindows(toggle_sec_tray, 1);
    g_saved_tray_state = -1;
}

void diadem_round_window(uint64_t hwnd, uint32_t border_col) {
    if (!hwnd) return;
    HWND h = (HWND)(uintptr_t)hwnd;
    DWORD corner = 2; /* DWMWCP_ROUND */
    DwmSetWindowAttribute(h, 33, &corner, sizeof(corner));
    DwmSetWindowAttribute(h, 34, &border_col, sizeof(border_col));
}

void diadem_track_leave(uint64_t hwnd) {
    if (!hwnd) return;
    TRACKMOUSEEVENT tme;
    tme.cbSize = sizeof(tme);
    tme.dwFlags = TME_LEAVE;
    tme.hwndTrack = (HWND)(uintptr_t)hwnd;
    tme.dwHoverTime = 0;
    TrackMouseEvent(&tme);
}

/* ---- Lightweight 32-slot HWND -> HICON cache for crisp real app icons on taskbar pills ---- */
typedef struct {
    HWND hwnd;
    HICON icon;
    int owned;
} IconSlot;

static IconSlot g_icache[32];
static int g_icache_next = 0;

static HICON resolve_win_icon(HWND h, int *owned_out) {
    *owned_out = 0;
    DWORD_PTR res = 0;
    if (SendMessageTimeoutW(h, WM_GETICON, ICON_SMALL2, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 35, &res) && res) return (HICON)res;
    if (SendMessageTimeoutW(h, WM_GETICON, ICON_SMALL,  0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 35, &res) && res) return (HICON)res;
    HICON hc = (HICON)GetClassLongPtrW(h, GCLP_HICONSM);
    if (hc) return hc;
    if (SendMessageTimeoutW(h, WM_GETICON, ICON_BIG,    0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 35, &res) && res) return (HICON)res;
    hc = (HICON)GetClassLongPtrW(h, GCLP_HICON);
    if (hc) return hc;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid) {
        HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hp) {
            wchar_t path[MAX_PATH * 2]; DWORD sz = MAX_PATH * 2;
            if (QueryFullProcessImageNameW(hp, 0, path, &sz)) {
                HICON small_i = NULL;
                if (ExtractIconExW(path, 0, NULL, &small_i, 1) > 0 && small_i) {
                    CloseHandle(hp);
                    *owned_out = 1;
                    return small_i;
                }
            }
            CloseHandle(hp);
        }
    }
    return NULL;
}

int32_t diadem_draw_win_icon(uint64_t hdc_u, uint64_t hwnd_u, int32_t x, int32_t y, int32_t size) {
    if (!hdc_u || !hwnd_u || size <= 0) return 0;
    HWND h = (HWND)(uintptr_t)hwnd_u;
    HICON hi = NULL;
    for (int i = 0; i < 32; i++) {
        if (g_icache[i].hwnd == h) {
            if (IsWindow(h) && g_icache[i].icon) { hi = g_icache[i].icon; break; }
            if (g_icache[i].owned && g_icache[i].icon) DestroyIcon(g_icache[i].icon);
            g_icache[i].hwnd = NULL; g_icache[i].icon = NULL; g_icache[i].owned = 0;
        }
    }
    if (!hi) {
        int owned = 0;
        hi = resolve_win_icon(h, &owned);
        if (!hi) return 0;
        IconSlot *s = &g_icache[g_icache_next & 31];
        g_icache_next++;
        if (s->owned && s->icon) DestroyIcon(s->icon);
        s->hwnd = h; s->icon = hi; s->owned = owned;
    }
    return DrawIconEx((HDC)(uintptr_t)hdc_u, x, y, hi, size, size, 0, NULL, DI_NORMAL) ? 1 : 0;
}

/* ---- Crisp anti-aliased SDF vector icon renderer (direct 32-bit DIB over DC) ---- */
static inline float d_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    return (float)_mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd((double)x)));
}

static inline float sd_seg(float px, float py, float ax, float ay, float bx, float by) {
    float pax = px - ax, pay = py - ay, bax = bx - ax, bay = by - ay;
    float d2 = bax * bax + bay * bay;
    float t = d2 > 1e-6f ? (pax * bax + pay * bay) / d2 : 0.0f;
    if (t < 0.0f) t = 0.0f; else if (t > 1.0f) t = 1.0f;
    float dx = pax - bax * t, dy = pay - bay * t;
    return d_sqrtf(dx * dx + dy * dy);
}

static inline float sd_box(float px, float py, float cx, float cy, float hx, float hy, float r) {
    float dx = px - cx; if (dx < 0) dx = -dx; dx -= (hx - r);
    float dy = py - cy; if (dy < 0) dy = -dy; dy -= (hy - r);
    float ox = dx > 0.0f ? dx : 0.0f, oy = dy > 0.0f ? dy : 0.0f;
    float in_d = dx > dy ? dx : dy;
    if (in_d > 0.0f) in_d = 0.0f;
    return d_sqrtf(ox * ox + oy * oy) + in_d - r;
}

static inline float sd_drop(float u, float v) {
    /* Normalized teardrop centered in [0..1]x[0..1], tip at (0.5, 0.09), lobe at (0.5, 0.65) r=0.29 */
    float dx = u - 0.5f;
    float lc = d_sqrtf(dx * dx + (v - 0.65f) * (v - 0.65f)) - 0.28f;
    if (v >= 0.63f) return lc;
    float t = (v - 0.10f) / 0.55f;
    if (t < 0.0f) return d_sqrtf(dx * dx + (v - 0.10f) * (v - 0.10f));
    float hw = 0.28f * t * (0.55f + 0.45f * t);
    float adx = dx < 0 ? -dx : dx;
    return (adx - hw) * 0.90f;
}

static inline uint32_t premul_bgra(uint32_t cr, uint32_t a) {
    uint32_t r = ((cr & 0xFFu) * a) / 255u;
    uint32_t g = (((cr >> 8) & 0xFFu) * a) / 255u;
    uint32_t b = (((cr >> 16) & 0xFFu) * a) / 255u;
    return (a << 24) | (r << 16) | (g << 8) | b;
}

/* Draws crisp anti-aliased vector glyph `kind` at (x, y) with bounding square `sz` using AlphaBlend.
 * kind: 0=Necropane drop, 1=Search, 2=Folder, 3=Pulse, 4=Settings, 5=Speaker(param=pct, -1=muted),
 *       6=Battery(param=pct), 7=Sun, 8=Lock, 9=Disk, 10=Theme, 11=Music, 12=Tools, 13=Keys, 14=Power */
void diadem_draw_glyph(uint64_t hdc_u, int32_t kind, int32_t x, int32_t y, int32_t sz, uint32_t cr, int32_t param) {
    if (!hdc_u || sz < 8 || sz > 64) return;
    HDC dst_dc = (HDC)(uintptr_t)hdc_u;
    HDC mdc = CreateCompatibleDC(dst_dc);
    if (!mdc) return;
    BITMAPINFO bi; ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = sz;
    bi.bmiHeader.biHeight = -sz;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    uint32_t *bits = NULL;
    HBITMAP bmp = CreateDIBSection(mdc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    if (!bmp || !bits) { if (bmp) DeleteObject(bmp); DeleteDC(mdc); return; }
    HGDIOBJ old = SelectObject(mdc, bmp);

    float inv = 1.0f / (float)sz;
    float pxw = inv; /* 1 pixel in normalized coords */
    float stroke = pxw * 1.45f;
    if (stroke < 0.068f) stroke = 0.068f;

    for (int py = 0; py < sz; py++) {
        float v = ((float)py + 0.5f) * inv;
        uint32_t *row = bits + py * sz;
        for (int px = 0; px < sz; px++) {
            float u = ((float)px + 0.5f) * inv;
            float cov = 0.0f;
            uint32_t col = cr;

            if (kind == 0) {
                /* 3D specular arterial blood-drop emblem */
                float d = sd_drop(u, v);
                cov = 0.5f - d / (pxw * 1.15f);
                if (cov > 0.0f) {
                    if (cov > 1.0f) cov = 1.0f;
                    float hl = d_sqrtf((u - 0.40f) * (u - 0.40f) + (v - 0.54f) * (v - 0.54f));
                    float sp = 1.0f - hl * 4.2f; if (sp < 0.0f) sp = 0.0f; sp = sp * sp;
                    float shade = 0.58f + 0.42f * (1.0f - v);
                    uint32_t r = (uint32_t)(198.0f * shade + 57.0f * sp); if (r > 255) r = 255;
                    uint32_t g = (uint32_t)(18.0f  * shade + 125.0f * sp); if (g > 255) g = 255;
                    uint32_t b = (uint32_t)(34.0f  * shade + 125.0f * sp); if (b > 255) b = 255;
                    col = (b << 16) | (g << 8) | r;
                }
            } else if (kind == 1) {
                /* Search magnifying glass */
                float rc = d_sqrtf((u - 0.43f) * (u - 0.43f) + (v - 0.43f) * (v - 0.43f)) - 0.25f;
                if (rc < 0) rc = -rc;
                float d = rc - stroke * 0.55f;
                float h = sd_seg(u, v, 0.62f, 0.62f, 0.85f, 0.85f) - stroke * 0.60f;
                if (h < d) d = h;
                cov = 0.5f - d / pxw;
            } else if (kind == 2) {
                /* Clean Folder icon */
                float body = sd_box(u, v, 0.50f, 0.57f, 0.37f, 0.26f, 0.08f);
                float tab  = sd_box(u, v, 0.32f, 0.32f, 0.17f, 0.09f, 0.05f);
                float outer = body < tab ? body : tab;
                float ring = outer < 0 ? -outer : outer;
                float d = ring - stroke * 0.52f;
                if (outer < 0 && d > 0) cov = 0.18f; /* subtle tinted fill */
                float edge = 0.5f - d / pxw;
                if (edge > cov) cov = edge;
            } else if (kind == 3) {
                /* Pulse / Activity waveform */
                float d = sd_seg(u, v, 0.08f, 0.54f, 0.28f, 0.54f);
                float s1 = sd_seg(u, v, 0.28f, 0.54f, 0.40f, 0.20f); if (s1 < d) d = s1;
                float s2 = sd_seg(u, v, 0.40f, 0.20f, 0.56f, 0.80f); if (s2 < d) d = s2;
                float s3 = sd_seg(u, v, 0.56f, 0.80f, 0.68f, 0.48f); if (s3 < d) d = s3;
                float s4 = sd_seg(u, v, 0.68f, 0.48f, 0.92f, 0.48f); if (s4 < d) d = s4;
                d -= stroke * 0.55f;
                cov = 0.5f - d / pxw;
            } else if (kind == 4) {
                /* Settings sliders (3 horizontal tracks + dots) */
                float d = 1.0f;
                float ys[3] = { 0.26f, 0.50f, 0.74f };
                float ks[3] = { 0.34f, 0.68f, 0.42f };
                for (int i = 0; i < 3; i++) {
                    float l = sd_seg(u, v, 0.12f, ys[i], 0.88f, ys[i]) - stroke * 0.42f;
                    if (l < d) d = l;
                    float k = d_sqrtf((u - ks[i]) * (u - ks[i]) + (v - ys[i]) * (v - ys[i])) - 0.095f;
                    if (k < d) d = k;
                }
                cov = 0.5f - d / pxw;
            } else if (kind == 5) {
                /* Speaker + volume waves (param < 0 = muted with crimson slash) */
                float box = sd_box(u, v, 0.23f, 0.50f, 0.11f, 0.15f, 0.03f);
                float cone = 1.0f;
                if (u >= 0.27f && u <= 0.53f) {
                    float t = (u - 0.27f) / 0.26f;
                    float hh = 0.15f + 0.18f * t;
                    float dv = v - 0.50f; if (dv < 0) dv = -dv;
                    cone = dv - hh;
                }
                float d = box < cone ? box : cone;
                if (param > 0) {
                    float r1 = d_sqrtf((u - 0.48f) * (u - 0.48f) + (v - 0.50f) * (v - 0.50f));
                    if (u > 0.55f) {
                        float a1 = r1 - 0.18f; if (a1 < 0) a1 = -a1; a1 -= stroke * 0.45f;
                        if (a1 < d) d = a1;
                        if (param > 45) {
                            float a2 = r1 - 0.31f; if (a2 < 0) a2 = -a2; a2 -= stroke * 0.45f;
                            if (a2 < d) d = a2;
                        }
                    }
                }
                cov = 0.5f - d / pxw;
                if (param < 0) {
                    float sl = sd_seg(u, v, 0.18f, 0.18f, 0.84f, 0.84f) - stroke * 0.55f;
                    float sc = 0.5f - sl / pxw;
                    if (sc > 0.0f) { cov = sc > cov ? sc : cov; col = 0x002C18D8u; }
                }
            } else if (kind == 6) {
                /* Battery with charge fill (param = 0..100) */
                float pct = param < 0 ? 0.0f : (param > 100 ? 1.0f : (float)param / 100.0f);
                float body = sd_box(u, v, 0.45f, 0.50f, 0.36f, 0.22f, 0.06f);
                float ring = (body < 0 ? -body : body) - stroke * 0.48f;
                float tip  = sd_box(u, v, 0.87f, 0.50f, 0.045f, 0.09f, 0.02f);
                float d = ring < tip ? ring : tip;
                if (pct > 0.02f) {
                    float fw = 0.56f * pct;
                    float fill = sd_box(u, v, 0.17f + fw * 0.5f, 0.50f, fw * 0.5f, 0.11f, 0.02f);
                    if (fill < d) d = fill;
                }
                cov = 0.5f - d / pxw;
                if (param >= 0 && param <= 20 && cov > 0.0f) col = 0x002C18D8u;
            } else if (kind == 7) {
                /* Brightness Sun */
                float d = d_sqrtf((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f)) - 0.17f;
                static const float dirs[8][2] = {
                    {1,0},{-1,0},{0,1},{0,-1},{0.707f,0.707f},{-0.707f,0.707f},{0.707f,-0.707f},{-0.707f,-0.707f}
                };
                for (int i = 0; i < 8; i++) {
                    float ray = sd_seg(u, v, 0.5f + dirs[i][0] * 0.28f, 0.5f + dirs[i][1] * 0.28f,
                                             0.5f + dirs[i][0] * 0.39f, 0.5f + dirs[i][1] * 0.39f) - stroke * 0.48f;
                    if (ray < d) d = ray;
                }
                cov = 0.5f - d / pxw;
            } else if (kind == 8) {
                /* Lock */
                float body = sd_box(u, v, 0.50f, 0.65f, 0.27f, 0.22f, 0.06f);
                float sh = d_sqrtf((u - 0.50f) * (u - 0.50f) + (v - 0.36f) * (v - 0.36f)) - 0.17f;
                if (sh < 0) sh = -sh;
                sh -= stroke * 0.52f;
                if (v > 0.45f) sh = 1.0f;
                float d = body < sh ? body : sh;
                cov = 0.5f - d / pxw;
            } else if (kind == 9) {
                /* Disk / Treemap squares */
                float b1 = sd_box(u, v, 0.32f, 0.50f, 0.18f, 0.33f, 0.05f);
                float b2 = sd_box(u, v, 0.70f, 0.33f, 0.15f, 0.16f, 0.05f);
                float b3 = sd_box(u, v, 0.70f, 0.69f, 0.15f, 0.14f, 0.05f);
                float d = b1; if (b2 < d) d = b2; if (b3 < d) d = b3;
                cov = 0.5f - d / pxw;
            } else if (kind == 10) {
                /* Theme / Layered diamonds */
                float c1 = d_sqrtf((u - 0.42f) * (u - 0.42f) + (v - 0.46f) * (v - 0.46f)) - 0.24f;
                float c2 = d_sqrtf((u - 0.62f) * (u - 0.62f) + (v - 0.58f) * (v - 0.58f)) - 0.21f;
                float r1 = (c1 < 0 ? -c1 : c1) - stroke * 0.5f;
                float r2 = (c2 < 0 ? -c2 : c2) - stroke * 0.5f;
                float d = r1 < r2 ? r1 : r2;
                cov = 0.5f - d / pxw;
            } else if (kind == 11) {
                /* Music note */
                float head = d_sqrtf((u - 0.36f) * (u - 0.36f) + (v - 0.72f) * (v - 0.72f)) - 0.13f;
                float stem = sd_seg(u, v, 0.47f, 0.70f, 0.47f, 0.22f) - stroke * 0.50f;
                float flag = sd_seg(u, v, 0.47f, 0.22f, 0.74f, 0.32f) - stroke * 0.55f;
                float d = head < stem ? head : stem; if (flag < d) d = flag;
                cov = 0.5f - d / pxw;
            } else if (kind == 12) {
                /* Accessories grid (2x2 dots) */
                float d = 1.0f;
                float cs[2] = { 0.33f, 0.67f };
                for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) {
                    float b = sd_box(u, v, cs[i], cs[j], 0.12f, 0.12f, 0.04f);
                    if (b < d) d = b;
                }
                cov = 0.5f - d / pxw;
            } else if (kind == 13) {
                /* Keyboard / Shortcuts */
                float b = sd_box(u, v, 0.50f, 0.52f, 0.37f, 0.23f, 0.06f);
                float ring = (b < 0 ? -b : b) - stroke * 0.48f;
                float bar  = sd_seg(u, v, 0.32f, 0.62f, 0.68f, 0.62f) - stroke * 0.45f;
                float k1   = sd_seg(u, v, 0.28f, 0.44f, 0.42f, 0.44f) - stroke * 0.45f;
                float k2   = sd_seg(u, v, 0.56f, 0.44f, 0.72f, 0.44f) - stroke * 0.45f;
                float d = ring; if (bar < d) d = bar; if (k1 < d) d = k1; if (k2 < d) d = k2;
                cov = 0.5f - d / pxw;
            } else if (kind == 14) {
                /* Power button */
                float r = d_sqrtf((u - 0.5f) * (u - 0.5f) + (v - 0.54f) * (v - 0.54f)) - 0.29f;
                if (r < 0) r = -r;
                r -= stroke * 0.52f;
                if (v < 0.34f && u > 0.37f && u < 0.63f) r = 1.0f;
                float stem = sd_seg(u, v, 0.50f, 0.16f, 0.50f, 0.48f) - stroke * 0.55f;
                float d = r < stem ? r : stem;
                cov = 0.5f - d / pxw;
            }

            if (cov > 0.0f) {
                if (cov > 1.0f) cov = 1.0f;
                row[px] = premul_bgra(col, (uint32_t)(cov * 255.0f));
            } else {
                row[px] = 0;
            }
        }
    }

    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    AlphaBlend(dst_dc, x, y, sz, sz, mdc, 0, 0, sz, sz, bf);
    SelectObject(mdc, old);
    DeleteObject(bmp);
    DeleteDC(mdc);
}

void diadem_power_action(int32_t kind) {
    if (kind == 0) {
        LockWorkStation();
    } else if (kind == 1) {
        /* Sleep */
        HMODULE pp = LoadLibraryExW(L"powrprof.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (pp) {
            typedef BOOLEAN (WINAPI *PFN_Suspend)(BOOLEAN, BOOLEAN, BOOLEAN);
            PFN_Suspend fn = (PFN_Suspend)GetProcAddress(pp, "SetSuspendState");
            if (fn) fn(FALSE, FALSE, FALSE);
            FreeLibrary(pp);
        }
    } else if (kind == 2) {
        ShellExecuteW(NULL, L"open", L"shutdown.exe", L"/r /t 0", NULL, SW_HIDE);
    } else if (kind == 3) {
        ShellExecuteW(NULL, L"open", L"shutdown.exe", L"/s /t 0", NULL, SW_HIDE);
    }
}

typedef struct {
    int32_t *rects; /* 4 i32s per monitor: left, top, right, bottom */
    int32_t cap;
    int32_t count;
} MonCtx;

static BOOL CALLBACK on_mon(HMONITOR hm, HDC dc, LPRECT rc, LPARAM lp) {
    (void)dc;
    MonCtx *c = (MonCtx *)lp;
    if (c->count >= c->cap) return FALSE;
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hm, &mi)) {
        int32_t *dst = c->rects + (size_t)c->count * 4;
        dst[0] = mi.rcMonitor.left;
        dst[1] = mi.rcMonitor.top;
        dst[2] = mi.rcMonitor.right;
        dst[3] = mi.rcMonitor.bottom;
        c->count++;
    } else if (rc) {
        int32_t *dst = c->rects + (size_t)c->count * 4;
        dst[0] = rc->left; dst[1] = rc->top; dst[2] = rc->right; dst[3] = rc->bottom;
        c->count++;
    }
    return TRUE;
}

int32_t diadem_enum_monitors(int32_t *rects, int32_t cap) {
    if (!rects || cap <= 0) return 0;
    MonCtx ctx = { rects, cap, 0 };
    EnumDisplayMonitors(NULL, NULL, on_mon, (LPARAM)&ctx);
    return ctx.count;
}

/* Core Audio master volume & mute (loaded via ole32 already delay-loaded) */
static IAudioEndpointVolume *diadem_open_vol(void) {
    static const GUID CLSID_MMDevEnum = {0xbcde0395, 0xe52f, 0x467c, {0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
    static const GUID IID_IMMDevEnum  = {0xa95664d2, 0x9614, 0x4f35, {0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
    static const GUID IID_IAudioVol   = {0x5cdf2c82, 0x841e, 0x4546, {0x97,0x22,0x0c,0xf7,0x40,0x78,0x22,0x9a}};
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IMMDeviceEnumerator *en = NULL;
    if (FAILED(CoCreateInstance(&CLSID_MMDevEnum, NULL, CLSCTX_ALL, &IID_IMMDevEnum, (void **)&en)) || !en) return NULL;
    IMMDevice *dev = NULL;
    HRESULT hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &dev);
    IMMDeviceEnumerator_Release(en);
    if (FAILED(hr) || !dev) return NULL;
    IAudioEndpointVolume *vol = NULL;
    hr = IMMDevice_Activate(dev, &IID_IAudioVol, CLSCTX_ALL, NULL, (void **)&vol);
    IMMDevice_Release(dev);
    return SUCCEEDED(hr) ? vol : NULL;
}

int32_t diadem_get_vol(int32_t *out_muted) {
    if (out_muted) *out_muted = 0;
    IAudioEndpointVolume *v = diadem_open_vol();
    if (!v) return -1;
    float lvl = 0.0f; BOOL m = FALSE;
    IAudioEndpointVolume_GetMasterVolumeLevelScalar(v, &lvl);
    IAudioEndpointVolume_GetMute(v, &m);
    IAudioEndpointVolume_Release(v);
    if (out_muted) *out_muted = m ? 1 : 0;
    int32_t p = (int32_t)(lvl * 100.0f + 0.5f);
    return p < 0 ? 0 : (p > 100 ? 100 : p);
}

int32_t diadem_set_vol(int32_t pct, int32_t muted) {
    IAudioEndpointVolume *v = diadem_open_vol();
    if (!v) return 0;
    if (pct >= 0) {
        if (pct > 100) pct = 100;
        IAudioEndpointVolume_SetMasterVolumeLevelScalar(v, (float)pct / 100.0f, NULL);
    }
    if (muted >= 0) IAudioEndpointVolume_SetMute(v, muted ? TRUE : FALSE, NULL);
    IAudioEndpointVolume_Release(v);
    return 1;
}

/* Software gamma brightness adjustment (20..100%) safe across laptops and desktops */
static int32_t g_bright = 100;

int32_t diadem_get_bright(void) { return g_bright; }

int32_t diadem_set_bright(int32_t pct) {
    if (pct < 20) pct = 20;
    if (pct > 100) pct = 100;
    g_bright = pct;
    HDC dc = GetDC(NULL);
    if (!dc) return 0;
    WORD ramp[3][256];
    for (int i = 0; i < 256; i++) {
        uint32_t v = ((uint32_t)i * 257u * (uint32_t)pct) / 100u;
        if (v > 65535u) v = 65535u;
        ramp[0][i] = ramp[1][i] = ramp[2][i] = (WORD)v;
    }
    BOOL ok = SetDeviceGammaRamp(dc, ramp);
    ReleaseDC(NULL, dc);
    return ok ? 1 : 0;
}
