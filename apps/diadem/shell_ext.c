// Shell & desktop extensions for `diadem`:
//   1. Dynamic taskbar pinned apps + drag-to-reorder persistence (%APPDATA%\WinRust\diadem-pins.txt)
//   2. Live GPU-composited DWM window thumbnails for the custom Alt+Tab switcher
//   3. Safe `explorer.exe /select,...` interception via IShellWindows COM (hands filesystem folders
//      to Vena while leaving Control Panel and virtual namespaces 100% untouched!)
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <exdisp.h>
#include <shldisp.h>
#include <oleauto.h>
#include <dwmapi.h>
#include <stdint.h>
#include <string.h>

/* ============================================================================
 * 1. DYNAMIC PINNED TASKBAR APPS (%APPDATA%\WinRust\diadem-pins.txt)
 * ============================================================================ */
#define MAX_PINS 12

typedef struct {
    wchar_t path[MAX_PATH];
    HICON   icon;
    int     icon_loaded;
} PinItem;

static PinItem g_pins[MAX_PINS];
static int     g_pin_cnt = 0;
static int     g_pins_loaded = 0;

static int pins_cfg_path(wchar_t *out, DWORD cap) {
    wchar_t ad[MAX_PATH] = {0};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", ad, MAX_PATH);
    if (n == 0 || n >= MAX_PATH - 40 || cap < MAX_PATH) return 0;
    wchar_t dir[MAX_PATH];
    wsprintfW(dir, L"%ls\\WinRust", ad);
    CreateDirectoryW(dir, NULL);
    wsprintfW(out, L"%ls\\diadem-pins.txt", dir);
    return 1;
}

static void pins_save(void) {
    wchar_t p[MAX_PATH];
    if (!pins_cfg_path(p, MAX_PATH)) return;
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    for (int i = 0; i < g_pin_cnt; i++) {
        char u8[MAX_PATH * 3 + 4];
        int n = WideCharToMultiByte(CP_UTF8, 0, g_pins[i].path, -1, u8, MAX_PATH * 3, NULL, NULL);
        if (n > 1) {
            u8[n - 1] = '\r'; u8[n] = '\n';
            DWORD w = 0;
            WriteFile(h, u8, (DWORD)(n + 1), &w, NULL);
        }
    }
    CloseHandle(h);
}

static void pins_add_raw(const wchar_t *path) {
    if (g_pin_cnt >= MAX_PINS || !path || !path[0]) return;
    for (int i = 0; i < g_pin_cnt; i++) {
        if (lstrcmpiW(g_pins[i].path, path) == 0) return;
    }
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return;
    ZeroMemory(&g_pins[g_pin_cnt], sizeof(PinItem));
    lstrcpynW(g_pins[g_pin_cnt].path, path, MAX_PATH);
    g_pin_cnt++;
}

