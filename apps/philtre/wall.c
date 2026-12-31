#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <stdint.h>
#include <string.h>

typedef HRESULT (WINAPI *PFN_CoInitializeEx)(LPVOID, DWORD);
typedef void    (WINAPI *PFN_CoUninitialize)(void);
typedef HRESULT (WINAPI *PFN_CoCreateInstance)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *);

static const GUID CLSID_WIC_LOCAL = {0xcacaf262, 0x9370, 0x4615, {0xa1,0x3b,0x9f,0x55,0x39,0xda,0x4c,0x0a}};
static const GUID IID_WIC_LOCAL   = {0xec5ec8a9, 0xc395, 0x4314, {0x9c,0x77,0x54,0xd7,0xa9,0x35,0xff,0x70}};
static const GUID FMT_32BPP_BGRA  = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1,0x85,0x3d,0x77,0x76,0x8d,0xc9,0x10}};

/* Compact preview wallpaper buffer (max 480x120 BGRA -> <= 230 KB single allocation). */
static CRITICAL_SECTION g_cs;
static int g_cs_init = 0;
static uint8_t *g_wall_px = NULL;
static uint32_t g_wall_w = 0;
static uint32_t g_wall_h = 0;
static volatile LONG g_wall_state = 0; /* 0=idle, 1=loading, 2=ready, 3=none */

static void ensure_cs(void) {
    if (!g_cs_init) {
        InitializeCriticalSection(&g_cs);
        g_cs_init = 1;
    }
}

/* Computes aspect-preserving target dimensions <= (max_w, max_h) and decodes into caller buffer or newly allocated exact buffer. */
static int decode_wic_stream(IWICImagingFactory *wic, IStream *stm, uint32_t max_w, uint32_t max_h,
                             uint8_t *out_bgra, uint32_t out_cap, uint8_t **alloc_out, uint32_t *out_w, uint32_t *out_h) {
    if (!wic || !stm || !out_w || !out_h) return 0;
    *out_w = 0; *out_h = 0;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *conv = NULL;
    uint8_t *owned = NULL;
    int ok = 0;
    if (SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(wic, stm, NULL, WICDecodeMetadataCacheOnDemand, &dec)) && dec) {
        if (SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &frame)) && frame) {
            UINT w = 0, h = 0;
            if (SUCCEEDED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) && w > 0 && h > 0) {
                UINT tw = w, th = h;
                if (tw > max_w) { th = (UINT)(((uint64_t)th * max_w) / tw); tw = max_w; }
                if (th > max_h) { tw = (UINT)(((uint64_t)tw * max_h) / th); th = max_h; }
                if (tw == 0) tw = 1;
                if (th == 0) th = 1;
                uint32_t bytes = tw * th * 4;
                uint8_t *dst = out_bgra;
                if (!dst && alloc_out) {
                    owned = (uint8_t *)HeapAlloc(GetProcessHeap(), 0, bytes);
                    dst = owned;
                }
                if (dst && (out_bgra == NULL || bytes <= out_cap)) {
                    if (SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(wic, &scaler)) && scaler &&
                        SUCCEEDED(IWICBitmapScaler_Initialize(scaler, (IWICBitmapSource *)frame, tw, th, WICBitmapInterpolationModeFant)) &&
                        SUCCEEDED(IWICImagingFactory_CreateFormatConverter(wic, &conv)) && conv &&
                        SUCCEEDED(IWICFormatConverter_Initialize(conv, (IWICBitmapSource *)scaler, &FMT_32BPP_BGRA, WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom)) &&
                        SUCCEEDED(IWICFormatConverter_CopyPixels(conv, NULL, tw * 4, bytes, dst))) {
                        *out_w = tw; *out_h = th;
                        if (alloc_out) { *alloc_out = owned; owned = NULL; }
                        ok = 1;
                    }
                }
            }
        }
    }
    if (owned) HeapFree(GetProcessHeap(), 0, owned);
    if (conv) IWICFormatConverter_Release(conv);
    if (scaler) IWICBitmapScaler_Release(scaler);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (dec) IWICBitmapDecoder_Release(dec);
    return ok;
}

/* Pure testable WIC memory decoder (dynamically loads ole32.dll so normal runs without wallpaper never map COM/WIC). */
uint32_t philtre_decode_image(const uint8_t *bytes, uint32_t len, uint32_t max_w, uint32_t max_h,
                              uint8_t *out_bgra, uint32_t out_cap, uint32_t *out_w, uint32_t *out_h) {
    if (!bytes || len == 0 || !out_bgra || !out_w || !out_h) return 0;
    HMODULE ole = LoadLibraryW(L"ole32.dll");
    if (!ole) return 0;
    PFN_CoInitializeEx pInit = (PFN_CoInitializeEx)GetProcAddress(ole, "CoInitializeEx");
    PFN_CoCreateInstance pCreate = (PFN_CoCreateInstance)GetProcAddress(ole, "CoCreateInstance");
    if (!pInit || !pCreate) { FreeLibrary(ole); return 0; }
    pInit(NULL, COINIT_MULTITHREADED);
    IWICImagingFactory *wic = NULL;
    uint32_t ok = 0;
    if (SUCCEEDED(pCreate(&CLSID_WIC_LOCAL, NULL, CLSCTX_INPROC_SERVER, &IID_WIC_LOCAL, (void **)&wic)) && wic) {
        IWICStream *wstm = NULL;
        if (SUCCEEDED(IWICImagingFactory_CreateStream(wic, &wstm)) && wstm) {
            if (SUCCEEDED(IWICStream_InitializeFromMemory(wstm, (BYTE *)bytes, len))) {
                ok = (uint32_t)decode_wic_stream(wic, (IStream *)wstm, max_w, max_h, out_bgra, out_cap, NULL, out_w, out_h);
            }
            IWICStream_Release(wstm);
        }
        IWICImagingFactory_Release(wic);
    }
    return ok;
}

