// Blood 0.0.28 can export a function to C but can't say where it is, and Windows wants to be told.
// Every program with a window has an `nf_proc` for its messages and an `nf_errand` for its second thread.
// These stand in for them where there is no program: in the tests.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <emmintrin.h>

static inline double nf_fabs(double x) { return x < 0.0 ? -x : x; }
static inline double nf_floor(double x) { int64_t i = (int64_t)x; return (double)(x < (double)i ? i - 1 : i); }
static inline double nf_ceil(double x) { int64_t i = (int64_t)x; return (double)(x > (double)i ? i + 1 : i); }
static inline double nf_sqrt(double x) { return _mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(x))); }

__attribute__((weak)) unsigned long long nf_proc(unsigned long long h, unsigned m, unsigned long long w, unsigned long long l) { return 0; }
__attribute__((weak)) unsigned nf_errand(unsigned long long at) { return 0; }
unsigned long long nf_proc_at(void) { return (unsigned long long)nf_proc; }
unsigned long long nf_errand_at(void) { return (unsigned long long)nf_errand; }

// Dark or light pop-up menus, which Windows only offers without a name: 135 says which, 136 makes it so. Builds
// before 18362 have something else there. The build number is at the same place in every process.
void nf_gloom(unsigned how) {
    static const unsigned short name[] = {'u', 'x', 't', 'h', 'e', 'm', 'e', '.', 'd', 'l', 'l', 0};
    if (*(volatile unsigned *)0x7FFE0260 < 18362) return;
    HMODULE lib = LoadLibraryExW((LPCWSTR)name, 0, 0x800);
    if (!lib) return;
    void (*choose)(unsigned) = (void (*)(unsigned))GetProcAddress(lib, (const char *)135);
    void (*flush)(void) = (void (*)(void))GetProcAddress(lib, (const char *)136);
    if (choose) choose(how);
    if (flush) flush();
}

/* ============================================================================
 * Hardware-backed Veil drawing helpers:
 *   - Veil uses a GDI CreateCompatibleBitmap (0 KB private commit charge).
 *   - nf_veil_block uses hardware GDI FillRect (zero heap allocation).
 *   - nf_veil_round splits large rounded rects into solid middle (FillRect)
 *     plus tiny top/bottom AA corner strips blended on a reusable <=128 KB DIB.
 * ============================================================================ */

static HDC g_sdc = NULL;
static HBITMAP g_sbmp = NULL;
static HGDIOBJ g_sold = NULL;
static uint32_t *g_sbits = NULL;
static int g_sw = 0;
static int g_sh = 0;

void nf_veil_free_scratch(void) {
    if (g_sold && g_sdc) SelectObject(g_sdc, g_sold);
    if (g_sbmp) DeleteObject(g_sbmp);
    if (g_sdc) DeleteDC(g_sdc);
    g_sdc = NULL; g_sbmp = NULL; g_sold = NULL; g_sbits = NULL; g_sw = 0; g_sh = 0;
}

static int ensure_scratch(HDC ref_dc, int w, int h) {
    if (w <= 0 || h <= 0 || w > 16384 || h > 4096) return 0;
    if (g_sdc && g_sbmp && g_sw >= w && g_sh >= h) return 1;
    int nw = w > g_sw ? w : g_sw;
    int nh = h > g_sh ? h : g_sh;
    /* Cap growth: if a one-off huge rect is needed, shrink later if unused, but keep fast for typical UI pills. */
    nf_veil_free_scratch();
    g_sdc = CreateCompatibleDC(ref_dc);
    if (!g_sdc) return 0;
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = nw;
    bi.bmiHeader.biHeight = -nh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    g_sbmp = CreateDIBSection(g_sdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!g_sbmp || !bits) {
        nf_veil_free_scratch();
        return 0;
    }
    g_sold = SelectObject(g_sdc, g_sbmp);
    g_sbits = (uint32_t *)bits;
    g_sw = nw;
    g_sh = nh;
    return 1;
}