void diadem_pins_load(void) {
    for (int i = 0; i < g_pin_cnt; i++) {
        if (g_pins[i].icon) DestroyIcon(g_pins[i].icon);
    }
    g_pin_cnt = 0;
    g_pins_loaded = 1;

    wchar_t cfg[MAX_PATH];
    if (pins_cfg_path(cfg, MAX_PATH)) {
        HANDLE h = CreateFileW(cfg, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            char buf[8192];
            DWORD got = 0;
            if (ReadFile(h, buf, sizeof(buf) - 1, &got, NULL) && got > 0) {
                buf[got] = 0;
                char *p = buf;
                while (*p && g_pin_cnt < MAX_PINS) {
                    while (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t') p++;
                    if (!*p) break;
                    char *s = p;
                    while (*p && *p != '\r' && *p != '\n') p++;
                    char save = *p; *p = 0;
                    wchar_t wp[MAX_PATH];
                    int wn = MultiByteToWideChar(CP_UTF8, 0, s, -1, wp, MAX_PATH);
                    if (wn > 1) pins_add_raw(wp);
                    *p = save;
                }
            }
            CloseHandle(h);
            return;
        }
    }

    /* Seed clean default Necropane pins on first run */
    wchar_t dir[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, dir, MAX_PATH);
    int dl = lstrlenW(dir);
    while (dl > 0 && dir[dl - 1] != L'\\') dl--;
    dir[dl] = 0;
    wchar_t tmp[MAX_PATH];
    wsprintfW(tmp, L"%lsvena.exe", dir);    pins_add_raw(tmp);
    wsprintfW(tmp, L"%lspulse.exe", dir);   pins_add_raw(tmp);
    wsprintfW(tmp, L"%lshumours.exe", dir); pins_add_raw(tmp);
}

int32_t diadem_pins_count(void) {
    if (!g_pins_loaded) diadem_pins_load();
    return g_pin_cnt;
}

int32_t diadem_pins_draw_icon(uint64_t hdc_u, int32_t idx, int32_t x, int32_t y, int32_t sz) {
    if (!g_pins_loaded) diadem_pins_load();
    if (!hdc_u || idx < 0 || idx >= g_pin_cnt || sz <= 0) return 0;
    PinItem *it = &g_pins[idx];
    if (!it->icon_loaded) {
        it->icon_loaded = 1;
        SHFILEINFOW sfi;
        ZeroMemory(&sfi, sizeof(sfi));
        if (SHGetFileInfoW(it->path, 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON) && sfi.hIcon) {
            it->icon = sfi.hIcon;
        }
    }
    if (!it->icon) return 0;
    return DrawIconEx((HDC)(uintptr_t)hdc_u, x, y, it->icon, sz, sz, 0, NULL, DI_NORMAL) ? 1 : 0;
}

void diadem_pins_launch(int32_t idx) {
    if (!g_pins_loaded) diadem_pins_load();
    if (idx < 0 || idx >= g_pin_cnt) return;
    ShellExecuteW(NULL, L"open", g_pins[idx].path, NULL, NULL, SW_SHOWNORMAL);
}

void diadem_pins_move(int32_t from_idx, int32_t to_idx) {
    if (!g_pins_loaded) diadem_pins_load();
    if (from_idx < 0 || from_idx >= g_pin_cnt || to_idx < 0 || to_idx >= g_pin_cnt || from_idx == to_idx) return;
    PinItem tmp = g_pins[from_idx];
    if (from_idx < to_idx) {
        for (int i = from_idx; i < to_idx; i++) g_pins[i] = g_pins[i + 1];
    } else {
        for (int i = from_idx; i > to_idx; i--) g_pins[i] = g_pins[i - 1];
    }
    g_pins[to_idx] = tmp;
    pins_save();
}

void diadem_pins_remove(int32_t idx) {
    if (!g_pins_loaded) diadem_pins_load();
    if (idx < 0 || idx >= g_pin_cnt) return;
    if (g_pins[idx].icon) DestroyIcon(g_pins[idx].icon);
    for (int i = idx; i + 1 < g_pin_cnt; i++) g_pins[i] = g_pins[i + 1];
    g_pin_cnt--;
    pins_save();
}

static int resolve_hwnd_exe(HWND h, wchar_t *out, DWORD cap) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (!pid) return 0;
    HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hp) return 0;
    DWORD sz = cap;
    BOOL ok = QueryFullProcessImageNameW(hp, 0, out, &sz);
    CloseHandle(hp);
    return ok ? 1 : 0;
}

int32_t diadem_pins_has_hwnd(uint64_t hwnd_u) {
    if (!g_pins_loaded) diadem_pins_load();
    if (!hwnd_u) return 0;
    wchar_t path[MAX_PATH];
    if (!resolve_hwnd_exe((HWND)(uintptr_t)hwnd_u, path, MAX_PATH)) return 0;
    for (int i = 0; i < g_pin_cnt; i++) {
        if (lstrcmpiW(g_pins[i].path, path) == 0) return 1;
    }
    return 0;
}

