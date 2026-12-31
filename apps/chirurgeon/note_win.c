#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <richedit.h>
#include <commdlg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static HMODULE g_richedit_mod = NULL;

int32_t chir_load_richedit(void) {
    if (!g_richedit_mod) {
        g_richedit_mod = LoadLibraryW(L"Msftedit.dll");
    }
    return g_richedit_mod ? 1 : 0;
}

uint64_t chir_re_create(uint64_t parent, int32_t word_wrap) {
    chir_load_richedit();
    const wchar_t *cls = g_richedit_mod ? L"RICHEDIT50W" : L"EDIT";
    DWORD style = WS_CHILD | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL | ES_WANTRETURN;
    if (!word_wrap) style |= ES_AUTOHSCROLL;
    HWND h = CreateWindowExW(
        0, cls, L"", style,
        0, 120, 800, 400,
        (HWND)(uintptr_t)parent, (HMENU)(uintptr_t)1001, GetModuleHandleW(NULL), NULL
    );
    if (!h) return 0;
    if (g_richedit_mod) {
        SendMessageW(h, EM_SETTEXTMODE, TM_PLAINTEXT, 0);
        SendMessageW(h, EM_EXLIMITTEXT, 0, (LPARAM)0x7FFFFFFE);
        SendMessageW(h, EM_SETUNDOLIMIT, 1000, 0);
        SendMessageW(h, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE);
        SendMessageW(h, EM_SETTARGETDEVICE, 0, word_wrap ? 0 : 1);
    }
    SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(12, 12));
    return (uint64_t)(uintptr_t)h;
}