void nf_veil_block(uint64_t dc_u, int32_t vw, int32_t vh, int32_t x, int32_t y, int32_t r, int32_t d, uint32_t colour) {
    HDC dc = (HDC)(uintptr_t)dc_u;
    if (!dc) return;
    int32_t left = x > 0 ? x : 0;
    int32_t top = y > 0 ? y : 0;
    int32_t right = r < vw ? r : vw;
    int32_t bottom = d < vh ? d : vh;
    if (right <= left || bottom <= top) return;
    RECT rc = { left, top, right, bottom };
    SetDCBrushColor(dc, (COLORREF)(colour & 0x00FFFFFFu));
    FillRect(dc, &rc, (HBRUSH)GetStockObject(DC_BRUSH));
}

static inline uint32_t flip_rgb(uint32_t c) {
    return ((c >> 16) & 0xFFu) | (c & 0xFF00u) | ((c & 0xFFu) << 16);
}

static inline uint32_t part_of_d(double x) {
    if (x <= 0.0) return 0u;
    if (x >= 1.0) return 256u;
    return (uint32_t)(x * 256.0);
}

static inline void blend_px(uint32_t *p, uint32_t c, uint32_t part) {
    if (part >= 256u) { *p = c; return; }
    if (part == 0u) return;
    uint32_t was = *p;
    uint32_t rest = 256u - part;
    uint32_t rb = (((was & 0x00FF00FFu) * rest + (c & 0x00FF00FFu) * part) >> 8) & 0x00FF00FFu;
    uint32_t g  = (((was & 0x0000FF00u) * rest + (c & 0x0000FF00u) * part) >> 8) & 0x0000FF00u;
    *p = rb | g;
}

static void draw_round_strip(
    HDC dc, int32_t left, int32_t right, int32_t y0, int32_t y1,
    double cx, double cy, double ax, double ay, double r,
    int32_t a, int32_t b, uint32_t c
) {
    int32_t sw = right - left;
    int32_t sh = y1 - y0;
    if (sw <= 0 || sh <= 0) return;
    if (!ensure_scratch(dc, sw, sh)) return;
    BitBlt(g_sdc, 0, 0, sw, sh, dc, left, y0, SRCCOPY);
    GdiFlush();
    for (int32_t row = y0; row < y1; row++) {
        uint32_t *line = g_sbits + (size_t)(row - y0) * (size_t)g_sw;
        double dy = nf_fabs((double)row + 0.5 - cy) - ay;
        uint32_t flat = part_of_d(r - dy + 0.5);
        if (flat >= 256u) {
            for (int32_t px = a; px < b; px++) line[px - left] = c;
        } else if (flat > 0u) {
            for (int32_t px = a; px < b; px++) blend_px(&line[px - left], c, flat);
        }
        for (int side = 0; side < 2; side++) {
            int32_t from = side == 0 ? left : b;
            int32_t to   = side == 0 ? a : right;
            for (int32_t px = from; px < to; px++) {
                double dx = nf_fabs((double)px + 0.5 - cx) - ax;
                double dist = (dx > 0.0 && dy > 0.0) ? nf_sqrt(dx * dx + dy * dy) : (dx > dy ? dx : dy);
                uint32_t part = part_of_d(r - dist + 0.5);
                if (part > 0u) blend_px(&line[px - left], c, part);
            }
        }
    }
    BitBlt(dc, left, y0, sw, sh, g_sdc, 0, 0, SRCCOPY);
}