int32_t diadem_pins_toggle_hwnd(uint64_t hwnd_u) {
    if (!g_pins_loaded) diadem_pins_load();
    if (!hwnd_u) return 0;
    wchar_t path[MAX_PATH];
    if (!resolve_hwnd_exe((HWND)(uintptr_t)hwnd_u, path, MAX_PATH)) return 0;
    for (int i = 0; i < g_pin_cnt; i++) {
        if (lstrcmpiW(g_pins[i].path, path) == 0) {
            diadem_pins_remove(i);
            return 0;
        }
    }
    pins_add_raw(path);
    pins_save();
    return 1;
}

/* ============================================================================
 * 2. LIVE GPU DWM THUMBNAILS FOR CUSTOM ALT+TAB SWITCHER
 * ============================================================================ */
#define MAX_SW_THUMBS 12

static HTHUMBNAIL g_sw_thumbs[MAX_SW_THUMBS];

void diadem_thumbs_clear(void) {
    for (int i = 0; i < MAX_SW_THUMBS; i++) {
        if (g_sw_thumbs[i]) {
            DwmUnregisterThumbnail(g_sw_thumbs[i]);
            g_sw_thumbs[i] = NULL;
        }
    }
}

int32_t diadem_thumbs_bind(uint64_t dst_hwnd_u, int32_t slot, uint64_t src_hwnd_u, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (!dst_hwnd_u || !src_hwnd_u || slot < 0 || slot >= MAX_SW_THUMBS || w <= 4 || h <= 4) return 0;
    if (g_sw_thumbs[slot]) {
        DwmUnregisterThumbnail(g_sw_thumbs[slot]);
        g_sw_thumbs[slot] = NULL;
    }
    HTHUMBNAIL ht = NULL;
    if (FAILED(DwmRegisterThumbnail((HWND)(uintptr_t)dst_hwnd_u, (HWND)(uintptr_t)src_hwnd_u, &ht)) || !ht) {
        return 0;
    }
    SIZE src_sz = { w, h };
    DwmQueryThumbnailSourceSize(ht, &src_sz);
    int32_t dw = w, dh = h;
    if (src_sz.cx > 0 && src_sz.cy > 0) {
        double sx = (double)w / (double)src_sz.cx;
        double sy = (double)h / (double)src_sz.cy;
        double sc = sx < sy ? sx : sy;
        dw = (int32_t)((double)src_sz.cx * sc + 0.5);
        dh = (int32_t)((double)src_sz.cy * sc + 0.5);
        if (dw < 4) dw = 4; if (dw > w) dw = w;
        if (dh < 4) dh = 4; if (dh > h) dh = h;
    }
    int32_t ox = x + (w - dw) / 2;
    int32_t oy = y + (h - dh) / 2;
    DWM_THUMBNAIL_PROPERTIES props;
    ZeroMemory(&props, sizeof(props));
    props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY;
    props.rcDestination.left = ox;
    props.rcDestination.top = oy;
    props.rcDestination.right = ox + dw;
    props.rcDestination.bottom = oy + dh;
    props.opacity = 255;
    props.fVisible = TRUE;
    props.fSourceClientAreaOnly = FALSE;
    if (FAILED(DwmUpdateThumbnailProperties(ht, &props))) {
        DwmUnregisterThumbnail(ht);
        return 0;
    }
    g_sw_thumbs[slot] = ht;
    return 1;
}

/* ============================================================================
 * 3. SAFE `explorer.exe /select,...` INTERCEPTION VIA IShellWindows COM
 *    - Only active when Vena is registered as the Explorer replacement
 *    - Immediately hands back Control Panel & all virtual namespaces untouched!
 * ============================================================================ */
#define MAX_PENDING_EXP 16
#define MAX_KEPT_EXP    32

typedef struct {
    HWND  hwnd;
    DWORD since;
} PendingExp;

