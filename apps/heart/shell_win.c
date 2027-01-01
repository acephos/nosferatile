#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include <stdint.h>

/* Attach to parent console ONLY when stdout is not already redirected (for CLI flags in SUBSYSTEM:WINDOWS). */
void heart_attach_console(void) {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h != NULL && h != INVALID_HANDLE_VALUE) {
        DWORD t = GetFileType(h);
        if (t != FILE_TYPE_UNKNOWN) return;
    }
    AttachConsole(ATTACH_PARENT_PROCESS);
}

/* Hide grey caption stubs for minimized windows when Explorer is not the shell. */
void heart_hide_minimized_stubs(void) {
    MINIMIZEDMETRICS mm;
    mm.cbSize = sizeof(mm);
    mm.iWidth = 0;
    mm.iHorzGap = 0;
    mm.iVertGap = 0;
    mm.iArrange = ARW_HIDE;
    SystemParametersInfoW(SPI_SETMINIMIZEDMETRICS, mm.cbSize, &mm, 0);
}

static BOOL CALLBACK park_cb(HWND h, LPARAM lp) {
    (void)lp;
    if (IsWindowVisible(h) && IsIconic(h)) {
        RECT r;
        if (GetWindowRect(h, &r) && r.left > -30000) {
            SetWindowPos(h, NULL, -32000, -32000, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    return TRUE;
}

void heart_park_minimized(void) {
    EnumWindows(park_cb, 0);
}

/* Vanguard-safe Show Desktop toggle: minimizes/restores visible top-level non-tool windows. */
typedef struct {
    HWND list[128];
    int count;
} DeskList;

static DeskList g_minimized = { {0}, 0 };

static BOOL CALLBACK collect_visible_cb(HWND h, LPARAM lp) {
    DeskList* dl = (DeskList*)lp;
    if (dl->count >= 128) return FALSE;
    if (!IsWindowVisible(h) || IsIconic(h)) return TRUE;
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return TRUE;
    if (GetWindow(h, GW_OWNER) != NULL) return TRUE;
    wchar_t cls[64];
    if (GetClassNameW(h, cls, 64) > 0) {
        if (lstrcmpiW(cls, L"Progman") == 0 || lstrcmpiW(cls, L"WorkerW") == 0 ||
            lstrcmpiW(cls, L"Diadem") == 0 || lstrcmpiW(cls, L"Shell_TrayWnd") == 0 ||
            lstrcmpiW(cls, L"VenaDesktop") == 0 || lstrcmpiW(cls, L"Desktop") == 0) {
            return TRUE;
        }
    }
    dl->list[dl->count++] = h;
    return TRUE;
}

void heart_toggle_desktop(void) {
    DeskList cur;
    cur.count = 0;
    EnumWindows(collect_visible_cb, (LPARAM)&cur);
    if (cur.count > 0) {
        g_minimized.count = 0;
        for (int i = 0; i < cur.count; i++) {
            ShowWindowAsync(cur.list[i], SW_MINIMIZE);
            g_minimized.list[g_minimized.count++] = cur.list[i];
        }
    } else if (g_minimized.count > 0) {
        for (int i = g_minimized.count - 1; i >= 0; i--) {
            if (IsWindow(g_minimized.list[i])) {
                ShowWindowAsync(g_minimized.list[i], SW_RESTORE);
            }
        }
        g_minimized.count = 0;
    }
}

/* Activate a Store/MSIX app by PackageFamilyName!AppId via shell:AppsFolder. */
int32_t heart_launch_store_app(const uint16_t* aumid) {
    if (!aumid || !aumid[0]) return 0;
    wchar_t target[512];
    int n = 0;
    const wchar_t* pre = L"shell:AppsFolder\\";
    while (pre[n]) { target[n] = pre[n]; n++; }
    int k = 0;
    while (aumid[k] && n < 510) { target[n++] = (wchar_t)aumid[k++]; }
    target[n] = 0;
    SHELLEXECUTEINFOW sei;
    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_FLAG_NO_UI;
    sei.lpFile = target;
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei) ? 1 : 0;
}

typedef struct {
    wchar_t vena[520];
    wchar_t fam[520];
    int has_vena;
    int has_fam;
    volatile DWORD tid;
    HANDLE thread;
} HotkeyCtx;

static HotkeyCtx g_hk = { {0}, {0}, 0, 0, 0, NULL };
static int g_hk_ok[3] = { 0, 0, 0 };

static void launch_exe_simple(const wchar_t* path) {
    if (!path || !path[0]) return;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);
    if (CreateProcessW(path, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

static int sync_hotkeys(HWND h) {
    /* MOD_WIN (0x0008) | MOD_NOREPEAT (0x4000) */
    const UINT mods = MOD_WIN | MOD_NOREPEAT;
    const UINT vks[3] = { 'D', 'E', 'R' };
    int all_ok = 1;
    for (int i = 0; i < 3; i++) {
        if (!g_hk_ok[i]) {
            if (RegisterHotKey(h, i + 1, mods, vks[i])) {
                g_hk_ok[i] = 1;
            } else {
                all_ok = 0;
            }
        }
    }
    return all_ok;
}

static LRESULT CALLBACK hk_wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER && w == 1) {
        if (sync_hotkeys(h)) SetTimer(h, 1, 30000, NULL);
        return 0;
    }
    if (m == WM_HOTKEY) {
        if (w == 1) {
            heart_toggle_desktop();
        } else if (w == 2) {
            if (g_hk.has_vena) launch_exe_simple(g_hk.vena);
            else {
                wchar_t exp[MAX_PATH];
                UINT n = GetWindowsDirectoryW(exp, MAX_PATH - 16);
                if (n > 0) { lstrcatW(exp, L"\\explorer.exe"); launch_exe_simple(exp); }
            }
        } else if (w == 3) {
            if (g_hk.has_fam) launch_exe_simple(g_hk.fam);
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static DWORD WINAPI hk_thread_proc(LPVOID param) {
    (void)param;
    g_hk.tid = GetCurrentThreadId();
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = hk_wndproc;
    wc.hInstance = hi;
    wc.lpszClassName = L"NecropaneHeartMsg";
    RegisterClassW(&wc);
    HWND win = CreateWindowExW(WS_EX_TOOLWINDOW, L"NecropaneHeartMsg", NULL, WS_POPUP,
        0, 0, 0, 0, NULL, NULL, hi, NULL);
    if (!win) return 0;
    g_hk_ok[0] = g_hk_ok[1] = g_hk_ok[2] = 0;
    SetTimer(win, 1, sync_hotkeys(win) ? 30000 : 1500, NULL);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    for (int i = 0; i < 3; i++) {
        if (g_hk_ok[i]) UnregisterHotKey(win, i + 1);
    }
    DestroyWindow(win);
    return 0;
}

void heart_start_hotkeys(const uint16_t* vena_path, int32_t has_vena, const uint16_t* fam_path, int32_t has_fam) {
    if (g_hk.thread != NULL) return;
    g_hk.has_vena = has_vena ? 1 : 0;
    g_hk.has_fam = has_fam ? 1 : 0;
    g_hk.vena[0] = 0;
    g_hk.fam[0] = 0;
    if (has_vena && vena_path) {
        int i = 0;
        while (vena_path[i] && i < 518) { g_hk.vena[i] = (wchar_t)vena_path[i]; i++; }
        g_hk.vena[i] = 0;
    }
    if (has_fam && fam_path) {
        int i = 0;
        while (fam_path[i] && i < 518) { g_hk.fam[i] = (wchar_t)fam_path[i]; i++; }
        g_hk.fam[i] = 0;
    }
    g_hk.thread = CreateThread(NULL, 0, hk_thread_proc, NULL, 0, NULL);
}

void heart_stop_hotkeys(void) {
    if (g_hk.thread != NULL) {
        if (g_hk.tid != 0) PostThreadMessageW(g_hk.tid, WM_QUIT, 0, 0);
        WaitForSingleObject(g_hk.thread, 2000);
        CloseHandle(g_hk.thread);
        g_hk.thread = NULL;
        g_hk.tid = 0;
    }
}

int32_t heart_explorer_missing(void) {
    HWND h = FindWindowW(L"Shell_TrayWnd", NULL);
    while (h) {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        HANDLE hp = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
        if (hp) {
            wchar_t img[MAX_PATH] = {0}; DWORD sz = MAX_PATH;
            int is_exp = (QueryFullProcessImageNameW(hp, 0, img, &sz) && wcsstr(img, L"explorer.exe")) ? 1 : 0;
            CloseHandle(hp);
            if (is_exp) return 0;
        }
        h = FindWindowExW(NULL, h, L"Shell_TrayWnd", NULL);
    }
    return 1;
}
