// Native zero-Explorer screen snipper for `diadem`:
//   - Win+Shift+S: interactive dimmed fullscreen overlay with drag-to-crop, live WxH badge, Esc cancel
//   - PrtSc / Alt+PrtSc: instant full-screen or active-window capture
//   - Copies cropped 32-bit DIB to Windows Clipboard (CF_DIB) AND saves PNG to Pictures\Screenshots via WIC
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <stdint.h>
#include <string.h>

extern void diadem_notify_toast(const wchar_t *title, const wchar_t *body);

static int      g_snip_open = 0;
static HWND     g_snip_hwnd = NULL;
static int      g_vx = 0, g_vy = 0, g_vw = 0, g_vh = 0;
static uint32_t *g_src_bits = NULL;
static uint32_t *g_dim_bits = NULL;
static HBITMAP  g_src_bmp = NULL;
static HBITMAP  g_dim_bmp = NULL;
static HDC      g_src_dc = NULL;
static HDC      g_dim_dc = NULL;
static int      g_drag = 0;
static int      g_x0 = 0, g_y0 = 0, g_x1 = 0, g_y1 = 0;
static uint32_t g_snip_accent = 0x005F37FFu;

static void snip_free_buffers(void) {
    if (g_src_dc) { DeleteDC(g_src_dc); g_src_dc = NULL; }
    if (g_dim_dc) { DeleteDC(g_dim_dc); g_dim_dc = NULL; }
    if (g_src_bmp) { DeleteObject(g_src_bmp); g_src_bmp = NULL; }
    if (g_dim_bmp) { DeleteObject(g_dim_bmp); g_dim_bmp = NULL; }
    g_src_bits = NULL;
    g_dim_bits = NULL;
}