static PendingExp g_pend_exp[MAX_PENDING_EXP];
static int        g_pend_cnt = 0;
static HWND       g_kept_exp[MAX_KEPT_EXP];
static int        g_kept_cnt = 0;

static int vena_is_registered(void) {
    HKEY k = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Classes\\Folder\\shell\\open\\command", 0, KEY_READ, &k) != ERROR_SUCCESS) {
        return 0;
    }
    wchar_t cur[MAX_PATH * 2] = {0};
    DWORD csz = sizeof(cur);
    int ok = 0;
    if (RegQueryValueExW(k, NULL, NULL, NULL, (BYTE *)cur, &csz) == ERROR_SUCCESS && wcsstr(cur, L"vena.exe")) {
        ok = 1;
    }
    RegCloseKey(k);
    return ok;
}

static int is_kept_exp(HWND h) {
    int out = 0, found = 0;
    for (int i = 0; i < g_kept_cnt; i++) {
        if (!IsWindow(g_kept_exp[i])) continue;
        if (g_kept_exp[i] == h) found = 1;
        g_kept_exp[out++] = g_kept_exp[i];
    }
    g_kept_cnt = out;
    return found;
}

static void mark_kept_exp(HWND h) {
    if (is_kept_exp(h)) return;
    if (g_kept_cnt < MAX_KEPT_EXP) g_kept_exp[g_kept_cnt++] = h;
    else { g_kept_exp[0] = h; }
    ShowWindow(h, SW_SHOW);
}

/* Called from bar_enum.c's WINEVENT_OUTOFCONTEXT EVENT_OBJECT_SHOW callback when a CabinetWClass appears. */
int diadem_classic_on_cabinet(HWND hwnd) {
    if (!hwnd || !vena_is_registered() || is_kept_exp(hwnd)) return 0;
    for (int i = 0; i < g_pend_cnt; i++) {
        if (g_pend_exp[i].hwnd == hwnd) return 1;
    }
    if (g_pend_cnt >= MAX_PENDING_EXP) return 0;
    ShowWindow(hwnd, SW_HIDE);
    g_pend_exp[g_pend_cnt].hwnd = hwnd;
    g_pend_exp[g_pend_cnt].since = GetTickCount();
    g_pend_cnt++;
    return 1;
}

