// Minimal EnumWindows helper: Blood 0.0.28 cannot take a function pointer to a Blood callback directly.
// Collects visible top-level application windows (excluding tool/cloaked/self windows) into caller-owned buffers.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <dwmapi.h>
#include <stdint.h>

typedef struct {
    uint64_t self_hwnd;
    uint64_t *hwnds;
    uint16_t *titles; // 64 UTF-16 units per window slot
    uint32_t *lens;   // byte lengths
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
    c->lens[c->count] = (uint32_t)(n * 2);
    c->count++;
    return TRUE;
}

uint32_t diadem_enum_windows(uint64_t self_hwnd, uint64_t *hwnds, uint16_t *titles, uint32_t *lens, uint32_t cap) {
    EnumCtx ctx = { self_hwnd, hwnds, titles, lens, cap, 0 };
    EnumWindows(on_win, (LPARAM)&ctx);
    return ctx.count;
}
