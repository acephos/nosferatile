// Native helpers for `diadem`: EnumWindows, EnumDisplayMonitors, Core Audio volume, and monitor brightness.
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <stdint.h>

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

/* Reserve top-edge desktop work area via SHAppBarMessage so maximized windows stop below the bar. */
int32_t diadem_appbar_set(uint64_t hwnd, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (!hwnd || w <= 0 || h <= 0) return 0;
    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = (HWND)(uintptr_t)hwnd;
    abd.uCallbackMessage = WM_USER + 77;
    SHAppBarMessage(ABM_NEW, &abd);
    abd.uEdge = ABE_TOP;
    abd.rc.left = x;
    abd.rc.top = y;
    abd.rc.right = x + w;
    abd.rc.bottom = y + h;
    SHAppBarMessage(ABM_QUERYPOS, &abd);
    abd.rc.bottom = abd.rc.top + h;
    SHAppBarMessage(ABM_SETPOS, &abd);
    MoveWindow(abd.hWnd, abd.rc.left, abd.rc.top, abd.rc.right - abd.rc.left, abd.rc.bottom - abd.rc.top, TRUE);
    return 1;
}

void diadem_appbar_remove(uint64_t hwnd) {
    if (!hwnd) return;
    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = (HWND)(uintptr_t)hwnd;
    SHAppBarMessage(ABM_REMOVE, &abd);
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

/* Software gamma brightness adjustment (10..100%) safe across laptops and desktops without WMI/driver overhead */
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