/* 0=NotYet, 1=Namespace (keep in Explorer!), 2=Filesystem Folder */
static int probe_explorer_folder(HWND target, wchar_t *dir_out, DWORD dir_cap, wchar_t *file_out, DWORD file_cap) {
    dir_out[0] = 0;
    file_out[0] = 0;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IShellWindows *sw = NULL;
    if (FAILED(CoCreateInstance(&CLSID_ShellWindows, NULL, CLSCTX_ALL, &IID_IShellWindows, (void **)&sw)) || !sw) {
        return 0;
    }
    long count = 0;
    IShellWindows_get_Count(sw, &count);
    int res = 0;
    for (long i = 0; i < count && res == 0; i++) {
        VARIANT vi;
        VariantInit(&vi);
        vi.vt = VT_I4;
        vi.lVal = i;
        IDispatch *disp = NULL;
        if (SUCCEEDED(IShellWindows_Item(sw, vi, &disp)) && disp) {
            IWebBrowser2 *wb = NULL;
            if (SUCCEEDED(IDispatch_QueryInterface(disp, &IID_IWebBrowser2, (void **)&wb)) && wb) {
                SHANDLE_PTR hw = 0;
                if (SUCCEEDED(IWebBrowser2_get_HWND(wb, &hw)) && (HWND)hw == target) {
                    IDispatch *doc = NULL;
                    if (SUCCEEDED(IWebBrowser2_get_Document(wb, &doc)) && doc) {
                        IShellFolderViewDual *view = NULL;
                        if (SUCCEEDED(IDispatch_QueryInterface(doc, &IID_IShellFolderViewDual, (void **)&view)) && view) {
                            Folder *fld = NULL;
                            if (SUCCEEDED(IShellFolderViewDual_get_Folder(view, &fld)) && fld) {
                                Folder2 *fld2 = NULL;
                                if (SUCCEEDED(Folder_QueryInterface(fld, &IID_Folder2, (void **)&fld2)) && fld2) {
                                    FolderItem *self_it = NULL;
                                    if (SUCCEEDED(Folder2_get_Self(fld2, &self_it)) && self_it) {
                                        BSTR bdir = NULL;
                                        if (SUCCEEDED(FolderItem_get_Path(self_it, &bdir)) && bdir) {
                                            DWORD attr = GetFileAttributesW(bdir);
                                            if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
                                                lstrcpynW(dir_out, bdir, (int)dir_cap);
                                                res = 2;
                                                FolderItems *sels = NULL;
                                                if (SUCCEEDED(IShellFolderViewDual_SelectedItems(view, &sels)) && sels) {
                                                    long sc = 0;
                                                    if (SUCCEEDED(FolderItems_get_Count(sels, &sc)) && sc > 0) {
                                                        VARIANT v0; VariantInit(&v0); v0.vt = VT_I4; v0.lVal = 0;
                                                        FolderItem *sel0 = NULL;
                                                        if (SUCCEEDED(FolderItems_Item(sels, v0, &sel0)) && sel0) {
                                                            BSTR bfile = NULL;
                                                            if (SUCCEEDED(FolderItem_get_Path(sel0, &bfile)) && bfile) {
                                                                lstrcpynW(file_out, bfile, (int)file_cap);
                                                                SysFreeString(bfile);
                                                            }
                                                            FolderItem_Release(sel0);
                                                        }
                                                    }
                                                    FolderItems_Release(sels);
                                                }
                                            } else {
                                                res = 1; /* Virtual namespace (Control Panel, Recycle Bin, etc.) */
                                            }
                                            SysFreeString(bdir);
                                        }
                                        FolderItem_Release(self_it);
                                    }
                                    Folder2_Release(fld2);
                                }
                                Folder_Release(fld);
                            }
                            IShellFolderViewDual_Release(view);
                        }
                        IDispatch_Release(doc);
                    }
                }
                IWebBrowser2_Release(wb);
            }
            IDispatch_Release(disp);
        }
    }
    IShellWindows_Release(sw);
    return res;
}

static void launch_vena_handoff(HWND exp_hwnd, const wchar_t *dir, const wchar_t *file) {
    wchar_t vena[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, vena, MAX_PATH);
    int dl = lstrlenW(vena);
    while (dl > 0 && vena[dl - 1] != L'\\') dl--;
    lstrcpynW(vena + dl, L"vena.exe", MAX_PATH - dl);
    if (GetFileAttributesW(vena) == INVALID_FILE_ATTRIBUTES) {
        mark_kept_exp(exp_hwnd);
        return;
    }
    wchar_t args[MAX_PATH * 2 + 32];
    if (file && file[0]) {
        wsprintfW(args, L"/select,\"%ls\"", file);
    } else {
        int dlen = lstrlenW(dir);
        if (dlen > 0 && dir[dlen - 1] == L'\\') wsprintfW(args, L"\"%ls\\\"", dir);
        else wsprintfW(args, L"\"%ls\"", dir);
    }
    HINSTANCE r = ShellExecuteW(NULL, L"open", vena, args, NULL, SW_SHOWNORMAL);
    if ((intptr_t)r > 32) {
        PostMessageW(exp_hwnd, WM_CLOSE, 0, 0);
    } else {
        mark_kept_exp(exp_hwnd);
    }
}