void chir_re_theme(uint64_t hwnd, uint32_t bg, uint32_t fg, uint64_t hfont, uint32_t zoom) {
    HWND h = (HWND)(uintptr_t)hwnd;
    if (!h) return;
    LRESULT dirty = SendMessageW(h, EM_GETMODIFY, 0, 0);
    if (hfont) {
        SendMessageW(h, WM_SETFONT, (WPARAM)(uintptr_t)hfont, TRUE);
    }
    if (g_richedit_mod) {
        SendMessageW(h, EM_SETBKGNDCOLOR, 0, (LPARAM)bg);
        CHARFORMAT2W cf;
        memset(&cf, 0, sizeof(cf));
        cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_COLOR;
        cf.crTextColor = fg;
        SendMessageW(h, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
        SendMessageW(h, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
        if (zoom >= 20 && zoom <= 500) {
            SendMessageW(h, EM_SETZOOM, (WPARAM)zoom, 100);
        }
    }
    SendMessageW(h, EM_SETMODIFY, (WPARAM)dirty, 0);
}

void chir_set_ctrl_font(uint64_t hwnd, uint64_t hfont) {
    if (hwnd && hfont) {
        SendMessageW((HWND)(uintptr_t)hwnd, WM_SETFONT, (WPARAM)(uintptr_t)hfont, TRUE);
    }
}

uint64_t chir_ctl_edit_color(uint64_t hdc, uint32_t bg, uint32_t fg) {
    HDC dc = (HDC)(uintptr_t)hdc;
    SetTextColor(dc, (COLORREF)fg);
    SetBkColor(dc, (COLORREF)bg);
    SetBkMode(dc, OPAQUE);
    SetDCBrushColor(dc, (COLORREF)bg);
    return (uint64_t)(uintptr_t)GetStockObject(DC_BRUSH);
}

void chir_re_wrap(uint64_t hwnd, int32_t word_wrap) {
    HWND h = (HWND)(uintptr_t)hwnd;
    if (!h || !g_richedit_mod) return;
    SendMessageW(h, EM_SETTARGETDEVICE, 0, word_wrap ? 0 : 1);
    SendMessageW(h, EM_SCROLLCARET, 0, 0);
}

void chir_re_zoom(uint64_t hwnd, uint32_t zoom) {
    HWND h = (HWND)(uintptr_t)hwnd;
    if (!h || !g_richedit_mod) return;
    SendMessageW(h, EM_SETZOOM, (WPARAM)zoom, 100);
}

void chir_re_get_sel(uint64_t hwnd, int32_t *cp_min, int32_t *cp_max) {
    HWND h = (HWND)(uintptr_t)hwnd;
    if (!h) { if (cp_min) *cp_min = 0; if (cp_max) *cp_max = 0; return; }
    if (g_richedit_mod) {
        CHARRANGE cr = {0, 0};
        SendMessageW(h, EM_EXGETSEL, 0, (LPARAM)&cr);
        if (cp_min) *cp_min = cr.cpMin;
        if (cp_max) *cp_max = cr.cpMax;
    } else {
        DWORD s = 0, e = 0;
        SendMessageW(h, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
        if (cp_min) *cp_min = (int32_t)s;
        if (cp_max) *cp_max = (int32_t)e;
    }
}

void chir_re_set_sel(uint64_t hwnd, int32_t cp_min, int32_t cp_max) {
    HWND h = (HWND)(uintptr_t)hwnd;
    if (!h) return;
    if (g_richedit_mod) {
        CHARRANGE cr = {cp_min, cp_max};
        SendMessageW(h, EM_EXSETSEL, 0, (LPARAM)&cr);
    } else {
        SendMessageW(h, EM_SETSEL, (WPARAM)cp_min, (LPARAM)cp_max);
    }
    SendMessageW(h, EM_SCROLLCARET, 0, 0);
}

int32_t chir_re_cmd(uint64_t hwnd, int32_t op, int32_t arg) {
    HWND h = (HWND)(uintptr_t)hwnd;
    if (!h) return 0;
    switch (op) {
        case 0: return (int32_t)SendMessageW(h, EM_GETMODIFY, 0, 0);
        case 1: SendMessageW(h, EM_SETMODIFY, (WPARAM)arg, 0); return 1;
        case 2: SendMessageW(h, EM_EMPTYUNDOBUFFER, 0, 0); return 1;
        case 3: SendMessageW(h, EM_UNDO, 0, 0); return 1;
        case 4: SendMessageW(h, EM_REDO, 0, 0); return 1;
        case 5: SendMessageW(h, EM_SETSEL, 0, -1); return 1;
        case 6: SendMessageW(h, WM_CUT, 0, 0); return 1;
        case 7: SendMessageW(h, WM_COPY, 0, 0); return 1;
        case 8: SendMessageW(h, WM_PASTE, 0, 0); return 1;
        case 9: return (int32_t)GetWindowTextLengthW(h);
        default: return 0;
    }
}

void chir_re_replace_sel(uint64_t hwnd, const uint16_t *wtxt) {
    HWND h = (HWND)(uintptr_t)hwnd;
    if (!h || !wtxt) return;
    SendMessageW(h, EM_REPLACESEL, TRUE, (LPARAM)wtxt);
}

static void re_set_text_color(HWND h, uint32_t col) {
    LRESULT dirty = SendMessageW(h, EM_GETMODIFY, 0, 0);
    CHARFORMAT2W cf;
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR;
    cf.crTextColor = (COLORREF)col;
    SendMessageW(h, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
    SendMessageW(h, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
    SendMessageW(h, EM_SETMODIFY, (WPARAM)dirty, 0);
}

static int32_t print_re_pages(HWND e, HDC dc, RECT area, uint32_t screen_fg, int do_doc_pages) {
    POINT scroll = {0, 0};
    SendMessageW(e, EM_GETSCROLLPOS, 0, (LPARAM)&scroll);
    LRESULT first_line = SendMessageW(e, EM_GETFIRSTVISIBLELINE, 0, 0);
    BOOL visible = IsWindowVisible(e);
    if (visible) SendMessageW(e, WM_SETREDRAW, FALSE, 0);

    re_set_text_color(e, 0x00000000); /* black ink on white paper */
    GETTEXTLENGTHEX gtl = { GTL_NUMCHARS | GTL_PRECISE, 1200 };
    int32_t total = (int32_t)SendMessageW(e, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    int32_t at = 0;
    int32_t pages = 0;
    while (at < total || (total == 0 && pages == 0)) {
        if (do_doc_pages) StartPage(dc);
        FORMATRANGE fr;
        memset(&fr, 0, sizeof(fr));
        fr.hdc = dc;
        fr.hdcTarget = dc;
        fr.rc = area;
        fr.rcPage = area;
        fr.chrg.cpMin = at;
        fr.chrg.cpMax = -1;
        int32_t next = (int32_t)SendMessageW(e, EM_FORMATRANGE, TRUE, (LPARAM)&fr);
        if (do_doc_pages) EndPage(dc);
        pages++;
        if (next <= at || total == 0) break;
        at = next;
    }
    SendMessageW(e, EM_FORMATRANGE, 0, 0);

    re_set_text_color(e, screen_fg);
    SendMessageW(e, EM_LINEINDEX, (WPARAM)first_line, 0);
    SendMessageW(e, EM_SETSCROLLPOS, 0, (LPARAM)&scroll);
    if (visible) {
        SendMessageW(e, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(e, NULL, TRUE);
    }
    return pages;
}

int32_t chir_re_print(uint64_t parent, uint64_t edit_hwnd, const uint16_t *title, uint32_t screen_fg) {
    HWND e = (HWND)(uintptr_t)edit_hwnd;
    if (!e || !g_richedit_mod) return 0;
    PRINTDLGW pd;
    memset(&pd, 0, sizeof(pd));
    pd.lStructSize = sizeof(pd);
    pd.hwndOwner = (HWND)(uintptr_t)parent;
    pd.Flags = PD_RETURNDC | PD_NOSELECTION | PD_NOPAGENUMS;
    if (!PrintDlgW(&pd) || !pd.hDC) return 0;

    HDC dc = pd.hDC;
    DOCINFOW di;
    memset(&di, 0, sizeof(di));
    di.cbSize = sizeof(di);
    di.lpszDocName = title ? (const wchar_t *)title : L"Document";

    int logx = GetDeviceCaps(dc, LOGPIXELSX); if (logx <= 0) logx = 96;
    int logy = GetDeviceCaps(dc, LOGPIXELSY); if (logy <= 0) logy = 96;
    int w_tw = GetDeviceCaps(dc, HORZRES) * 1440 / logx;
    int h_tw = GetDeviceCaps(dc, VERTRES) * 1440 / logy;
    int margin = 1134;
    RECT area = { margin, margin, w_tw - margin, h_tw - margin };
    int32_t ok = 0;
    if (StartDocW(dc, &di) > 0) {
        int copies = pd.nCopies > 0 ? pd.nCopies : 1;
        for (int c = 0; c < copies; c++) {
            print_re_pages(e, dc, area, screen_fg, 1);
        }
        EndDoc(dc);
        ok = 1;
    }
    DeleteDC(dc);
    return ok;
}

/* Headless print-to-DIB verification test: proves dark-theme RichEdit prints dark ink on white paper
   and restores original screen color without touching any real printer. Returns count of dark pixels. */
int32_t chir_re_print_test(void) {
    if (!chir_load_richedit()) return -1;
    HWND e = CreateWindowExW(0, L"RICHEDIT50W", L"", ES_MULTILINE, 0, 0, 200, 200, HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL);
    if (!e) return -2;
    SendMessageW(e, EM_SETTEXTMODE, TM_PLAINTEXT, 0);
    CHARFORMAT2W cf;
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_SIZE | CFM_COLOR;
    cf.yHeight = 24 * 20;
    cf.crTextColor = 0x00F0F0F0;
    SendMessageW(e, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
    SetWindowTextW(e, L"MMMM MMMM");
    SendMessageW(e, EM_SETBKGNDCOLOR, 0, 0x00FFFFFF);
    re_set_text_color(e, 0x00F0F0F0);
    SendMessageW(e, EM_SETMODIFY, 0, 0);

    const int SIDE = 200;
    HDC dc = CreateCompatibleDC(NULL);
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = SIDE;
    bi.bmiHeader.biHeight = -SIDE;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    uint32_t *bits = NULL;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    HGDIOBJ old = SelectObject(dc, bmp);
    for (int i = 0; i < SIDE * SIDE; i++) bits[i] = 0x00FFFFFF;

    int logx = GetDeviceCaps(dc, LOGPIXELSX); if (logx <= 0) logx = 96;
    int tw = SIDE * 1440 / logx;
    RECT area = { 0, 0, tw, tw };
    print_re_pages(e, dc, area, 0x00F0F0F0, 0);
    GdiFlush();

    int32_t dark = 0;
    for (int i = 0; i < SIDE * SIDE; i++) {
        uint32_t p = bits[i];
        if ((p & 0xFF) < 0x80 && ((p >> 8) & 0xFF) < 0x80 && ((p >> 16) & 0xFF) < 0x80) dark++;
    }
    /* Verify screen color was restored */
    CHARFORMAT2W after;
    memset(&after, 0, sizeof(after));
    after.cbSize = sizeof(after);
    SendMessageW(e, EM_GETCHARFORMAT, SCF_DEFAULT, (LPARAM)&after);
    if ((after.crTextColor & 0x00FFFFFF) != 0x00F0F0F0) dark = -3;

    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    DestroyWindow(e);
    return dark;
}

int32_t chir_choose_font(uint64_t parent, uint16_t *face32, int32_t *height, int32_t *weight, int32_t *italic) {
    if (!face32 || !height || !weight || !italic) return 0;
    LOGFONTW lf;
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = *height;
    lf.lfWeight = *weight;
    lf.lfItalic = (BYTE)(*italic ? 1 : 0);
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(lf.lfFaceName, (const wchar_t *)face32, 31);
    lf.lfFaceName[31] = 0;

    CHOOSEFONTW cf;
    memset(&cf, 0, sizeof(cf));
    cf.lStructSize = sizeof(cf);
    cf.hwndOwner = (HWND)(uintptr_t)parent;
    cf.lpLogFont = &lf;
    cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT;
    if (!ChooseFontW(&cf)) return 0;

    *height = lf.lfHeight;
    *weight = lf.lfWeight;
    *italic = lf.lfItalic ? 1 : 0;
    wcsncpy((wchar_t *)face32, lf.lfFaceName, 31);
    face32[31] = 0;
    return 1;
}

int32_t chir_ansi_to_utf16(const uint8_t *src, int32_t slen, uint16_t *dst, int32_t dcap) {
    if (slen == 0) return 0;
    if (!src || slen < 0 || !dst || dcap <= 0) return -1;
    int n = MultiByteToWideChar(CP_ACP, 0, (const char *)src, slen, (LPWSTR)dst, dcap);
    if (n <= 0) return -1;
    for (int i = 0; i < n; i++) {
        if (dst[i] == 0xFFFD || dst[i] == 0) return -1;
    }
    return n;
}

int32_t chir_utf16_to_ansi(const uint16_t *src, int32_t slen, uint8_t *dst, int32_t dcap) {
    if (slen == 0) return 0;
    if (!src || slen < 0 || !dst || dcap <= 0) return -1;
    int n = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)src, slen, (LPSTR)dst, dcap, NULL, NULL);
    if (n <= 0) return -1;
    uint16_t *rt = (uint16_t *)HeapAlloc(GetProcessHeap(), 0, (size_t)(slen + 4) * sizeof(uint16_t));
    if (!rt) return -1;
    int rn = MultiByteToWideChar(CP_ACP, 0, (const char *)dst, n, (LPWSTR)rt, slen + 2);
    int same = (rn == slen) && (memcmp(rt, src, (size_t)slen * sizeof(uint16_t)) == 0);
    HeapFree(GetProcessHeap(), 0, rt);
    return same ? n : -1;
}

/* Atomic file write beside target: temp -> WriteFile -> FlushFileBuffers -> ReplaceFileW / MoveFileExW.
   fail_stage (for write-safety tests): 0=normal, 1=abort mid-write after partial bytes, 2=abort after flush before swap. */
int32_t chir_write_atomic(const uint16_t *path, const uint8_t *data, uint32_t len, int32_t fail_stage) {
    if (!path || path[0] == 0) return 0;
    size_t plen = wcslen((const wchar_t *)path);
    wchar_t *tmp = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (plen + 32) * sizeof(wchar_t));
    if (!tmp) return 0;
    swprintf(tmp, plen + 32, L"%ls.%lu.tmp", (const wchar_t *)path, (unsigned long)GetCurrentProcessId());

    HANDLE hf = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) {
        HeapFree(GetProcessHeap(), 0, tmp);
        return 0;
    }

    BOOL ok = TRUE;
    if (fail_stage == 1) {
        uint32_t half = len / 2;
        DWORD nw = 0;
        if (half > 0 && data) WriteFile(hf, data, half, &nw, NULL);
        ok = FALSE;
    } else if (len > 0 && data) {
        uint32_t off = 0;
        while (off < len) {
            DWORD nw = 0;
            if (!WriteFile(hf, data + off, len - off, &nw, NULL) || nw == 0) {
                ok = FALSE;
                break;
            }
            off += nw;
        }
    }
    if (ok && !FlushFileBuffers(hf)) ok = FALSE;
    CloseHandle(hf);

    if (ok && fail_stage == 2) {
        ok = FALSE;
    }

    if (ok) {
        if (!ReplaceFileW((const wchar_t *)path, tmp, NULL, REPLACEFILE_IGNORE_MERGE_ERRORS, NULL, NULL)) {
            DWORD err = GetLastError();
            if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
                ok = MoveFileExW(tmp, (const wchar_t *)path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
            } else {
                ok = FALSE;
            }
        }
    }
    if (!ok) {
        DeleteFileW(tmp);
    }
    HeapFree(GetProcessHeap(), 0, tmp);
    return ok ? 1 : 0;
}

uint64_t chir_lock_file_excl(const uint16_t *path) {
    HANDLE h = CreateFileW((const wchar_t *)path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    return (h == INVALID_HANDLE_VALUE) ? 0 : (uint64_t)(uintptr_t)h;
}

void chir_unlock_file(uint64_t h) {
    if (h) CloseHandle((HANDLE)(uintptr_t)h);
}

int32_t chir_format_datetime(uint16_t *buf, int32_t cap) {
    if (!buf || cap < 32) return 0;
    SYSTEMTIME st;
    GetLocalTime(&st);
    int n = swprintf((wchar_t *)buf, (size_t)cap, L"%02u:%02u %04u-%02u-%02u",
                     st.wHour, st.wMinute, st.wYear, st.wMonth, st.wDay);
    return (n > 0 && n < cap) ? n : 0;
}

uint64_t chir_get_focus(void) {
    return (uint64_t)(uintptr_t)GetFocus();
}