static int snip_capture_desktop(void) {
    snip_free_buffers();
    g_vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    g_vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    g_vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    g_vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (g_vw <= 0 || g_vh <= 0) {
        g_vx = 0; g_vy = 0;
        g_vw = GetSystemMetrics(SM_CXSCREEN);
        g_vh = GetSystemMetrics(SM_CYSCREEN);
    }
    if (g_vw <= 0 || g_vh <= 0) return 0;

    HDC sdc = GetDC(NULL);
    if (!sdc) return 0;
    BITMAPINFO bi; ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = g_vw;
    bi.bmiHeader.biHeight = -g_vh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;

    g_src_dc = CreateCompatibleDC(sdc);
    g_dim_dc = CreateCompatibleDC(sdc);
    g_src_bmp = CreateDIBSection(g_src_dc, &bi, DIB_RGB_COLORS, (void **)&g_src_bits, NULL, 0);
    g_dim_bmp = CreateDIBSection(g_dim_dc, &bi, DIB_RGB_COLORS, (void **)&g_dim_bits, NULL, 0);
    if (!g_src_dc || !g_dim_dc || !g_src_bmp || !g_dim_bmp || !g_src_bits || !g_dim_bits) {
        ReleaseDC(NULL, sdc);
        snip_free_buffers();
        return 0;
    }
    SelectObject(g_src_dc, g_src_bmp);
    SelectObject(g_dim_dc, g_dim_bmp);
    BitBlt(g_src_dc, 0, 0, g_vw, g_vh, sdc, g_vx, g_vy, SRCCOPY | CAPTUREBLT);
    ReleaseDC(NULL, sdc);

    size_t n = (size_t)g_vw * (size_t)g_vh;
    for (size_t i = 0; i < n; i++) {
        uint32_t p = g_src_bits[i] | 0xFF000000u;
        g_src_bits[i] = p;
        /* 46% dimmed overlay */
        uint32_t r = (((p >> 16) & 255u) * 118u) >> 8;
        uint32_t g = (((p >> 8)  & 255u) * 118u) >> 8;
        uint32_t b = ((p & 255u) * 118u) >> 8;
        g_dim_bits[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
    return 1;
}

static void snip_copy_clipboard(int rx, int ry, int rw, int rh) {
    if (!g_src_bits || rw <= 0 || rh <= 0) return;
    size_t hdr = sizeof(BITMAPINFOHEADER);
    size_t stride = (size_t)rw * 4;
    size_t total = hdr + stride * (size_t)rh;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, total);
    if (!hg) return;
    uint8_t *dst = (uint8_t *)GlobalLock(hg);
    if (!dst) { GlobalFree(hg); return; }
    BITMAPINFOHEADER *bh = (BITMAPINFOHEADER *)dst;
    ZeroMemory(bh, hdr);
    bh->biSize = (DWORD)hdr;
    bh->biWidth = rw;
    bh->biHeight = rh; /* bottom-up CF_DIB for maximum app compatibility */
    bh->biPlanes = 1;
    bh->biBitCount = 32;
    bh->biCompression = BI_RGB;
    bh->biSizeImage = (DWORD)(stride * (size_t)rh);
    uint8_t *px = dst + hdr;
    for (int y = 0; y < rh; y++) {
        const uint32_t *src_row = g_src_bits + (size_t)(ry + (rh - 1 - y)) * (size_t)g_vw + (size_t)rx;
        memcpy(px + (size_t)y * stride, src_row, stride);
    }
    GlobalUnlock(hg);
    if (OpenClipboard(NULL)) {
        EmptyClipboard();
        if (!SetClipboardData(CF_DIB, hg)) GlobalFree(hg);
        CloseClipboard();
    } else {
        GlobalFree(hg);
    }
}

static void snip_save_png(int rx, int ry, int rw, int rh) {
    if (!g_src_bits || rw <= 0 || rh <= 0) return;
    wchar_t up[MAX_PATH] = {0};
    if (GetEnvironmentVariableW(L"USERPROFILE", up, MAX_PATH) == 0) return;
    wchar_t pic[MAX_PATH], dir[MAX_PATH], file[MAX_PATH];
    wsprintfW(pic, L"%ls\\Pictures", up);
    CreateDirectoryW(pic, NULL);
    wsprintfW(dir, L"%ls\\Screenshots", pic);
    CreateDirectoryW(dir, NULL);
    SYSTEMTIME st; GetLocalTime(&st);
    wsprintfW(file, L"%ls\\Necropane_%04u%02u%02u_%02u%02u%02u.png", dir,
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IWICImagingFactory *f = NULL;
    IWICStream *stream = NULL;
    IWICBitmapEncoder *enc = NULL;
    IWICBitmapFrameEncode *frm = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f)) && f) {
        if (SUCCEEDED(IWICImagingFactory_CreateStream(f, &stream)) && stream &&
            SUCCEEDED(IWICStream_InitializeFromFilename(stream, file, GENERIC_WRITE)) &&
            SUCCEEDED(IWICImagingFactory_CreateEncoder(f, &GUID_ContainerFormatPng, NULL, &enc)) && enc &&
            SUCCEEDED(IWICBitmapEncoder_Initialize(enc, (IStream *)stream, WICBitmapEncoderNoCache)) &&
            SUCCEEDED(IWICBitmapEncoder_CreateNewFrame(enc, &frm, NULL)) && frm &&
            SUCCEEDED(IWICBitmapFrameEncode_Initialize(frm, NULL)) &&
            SUCCEEDED(IWICBitmapFrameEncode_SetSize(frm, (UINT)rw, (UINT)rh))) {
            WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
            IWICBitmapFrameEncode_SetPixelFormat(frm, &fmt);
            size_t stride = (size_t)rw * 4;
            uint8_t *buf = (uint8_t *)VirtualAlloc(NULL, stride * (size_t)rh, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
            if (buf) {
                for (int y = 0; y < rh; y++) {
                    memcpy(buf + (size_t)y * stride, g_src_bits + (size_t)(ry + y) * (size_t)g_vw + (size_t)rx, stride);
                }
                if (SUCCEEDED(IWICBitmapFrameEncode_WritePixels(frm, (UINT)rh, (UINT)stride, (UINT)(stride * (size_t)rh), buf))) {
                    IWICBitmapFrameEncode_Commit(frm);
                    IWICBitmapEncoder_Commit(enc);
                }
                VirtualFree(buf, 0, MEM_RELEASE);
            }
        }
    }
    if (frm) IWICBitmapFrameEncode_Release(frm);
    if (enc) IWICBitmapEncoder_Release(enc);
    if (stream) IWICStream_Release(stream);
    if (f) IWICImagingFactory_Release(f);
}

static void snip_commit(int rx, int ry, int rw, int rh) {
    if (rx < 0) { rw += rx; rx = 0; }
    if (ry < 0) { rh += ry; ry = 0; }
    if (rx + rw > g_vw) rw = g_vw - rx;
    if (ry + rh > g_vh) rh = g_vh - ry;
    if (rw < 4 || rh < 4) return;
    snip_copy_clipboard(rx, ry, rw, rh);
    snip_save_png(rx, ry, rw, rh);
    wchar_t body[128];
    wsprintfW(body, L"%d x %d copied to clipboard & saved to Pictures\\Screenshots", rw, rh);
    diadem_notify_toast(L"Screenshot captured", body);
}