typedef struct {
    HWND hwnd;
    uint32_t msg;
} WallJob;

static DWORD WINAPI wall_thread(LPVOID arg) {
    WallJob *job = (WallJob *)arg;
    HWND hwnd = job->hwnd;
    uint32_t msg = job->msg;
    HeapFree(GetProcessHeap(), 0, job);

    /* Respect OXID_PLAIN env var: avoid mapping ole32/WIC completely when using gradient fallback. */
    WCHAR plain[8];
    if (GetEnvironmentVariableW(L"OXID_PLAIN", plain, 8) > 0) {
        InterlockedExchange(&g_wall_state, 3);
        if (hwnd) PostMessageW(hwnd, msg, 0, 0);
        return 0;
    }

    WCHAR path[520];
    ZeroMemory(path, sizeof(path));
    DWORD ov = GetEnvironmentVariableW(L"OXID_WALLPAPER", path, 520);
    if (ov == 0 || ov >= 520) {
        path[0] = 0;
        SystemParametersInfoW(SPI_GETDESKWALLPAPER, 520, path, 0);
    }
    DWORD attr = path[0] ? GetFileAttributesW(path) : INVALID_FILE_ATTRIBUTES;
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        WCHAR appd[380];
        DWORD n = GetEnvironmentVariableW(L"APPDATA", appd, 380);
        if (n > 0 && n < 320) {
            lstrcpyW(path, appd);
            lstrcatW(path, L"\\Microsoft\\Windows\\Themes\\TranscodedWallpaper");
            attr = GetFileAttributesW(path);
        }
    }
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        InterlockedExchange(&g_wall_state, 3);
        if (hwnd) PostMessageW(hwnd, msg, 0, 0);
        return 0;
    }

    HMODULE ole = LoadLibraryW(L"ole32.dll");
    if (!ole) { InterlockedExchange(&g_wall_state, 3); return 0; }
    PFN_CoInitializeEx pInit = (PFN_CoInitializeEx)GetProcAddress(ole, "CoInitializeEx");
    PFN_CoUninitialize pUninit = (PFN_CoUninitialize)GetProcAddress(ole, "CoUninitialize");
    PFN_CoCreateInstance pCreate = (PFN_CoCreateInstance)GetProcAddress(ole, "CoCreateInstance");
    uint8_t *fit = NULL;
    uint32_t w = 0, h = 0;
    int ok = 0;
    if (pInit && pCreate) {
        pInit(NULL, COINIT_MULTITHREADED);
        IWICImagingFactory *wic = NULL;
        if (SUCCEEDED(pCreate(&CLSID_WIC_LOCAL, NULL, CLSCTX_INPROC_SERVER, &IID_WIC_LOCAL, (void **)&wic)) && wic) {
            IWICStream *wstm = NULL;
            if (SUCCEEDED(IWICImagingFactory_CreateStream(wic, &wstm)) && wstm) {
                if (SUCCEEDED(IWICStream_InitializeFromFilename(wstm, path, GENERIC_READ))) {
                    ok = decode_wic_stream(wic, (IStream *)wstm, 480, 120, NULL, 0, &fit, &w, &h);
                }
                IWICStream_Release(wstm);
            }
            IWICImagingFactory_Release(wic);
        }
        if (pUninit) pUninit();
    }
    FreeLibrary(ole);

    ensure_cs();
    EnterCriticalSection(&g_cs);
    if (ok && fit && w > 0 && h > 0) {
        if (g_wall_px) HeapFree(GetProcessHeap(), 0, g_wall_px);
        g_wall_px = fit; g_wall_w = w; g_wall_h = h;
        InterlockedExchange(&g_wall_state, 2);
    } else {
        if (fit) HeapFree(GetProcessHeap(), 0, fit);
        InterlockedExchange(&g_wall_state, 3);
    }
    LeaveCriticalSection(&g_cs);
    if (hwnd) PostMessageW(hwnd, msg, 0, 0);
    return 0;
}

void philtre_start_wallpaper(HWND hwnd, uint32_t msg) {
    ensure_cs();
    if (InterlockedCompareExchange(&g_wall_state, 1, 0) != 0) return;
    WallJob *job = (WallJob *)HeapAlloc(GetProcessHeap(), 0, sizeof(WallJob));
    if (!job) { InterlockedExchange(&g_wall_state, 3); return; }
    job->hwnd = hwnd; job->msg = msg;
    HANDLE th = CreateThread(NULL, 0, wall_thread, job, 0, NULL);
    if (th) CloseHandle(th);
    else { HeapFree(GetProcessHeap(), 0, job); InterlockedExchange(&g_wall_state, 3); }
}

uint64_t philtre_get_wallpaper(uint32_t *out_w, uint32_t *out_h) {
    if (InterlockedCompareExchange(&g_wall_state, 2, 2) != 2) return 0;
    ensure_cs();
    EnterCriticalSection(&g_cs);
    uint64_t ptr = (uint64_t)(uintptr_t)g_wall_px;
    if (out_w) *out_w = g_wall_w;
    if (out_h) *out_h = g_wall_h;
    LeaveCriticalSection(&g_cs);
    return ptr;
}