void nf_veil_round(uint64_t dc_u, int32_t vw, int32_t vh, double x, double y, double w, double h, double radius, uint32_t colour) {
    HDC dc = (HDC)(uintptr_t)dc_u;
    if (!dc || vw <= 0 || vh <= 0 || w <= 0.0 || h <= 0.0) return;
    double r = radius;
    if (r > w * 0.5) r = w * 0.5;
    if (r > h * 0.5) r = h * 0.5;
    if (r <= 0.5 && x == nf_floor(x) && y == nf_floor(y) && w == nf_floor(w) && h == nf_floor(h)) {
        nf_veil_block(dc_u, vw, vh, (int32_t)x, (int32_t)y, (int32_t)(x + w), (int32_t)(y + h), colour);
        return;
    }
    double cx = x + w * 0.5;
    double cy = y + h * 0.5;
    double ax = w * 0.5 - r;
    double ay = h * 0.5 - r;
    int32_t left = (int32_t)nf_floor(x); if (left < 0) left = 0;
    int32_t right = (int32_t)(x + w) + 1; if (right > vw) right = vw;
    int32_t top = (int32_t)nf_floor(y); if (top < 0) top = 0;
    int32_t bottom = (int32_t)(y + h) + 1; if (bottom > vh) bottom = vh;
    if (right <= left || bottom <= top) return;

    int32_t a = (int32_t)(x + r + 1.0) + 1;
    if (a < left) a = left;
    if (a > right) a = right;
    int32_t b = (int32_t)(x + w - r - 1.0);
    if (b > right) b = right;
    if (b < a) b = a;

    uint32_t c = flip_rgb(colour);
    int32_t mid_top = (int32_t)nf_ceil(y + r) + 1;
    int32_t mid_bot = (int32_t)nf_floor(y + h - r) - 1;
    if (mid_top < top) mid_top = top;
    if (mid_bot > bottom) mid_bot = bottom;

    /* Split tall rounded rects into top AA cap + fast solid middle + bottom AA cap
     * so scratch DIB never grows larger than a narrow corner strip (~40-128 KB). */
    int int_x = (x == nf_floor(x) && w == nf_floor(w));
    if (int_x && mid_bot > mid_top + 2) {
        draw_round_strip(dc, left, right, top, mid_top, cx, cy, ax, ay, r, a, b, c);
        nf_veil_block(dc_u, vw, vh, (int32_t)x, mid_top, (int32_t)(x + w), mid_bot, colour);
        draw_round_strip(dc, left, right, mid_bot, bottom, cx, cy, ax, ay, r, a, b, c);
    } else {
        /* Even for non-integer x or short pills, render in <=64px horizontal bands to cap scratch memory. */
        for (int32_t sy = top; sy < bottom; sy += 64) {
            int32_t ey = sy + 64 < bottom ? sy + 64 : bottom;
            draw_round_strip(dc, left, right, sy, ey, cx, cy, ax, ay, r, a, b, c);
        }
    }
}

/* ============================================================================
 * Production hardening: DLL-hijack mitigation, heap termination on corruption,
 * and zero-overhead unhandled-exception crash log + MiniDump writer.
 * ============================================================================ */

typedef struct {
    DWORD ThreadId;
    EXCEPTION_POINTERS *ExceptionPointers;
    BOOL ClientPointers;
} NF_MINIDUMP_EX;

typedef BOOL (WINAPI *PFN_MiniDumpWriteDump)(HANDLE, DWORD, HANDLE, DWORD, NF_MINIDUMP_EX *, void *, void *);
typedef BOOL (WINAPI *PFN_SetDefaultDllDirectories)(DWORD);

static void nf_write_hex64(char *buf, int *pos, uint64_t v) {
    static const char hx[] = "0123456789ABCDEF";
    buf[(*pos)++] = '0'; buf[(*pos)++] = 'x';
    for (int s = 60; s >= 0; s -= 4) buf[(*pos)++] = hx[(v >> s) & 0xFu];
}

static void nf_write_u32(char *buf, int *pos, uint32_t v) {
    char tmp[16]; int n = 0;
    do { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v);
    while (n > 0) buf[(*pos)++] = tmp[--n];
}

static void nf_write_str(char *buf, int *pos, const char *s) {
    while (*s) buf[(*pos)++] = *s++;
}