static LRESULT CALLBACK snip_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        if (g_dim_dc && g_src_dc) {
            BitBlt(dc, 0, 0, g_vw, g_vh, g_dim_dc, 0, 0, SRCCOPY);
            if (g_drag) {
                int lx = g_x0 < g_x1 ? g_x0 : g_x1;
                int rx = g_x0 < g_x1 ? g_x1 : g_x0;
                int ty = g_y0 < g_y1 ? g_y0 : g_y1;
                int by = g_y0 < g_y1 ? g_y1 : g_y0;
                int rw = rx - lx, rh = by - ty;
                if (rw > 2 && rh > 2) {
                    BitBlt(dc, lx, ty, rw, rh, g_src_dc, lx, ty, SRCCOPY);
                    HPEN pen = CreatePen(PS_SOLID, 2, g_snip_accent);
                    HGDIOBJ op = SelectObject(dc, pen);
                    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
                    Rectangle(dc, lx, ty, rx, by);
                    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(pen);
                    wchar_t dim[48]; wsprintfW(dim, L" %d x %d ", rw, rh);
                    SetBkMode(dc, OPAQUE);
                    SetBkColor(dc, 0x00130E11u);
                    SetTextColor(dc, 0x00F2EDF0u);
                    int ly = ty > 28 ? ty - 24 : ty + 6;
                    TextOutW(dc, lx + 4, ly, dim, lstrlenW(dim));
                }
            }
        }
        EndPaint(h, &ps);
        return 0;
    }
    if (m == WM_LBUTTONDOWN) {
        g_drag = 1;
        g_x0 = g_x1 = (int)(short)LOWORD(l);
        g_y0 = g_y1 = (int)(short)HIWORD(l);
        SetCapture(h);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (m == WM_MOUSEMOVE && g_drag) {
        g_x1 = (int)(short)LOWORD(l);
        g_y1 = (int)(short)HIWORD(l);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (m == WM_LBUTTONUP && g_drag) {
        g_drag = 0;
        ReleaseCapture();
        int lx = g_x0 < g_x1 ? g_x0 : g_x1;
        int rx = g_x0 < g_x1 ? g_x1 : g_x0;
        int ty = g_y0 < g_y1 ? g_y0 : g_y1;
        int by = g_y0 < g_y1 ? g_y1 : g_y0;
        ShowWindow(h, SW_HIDE);
        snip_commit(lx, ty, rx - lx, by - ty);
        DestroyWindow(h);
        return 0;
    }
    if (m == WM_RBUTTONDOWN || (m == WM_KEYDOWN && w == VK_ESCAPE)) {
        g_drag = 0;
        ReleaseCapture();
        DestroyWindow(h);
        return 0;
    }
    if (m == WM_DESTROY) {
        g_snip_hwnd = NULL;
        g_snip_open = 0;
        snip_free_buffers();
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* mode: 0 = interactive region snip (Win+Shift+S), 1 = full screen (PrtSc), 2 = foreground window (Alt+PrtSc) */
void diadem_snip_start(int32_t mode, uint32_t accent) {
    if (g_snip_open) return;
    if (accent) g_snip_accent = accent;
    HWND fg = (mode == 2) ? GetForegroundWindow() : NULL;
    RECT fgr; ZeroMemory(&fgr, sizeof(fgr));
    if (fg) GetWindowRect(fg, &fgr);

    if (!snip_capture_desktop()) return;
    if (mode == 1) {
        snip_commit(0, 0, g_vw, g_vh);
        snip_free_buffers();
        return;
    }
    if (mode == 2 && fg && fgr.right > fgr.left && fgr.bottom > fgr.top) {
        snip_commit(fgr.left - g_vx, fgr.top - g_vy, fgr.right - fgr.left, fgr.bottom - fgr.top);
        snip_free_buffers();
        return;
    }

    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc; ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = snip_proc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32515)); /* IDC_CROSS */
    wc.lpszClassName = L"DiademSnipOverlay";
    RegisterClassW(&wc);
    g_drag = 0;
    g_snip_open = 1;
    g_snip_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"DiademSnipOverlay", L"DiademSnip",
        WS_POPUP | WS_VISIBLE, g_vx, g_vy, g_vw, g_vh, NULL, NULL, hi, NULL);
    if (!g_snip_hwnd) {
        g_snip_open = 0;
        snip_free_buffers();
        return;
    }
    SetForegroundWindow(g_snip_hwnd);
    SetFocus(g_snip_hwnd);
}