int32_t diadem_classic_tick(void) {
    if (g_pend_cnt <= 0) return 0;
    DWORD now = GetTickCount();
    int out = 0;
    for (int i = 0; i < g_pend_cnt; i++) {
        HWND h = g_pend_exp[i].hwnd;
        DWORD waited = now - g_pend_exp[i].since;
        if (!IsWindow(h)) continue;
        wchar_t dir[MAX_PATH], file[MAX_PATH];
        int seen = probe_explorer_folder(h, dir, MAX_PATH, file, MAX_PATH);
        if (seen == 2 && (file[0] != 0 || waited >= 650)) {
            launch_vena_handoff(h, dir, file);
        } else if (seen == 1) {
            mark_kept_exp(h);
        } else if (waited >= 3500) {
            mark_kept_exp(h);
        } else {
            g_pend_exp[out++] = g_pend_exp[i];
        }
    }
    g_pend_cnt = out;
    return g_pend_cnt > 0 ? 1 : 0;
}

/* ============================================================================
 * 4. REAL LIQUID GLASS READER & WINDOWS 11 ACRYLIC/BLUR APPLIER
 *    Reads %ProgramData%\WinRust\{glass.txt, colors.txt} written by philtre.exe
 * ============================================================================ */
static int read_pd_text(const wchar_t *fname, char *buf, DWORD cap) {
    wchar_t pd[MAX_PATH] = {0};
    if (GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH) == 0) return 0;
    wchar_t p[MAX_PATH];
    wsprintfW(p, L"%ls\\WinRust\\%ls", pd, fname);
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD got = 0;
    ReadFile(h, buf, cap - 1, &got, NULL);
    CloseHandle(h);
    buf[got] = 0;
    return (int)got;
}

static int parse_int_val(const char *s) {
    int v = 0;
    while (*s == ' ' || *s == '\t') s++;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; }
    return v;
}