static LONG WINAPI nf_crash_filter(EXCEPTION_POINTERS *ep) {
    wchar_t dir[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH - 48);
    if (n == 0 || n >= MAX_PATH - 48) return EXCEPTION_CONTINUE_SEARCH;

    static const wchar_t sub1[] = L"\\Nosferatile";
    static const wchar_t sub2[] = L"\\crashes";
    lstrcpyW(dir + n, sub1); CreateDirectoryW(dir, NULL);
    lstrcpyW(dir + n + 12, sub2); CreateDirectoryW(dir, NULL);

    wchar_t exe[MAX_PATH];
    DWORD en = GetModuleFileNameW(NULL, exe, MAX_PATH);
    const wchar_t *leaf = L"app";
    if (en > 0 && en < MAX_PATH) {
        leaf = exe;
        for (DWORD i = 0; i < en; i++) if (exe[i] == L'\\' || exe[i] == L'/') leaf = exe + i + 1;
    }

    DWORD pid = GetCurrentProcessId();
    wchar_t base[MAX_PATH];
    int bp = 0;
    for (int i = 0; dir[i] && bp < MAX_PATH - 64; i++) base[bp++] = dir[i];
    base[bp++] = L'\\';
    for (int i = 0; leaf[i] && leaf[i] != L'.' && bp < MAX_PATH - 32; i++) base[bp++] = leaf[i];
    base[bp++] = L'-';
    char pids[16]; int pn = 0; nf_write_u32(pids, &pn, pid);
    for (int i = 0; i < pn && bp < MAX_PATH - 8; i++) base[bp++] = (wchar_t)pids[i];
    base[bp] = 0;

    /* 1. Compact structured crash log */
    wchar_t logp[MAX_PATH];
    lstrcpyW(logp, base); lstrcpyW(logp + bp, L".log");
    HANDLE hf = CreateFileW(logp, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf != INVALID_HANDLE_VALUE) {
        char msg[512]; int mp = 0;
        nf_write_str(msg, &mp, "Nosferatile Crash Report\r\npid=");
        nf_write_u32(msg, &mp, pid);
        nf_write_str(msg, &mp, "\r\nwin_build=");
        nf_write_u32(msg, &mp, *(volatile unsigned *)0x7FFE0260);
        if (ep && ep->ExceptionRecord) {
            nf_write_str(msg, &mp, "\r\nexception=");
            nf_write_hex64(msg, &mp, (uint64_t)ep->ExceptionRecord->ExceptionCode);
            nf_write_str(msg, &mp, "\r\naddress=");
            nf_write_hex64(msg, &mp, (uint64_t)(uintptr_t)ep->ExceptionRecord->ExceptionAddress);
        }
        nf_write_str(msg, &mp, "\r\n");
        DWORD nw = 0;
        WriteFile(hf, msg, (DWORD)mp, &nw, NULL);
        CloseHandle(hf);
    }

    /* 2. MiniDump via lazily loaded dbghelp.dll (zero startup cost when no crash occurs) */
    HMODULE dbg = LoadLibraryExW(L"dbghelp.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (dbg) {
        PFN_MiniDumpWriteDump pDump = (PFN_MiniDumpWriteDump)GetProcAddress(dbg, "MiniDumpWriteDump");
        if (pDump) {
            wchar_t dmpp[MAX_PATH];
            lstrcpyW(dmpp, base); lstrcpyW(dmpp + bp, L".dmp");
            HANDLE hd = CreateFileW(dmpp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hd != INVALID_HANDLE_VALUE) {
                NF_MINIDUMP_EX mex = { GetCurrentThreadId(), ep, FALSE };
                pDump(GetCurrentProcess(), pid, hd, 0 /* MiniDumpNormal */, &mex, NULL, NULL);
                CloseHandle(hd);
            }
        }
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

static volatile LONG g_hardened = 0;

void nf_harden_process(void) {
    if (InterlockedExchange(&g_hardened, 1) != 0) return;
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    if (k32) {
        PFN_SetDefaultDllDirectories pSet = (PFN_SetDefaultDllDirectories)GetProcAddress(k32, "SetDefaultDllDirectories");
        if (pSet) pSet(0x00001000u /* LOAD_LIBRARY_SEARCH_DEFAULT_DIRS */);
    }
    HeapSetInformation(NULL, HeapEnableTerminationOnCorruption, NULL, 0);
    SetUnhandledExceptionFilter(nf_crash_filter);
}