static uint32_t parse_hex_colorref(const char *s) {
    while (*s == ' ' || *s == '\t' || *s == '#') s++;
    uint32_t rgb = 0; int digits = 0;
    while (*s) {
        char c = *s++;
        uint32_t d;
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A' + 10);
        else if (c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
        else break;
        rgb = (rgb << 4) | d;
        digits++;
    }
    if (digits != 6) return 0xFFFFFFFFu;
    uint32_t r = (rgb >> 16) & 255u, g = (rgb >> 8) & 255u, b = rgb & 255u;
    return r | (g << 8) | (b << 16);
}

/* Fills out[10]:
 * [0]=liquid(0/1), [1]=tint(0..100), [2]=clarity(0..100), [3]=appearance(0=Light,1=Dark,2=Auto),
 * [4]=float_bar(0/1), [5]=dock_h(34..47), [6]=round(0..100), [7]=search(0=off,1=pill,2=icon),
 * [8]=seconds(0/1), [9]=accent_colorref (0xFFFFFFFF if unset) */
void diadem_load_glass(int32_t *out) {
    if (!out) return;
    out[0] = 1;           /* liquid */
    out[1] = 35;          /* tint */
    out[2] = 35;          /* clarity */
    out[3] = 2;           /* appearance Auto */
    out[4] = 0;           /* float_bar */
    out[5] = 40;          /* dock height */
    out[6] = 60;          /* round % */
    out[7] = 1;           /* search pill */
    out[8] = 0;           /* seconds */
    out[9] = (int32_t)0x005F37FFu; /* default vivid rose/crimson accent until overridden in colors.txt */

    char buf[4096];
    if (read_pd_text(L"glass.txt", buf, sizeof(buf)) > 0) {
        char *p = buf;
        while (*p) {
            while (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t') p++;
            if (!*p) break;
            char *ls = p;
            while (*p && *p != '\r' && *p != '\n') p++;
            char save = *p; *p = 0;
            char *eq = strchr(ls, '=');
            if (eq) {
                *eq = 0;
                const char *v = eq + 1;
                int n = parse_int_val(v);
                if (strcmp(ls, "liquid") == 0) out[0] = n != 0 ? 1 : 0;
                else if (strcmp(ls, "tint") == 0) out[1] = n > 100 ? 100 : n;
                else if (strcmp(ls, "clarity") == 0) out[2] = n > 100 ? 100 : n;
                else if (strcmp(ls, "appearance") == 0) out[3] = n > 2 ? 2 : n;
                else if (strcmp(ls, "float") == 0) out[4] = n != 0 ? 1 : 0;
                else if (strcmp(ls, "dock") == 0 && n >= 30 && n <= 56) out[5] = n;
                else if (strcmp(ls, "round") == 0) out[6] = n > 100 ? 100 : n;
                else if (strcmp(ls, "search") == 0) out[7] = n > 2 ? 2 : n;
                else if (strcmp(ls, "seconds") == 0) out[8] = n != 0 ? 1 : 0;
            }
            *p = save;
        }
    }

    if (read_pd_text(L"colors.txt", buf, sizeof(buf)) > 0) {
        char *p = buf;
        while (*p) {
            while (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t') p++;
            if (!*p) break;
            char *ls = p;
            while (*p && *p != '\r' && *p != '\n') p++;
            char save = *p; *p = 0;
            char *eq = strchr(ls, '=');
            if (eq) {
                *eq = 0;
                if (strcmp(ls, "accent") == 0) {
                    uint32_t cr = parse_hex_colorref(eq + 1);
                    if (cr != 0xFFFFFFFFu) out[9] = (int32_t)cr;
                }
            }
            *p = save;
        }
    }
}

/* Applies real Windows 11 Liquid Glass translucency + DWM blur + rounded pill corners to Diadem bar/flyouts. */
void diadem_apply_glass(uint64_t hwnd_u, int32_t liquid, int32_t clarity, int32_t floating, uint32_t border_col) {
    if (!hwnd_u) return;
    HWND h = (HWND)(uintptr_t)hwnd_u;
    DWORD corner = floating ? 2u : 1u; /* 2=DWMWCP_ROUND, 1=DWMWCP_DONOTROUND */
    DwmSetWindowAttribute(h, 33, &corner, sizeof(corner));
    if (floating) {
        DwmSetWindowAttribute(h, 34, &border_col, sizeof(border_col));
    } else {
        DWORD none = 0xFFFFFFFEu; /* DWMWA_COLOR_NONE */
        DwmSetWindowAttribute(h, 34, &none, sizeof(none));
    }
    /* Set Layered Alpha based on Liquid Glass clarity so desktop wallpaper subtly bleeds through
     * while keeping GDI ClearType text 100% crisp and legible! */
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (liquid) {
        if (!(ex & WS_EX_LAYERED)) SetWindowLongPtrW(h, GWL_EXSTYLE, ex | WS_EX_LAYERED);
        if (clarity < 0) clarity = 0; if (clarity > 100) clarity = 100;
        BYTE alpha = (BYTE)(242 - (clarity * 48) / 100); /* 194..242 */
        SetLayeredWindowAttributes(h, 0, alpha, LWA_ALPHA);
    } else {
        if (ex & WS_EX_LAYERED) {
            SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA);
            SetWindowLongPtrW(h, GWL_EXSTYLE, ex & ~WS_EX_LAYERED);
        }
    }
    /* Enable DWM BlurBehind / Acrylic via SetWindowCompositionAttribute for genuine glass frosted blur */
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        typedef struct { int state; int flags; uint32_t grad; int anim; } ACCENT_POLICY;
        typedef struct { int attrib; void *data; size_t cb; } WCAD;
        typedef BOOL (WINAPI *PFN_SWCA)(HWND, WCAD *);
        PFN_SWCA pSwca = (PFN_SWCA)GetProcAddress(u32, "SetWindowCompositionAttribute");
        if (pSwca) {
            ACCENT_POLICY ap; ZeroMemory(&ap, sizeof(ap));
            ap.state = liquid ? 3 : 0; /* 3=ACCENT_ENABLE_BLURBEHIND, 0=DISABLED */
            WCAD wcad = { 19, &ap, sizeof(ap) };
            pSwca(h, &wcad);
        }
    }
}
