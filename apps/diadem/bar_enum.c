// Native helpers for `diadem`:
//   - Window/monitor enumeration & AppBar Top/Bottom docking
//   - Clean Explorer taskbar hiding (with WINEVENT_OUTOFCONTEXT immediate re-hide)
//   - Dedicated-thread WH_KEYBOARD_LL solo-Win-key interception (zero DLL injection!)
//     with atomic [0xE8, Win-up] masking so Windows' old bottom Start Menu never pops up
//   - Real Windows Start Menu app indexer + instant search + shell HICON extraction
//   - Hidden Shell_TrayWnd host capturing real 3rd-party System Tray icons & click delivery
//   - Fullscreen detection for automatic bar hiding over games/video
//   - Anti-aliased SDF vector glyph renderer, Core Audio volume, brightness & Night Light
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <stdint.h>
#include <string.h>
#include <emmintrin.h>

#define WM_DIADEM_TOGGLE_START   (WM_USER + 88)
#define WM_DIADEM_TRAY_CHANGED   (WM_USER + 89)
#define WM_SYNTH_WIN_RELEASE     (WM_USER + 90)
#define WM_DIADEM_REHIDE_TRAY    (WM_USER + 91)
#define WM_DIADEM_ALTTAB_STEP    (WM_USER + 92)
#define WM_DIADEM_ALTTAB_END     (WM_USER + 93)
#define WM_DIADEM_CHECK_EXPLORER (WM_USER + 94)
#define WM_DIADEM_TOAST          (WM_USER + 95)
#define WM_SYNTH_ALT_RELEASE     (WM_USER + 96)
#define WM_DIADEM_SNIP_REGION    (WM_USER + 97)
#define WM_DIADEM_SNIP_FULL      (WM_USER + 98)

extern int diadem_classic_on_cabinet(HWND hwnd);

static HWND g_bar_main_hwnd = NULL;
static HWND g_tray_host = NULL;
static HWND g_tray_notify = NULL;
static UINT g_msg_taskbar_created = 0;

/* Find Explorer's real Shell_TrayWnd, explicitly skipping our own hidden tray host! */
static HWND find_explorer_tray(void) {
    HWND h = NULL;
    for (int i = 0; i < 64; i++) {
        h = FindWindowExW(NULL, h, L"Shell_TrayWnd", NULL);
        if (!h) return NULL;
        if (h != g_tray_host) return h;
    }
    return NULL;
}

/* ---- 1. Window & Monitor Enumeration ---- */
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
    if (h == g_tray_host || h == g_tray_notify) return TRUE;
    if (!IsWindowVisible(h)) return TRUE;
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return TRUE;
    if (GetWindow(h, GW_OWNER) != NULL && !(ex & WS_EX_APPWINDOW)) return TRUE;
    DWORD cloaked = 0;
    if (DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked)) == S_OK && cloaked) return TRUE;
    wchar_t cls[32] = {0};
    GetClassNameW(h, cls, 32);
    if (lstrcmpiW(cls, L"Diadem") == 0 || lstrcmpiW(cls, L"Progman") == 0 || lstrcmpiW(cls, L"WorkerW") == 0 ||
        lstrcmpiW(cls, L"Shell_TrayWnd") == 0 || lstrcmpiW(cls, L"Shell_SecondaryTrayWnd") == 0) return TRUE;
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

/* ---- 2. AppBar Top / Bottom Docking & Persistent Edge Config ---- */
int32_t diadem_appbar_set_edge_ex(uint64_t hwnd, int32_t mon_l, int32_t mon_t, int32_t mon_r, int32_t mon_b, int32_t bar_h, int32_t bottom, int32_t floating) {
    if (!hwnd || mon_r <= mon_l || bar_h <= 0) return 0;
    HWND h = (HWND)(uintptr_t)hwnd;
    int32_t gap = floating ? 6 : 0;
    int32_t side = floating ? 14 : 0;
    int32_t reserve_h = bar_h + gap;
    int32_t wy = bottom ? (mon_b - bar_h - gap) : (mon_t + gap);
    int32_t wx = mon_l + side;
    int32_t ww = (mon_r - mon_l) - side * 2;
    if (ww < 200) { wx = mon_l; ww = mon_r - mon_l; }

    HWND exp = find_explorer_tray();
    if (exp) {
        APPBARDATA abd;
        ZeroMemory(&abd, sizeof(abd));
        abd.cbSize = sizeof(abd);
        abd.hWnd = h;
        abd.uCallbackMessage = WM_USER + 77;
        SHAppBarMessage(ABM_REMOVE, &abd);
        SHAppBarMessage(ABM_NEW, &abd);
        abd.uEdge = bottom ? ABE_BOTTOM : ABE_TOP;
        abd.rc.left = mon_l;
        abd.rc.right = mon_r;
        abd.rc.top = bottom ? (mon_b - reserve_h) : mon_t;
        abd.rc.bottom = bottom ? mon_b : (mon_t + reserve_h);
        SHAppBarMessage(ABM_QUERYPOS, &abd);
        if (bottom) abd.rc.top = abd.rc.bottom - reserve_h;
        else abd.rc.bottom = abd.rc.top + reserve_h;
        SHAppBarMessage(ABM_SETPOS, &abd);
    } else {
        RECT wk = { mon_l, bottom ? mon_t : (mon_t + reserve_h), mon_r, bottom ? (mon_b - reserve_h) : mon_b };
        SystemParametersInfoW(SPI_SETWORKAREA, 0, &wk, SPIF_SENDCHANGE);
    }
    MoveWindow(h, wx, wy, ww, bar_h, TRUE);
    SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return 1;
}

int32_t diadem_appbar_set_edge(uint64_t hwnd, int32_t x, int32_t y, int32_t w, int32_t h, int32_t bottom) {
    if (!hwnd || w <= 0 || h <= 0) return 0;
    int32_t mon_t = bottom ? (y + h - GetSystemMetrics(SM_CYSCREEN)) : y;
    int32_t mon_b = bottom ? (y + h) : (y + GetSystemMetrics(SM_CYSCREEN));
    return diadem_appbar_set_edge_ex(hwnd, x, mon_t, x + w, mon_b, h, bottom, 0);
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

/* ---- 3. Clean Explorer Taskbar Hiding + Immediate Out-of-Context Re-Hide ---- */
static int g_saved_tray_state = -1;
static HWINEVENTHOOK g_show_hook = NULL;

static BOOL CALLBACK toggle_sec_tray(HWND h, LPARAM show_flag) {
    wchar_t cls[40] = {0};
    if (GetClassNameW(h, cls, 40) > 0 && lstrcmpiW(cls, L"Shell_SecondaryTrayWnd") == 0) {
        BOOL vis = IsWindowVisible(h);
        if (show_flag && !vis) ShowWindow(h, SW_SHOWNA);
        else if (!show_flag && vis) ShowWindow(h, SW_HIDE);
    }
    return TRUE;
}

static void CALLBACK on_win_show(HWINEVENTHOOK hook, DWORD ev, HWND hwnd, LONG idObj, LONG idChild, DWORD tid, DWORD tms) {
    (void)hook; (void)ev; (void)idChild; (void)tid; (void)tms;
    if (idObj != OBJID_WINDOW || !hwnd || hwnd == g_tray_host) return;
    wchar_t cls[40] = {0};
    if (GetClassNameW(hwnd, cls, 40) <= 0) return;
    if (lstrcmpiW(cls, L"Shell_TrayWnd") == 0 || lstrcmpiW(cls, L"Shell_SecondaryTrayWnd") == 0) {
        ShowWindowAsync(hwnd, SW_HIDE);
        if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_REHIDE_TRAY, 0, 0);
    } else if (lstrcmpiW(cls, L"CabinetWClass") == 0) {
        if (diadem_classic_on_cabinet(hwnd) && g_bar_main_hwnd) {
            PostMessageW(g_bar_main_hwnd, WM_DIADEM_CHECK_EXPLORER, 0, 0);
        }
    }
}

void diadem_hide_taskbar(int32_t bar_h) {
    (void)bar_h;
    HWND tray = find_explorer_tray();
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
    if (!g_show_hook) {
        g_show_hook = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, NULL, on_win_show, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    }
}

void diadem_show_taskbar(void) {
    if (g_show_hook) {
        UnhookWinEvent(g_show_hook);
        g_show_hook = NULL;
    }
    HWND tray = find_explorer_tray();
    if (tray) {
        APPBARDATA abd;
        ZeroMemory(&abd, sizeof(abd));
        abd.cbSize = sizeof(abd);
        abd.hWnd = tray;
        abd.lParam = (g_saved_tray_state >= 0) ? (LPARAM)(g_saved_tray_state & ~ABS_AUTOHIDE) : 0;
        SHAppBarMessage(ABM_SETSTATE, &abd);
        ShowWindow(tray, SW_SHOWNA);
    } else {
        RECT wk = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
        SystemParametersInfoW(SPI_SETWORKAREA, 0, &wk, SPIF_SENDCHANGE);
    }
    EnumWindows(toggle_sec_tray, 1);
    g_saved_tray_state = -1;
}

/* Fullscreen detector: returns 1 when another foreground window covers the entire monitor of `bar_hwnd`. */
int32_t diadem_is_fullscreen(uint64_t bar_hwnd_u) {
    if (!bar_hwnd_u) return 0;
    HWND bar = (HWND)(uintptr_t)bar_hwnd_u;
    HWND fg = GetForegroundWindow();
    if (!fg || fg == bar || !IsWindowVisible(fg)) return 0;
    wchar_t cls[40] = {0};
    GetClassNameW(fg, cls, 40);
    if (lstrcmpiW(cls, L"Diadem") == 0 || lstrcmpiW(cls, L"Progman") == 0 ||
        lstrcmpiW(cls, L"WorkerW") == 0 || lstrcmpiW(cls, L"Shell_TrayWnd") == 0) return 0;
    HMONITOR bar_m = MonitorFromWindow(bar, MONITOR_DEFAULTTONEAREST);
    HMONITOR fg_m  = MonitorFromWindow(fg,  MONITOR_DEFAULTTONEAREST);
    if (bar_m != fg_m) return 0;
    MONITORINFO mi; mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(bar_m, &mi)) return 0;
    RECT rc;
    if (!GetWindowRect(fg, &rc)) return 0;
    /* Must cover the full monitor (not just maximized inside work area) */
    if (rc.left <= mi.rcMonitor.left && rc.top <= mi.rcMonitor.top &&
        rc.right >= mi.rcMonitor.right && rc.bottom >= mi.rcMonitor.bottom) {
        /* Exclude normal maximized windows with standard caption/border */
        LONG_PTR st = GetWindowLongPtrW(fg, GWL_STYLE);
        if ((st & WS_CAPTION) == WS_CAPTION && (st & WS_THICKFRAME) != 0) return 0;
        return 1;
    }
    return 0;
}

/* ---- 4. Dedicated-Thread WH_KEYBOARD_LL Solo-Win-Key Interception (Zero DLL Injection) ---- */
static HANDLE g_kb_thread = NULL;
static DWORD  g_kb_tid = 0;
static HANDLE g_synth_thread = NULL;
static DWORD  g_synth_tid = 0;
static volatile LONG g_win_down_mask = 0;
static volatile LONG g_win_alone = 0;
static volatile LONG g_kb_active = 0;
static volatile LONG g_alttab_active = 0;

void diadem_alttab_clear(void) { InterlockedExchange(&g_alttab_active, 0); }

static DWORD WINAPI synth_thread_proc(LPVOID unused) {
    (void)unused;
    MSG msg;
    PeekMessageW(&msg, NULL, WM_USER, WM_USER, PM_NOREMOVE);
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_SYNTH_WIN_RELEASE) {
            WORD vk = (WORD)msg.wParam;
            INPUT ins[3];
            ZeroMemory(ins, sizeof(ins));
            ins[0].type = INPUT_KEYBOARD; ins[0].ki.wVk = 0xE8;
            ins[1].type = INPUT_KEYBOARD; ins[1].ki.wVk = 0xE8; ins[1].ki.dwFlags = KEYEVENTF_KEYUP;
            ins[2].type = INPUT_KEYBOARD; ins[2].ki.wVk = vk;   ins[2].ki.dwFlags = KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP;
            SendInput(3, ins, sizeof(INPUT));
            if (g_bar_main_hwnd) {
                PostMessageW(g_bar_main_hwnd, WM_DIADEM_TOGGLE_START, 0, 0);
            }
        } else if (msg.message == WM_SYNTH_ALT_RELEASE) {
            WORD vk = (WORD)msg.wParam;
            INPUT ins[3];
            ZeroMemory(ins, sizeof(ins));
            ins[0].type = INPUT_KEYBOARD; ins[0].ki.wVk = 0xE8;
            ins[1].type = INPUT_KEYBOARD; ins[1].ki.wVk = 0xE8; ins[1].ki.dwFlags = KEYEVENTF_KEYUP;
            ins[2].type = INPUT_KEYBOARD; ins[2].ki.wVk = vk;   ins[2].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(3, ins, sizeof(INPUT));
            if (g_bar_main_hwnd) {
                PostMessageW(g_bar_main_hwnd, WM_DIADEM_ALTTAB_END, 0, 0);
            }
        }
    }
    return 0;
}

static LRESULT CALLBACK diadem_kb_proc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0 && g_kb_active) {
        const KBDLLHOOKSTRUCT *k = (const KBDLLHOOKSTRUCT *)lParam;
        if (k && !(k->flags & LLKHF_INJECTED)) {
            int down = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
            DWORD vk = k->vkCode;
            /* Native Win+Shift+S region snipper & PrtSc / Alt+PrtSc capture (works even with 0 MB Explorer!) */
            if (down && vk == 'S' && (GetAsyncKeyState(VK_SHIFT) < 0) &&
                ((GetAsyncKeyState(VK_LWIN) < 0) || (GetAsyncKeyState(VK_RWIN) < 0) || g_win_down_mask != 0)) {
                InterlockedExchange(&g_win_alone, 0);
                if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_SNIP_REGION, 0, 0);
                return 1;
            }
            if (down && vk == VK_SNAPSHOT) {
                InterlockedExchange(&g_win_alone, 0);
                WPARAM smode = ((k->flags & LLKHF_ALTDOWN) || GetAsyncKeyState(VK_MENU) < 0) ? 2 : 1;
                if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_SNIP_FULL, smode, 0);
                return 1;
            }
            /* Custom Alt+Tab window switcher interception */
            if (vk == VK_TAB && (k->flags & LLKHF_ALTDOWN) && GetAsyncKeyState(VK_CONTROL) >= 0) {
                if (down) {
                    InterlockedExchange(&g_alttab_active, 1);
                    WPARAM rev = (GetAsyncKeyState(VK_SHIFT) < 0) ? 1 : 0;
                    if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_ALTTAB_STEP, rev, 0);
                }
                return 1;
            }
            if (g_alttab_active) {
                if ((vk == VK_LMENU || vk == VK_RMENU || vk == VK_MENU) && !down) {
                    InterlockedExchange(&g_alttab_active, 0);
                    if (g_synth_tid && PostThreadMessageW(g_synth_tid, WM_SYNTH_ALT_RELEASE, (WPARAM)vk, 0)) {
                        return 1;
                    }
                    if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_ALTTAB_END, 0, 0);
                } else if (down && vk == VK_ESCAPE) {
                    InterlockedExchange(&g_alttab_active, 0);
                    if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_ALTTAB_END, 1, 0);
                    return 1;
                } else if (down && (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN)) {
                    WPARAM rev = (vk == VK_LEFT || vk == VK_UP) ? 1 : 0;
                    if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_ALTTAB_STEP, rev, 0);
                    return 1;
                } else if (down && vk == VK_DELETE) {
                    if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_ALTTAB_END, 2, 0);
                    return 1;
                } else if (down && vk == VK_RETURN) {
                    InterlockedExchange(&g_alttab_active, 0);
                    if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_ALTTAB_END, 0, 0);
                    return 1;
                }
            }
            if (vk == VK_LWIN || vk == VK_RWIN) {
                LONG bit = (vk == VK_LWIN) ? 1 : 2;
                if (down) {
                    LONG prev = InterlockedOr(&g_win_down_mask, bit);
                    if ((prev & bit) == 0) {
                        int other_mod = (GetAsyncKeyState(VK_CONTROL) < 0) ||
                                        (GetAsyncKeyState(VK_MENU) < 0) ||
                                        (GetAsyncKeyState(VK_SHIFT) < 0) ||
                                        (prev != 0);
                        InterlockedExchange(&g_win_alone, other_mod ? 0 : 1);
                    }
                } else {
                    InterlockedAnd(&g_win_down_mask, ~bit);
                    if (InterlockedExchange(&g_win_alone, 0) != 0) {
                        if (g_synth_tid && PostThreadMessageW(g_synth_tid, WM_SYNTH_WIN_RELEASE, (WPARAM)vk, 0)) {
                            return 1;
                        }
                    }
                }
            } else if (down) {
                if (vk != 0xE8) {
                    InterlockedExchange(&g_win_alone, 0);
                }
            }
        }
    }
    return CallNextHookEx(NULL, nCode, wParam, lParam);
}

static DWORD WINAPI kb_thread_proc(LPVOID unused) {
    (void)unused;
    MSG msg;
    PeekMessageW(&msg, NULL, WM_USER, WM_USER, PM_NOREMOVE);
    HHOOK hk = SetWindowsHookExW(WH_KEYBOARD_LL, diadem_kb_proc, GetModuleHandleW(NULL), 0);
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (hk) UnhookWindowsHookEx(hk);
    return 0;
}

void diadem_winkey_start(uint64_t bar_hwnd_u) {
    g_bar_main_hwnd = (HWND)(uintptr_t)bar_hwnd_u;
    if (g_kb_active) return;
    g_kb_active = 1;
    g_synth_thread = CreateThread(NULL, 0, synth_thread_proc, NULL, 0, &g_synth_tid);
    g_kb_thread = CreateThread(NULL, 0, kb_thread_proc, NULL, 0, &g_kb_tid);
}

void diadem_winkey_stop(void) {
    g_kb_active = 0;
    if (g_kb_tid) PostThreadMessageW(g_kb_tid, WM_QUIT, 0, 0);
    if (g_synth_tid) PostThreadMessageW(g_synth_tid, WM_QUIT, 0, 0);
    if (g_kb_thread) { WaitForSingleObject(g_kb_thread, 400); CloseHandle(g_kb_thread); g_kb_thread = NULL; g_kb_tid = 0; }
    if (g_synth_thread) { WaitForSingleObject(g_synth_thread, 400); CloseHandle(g_synth_thread); g_synth_thread = NULL; g_synth_tid = 0; }
}

/* ---- 5. Hidden Shell_TrayWnd Host Capturing Real Windows System Tray Icons ---- */
#define MAX_TRAY_ICONS 32
#define TRAY_DATA_MIN  964

typedef struct {
    HWND     hwnd;
    uint32_t uid;
    uint8_t  guid[16];
    DWORD    pid;
    HICON    icon;
    uint32_t cb;
    uint32_t ver;
    int      hidden;
    wchar_t  tip[128];
    RECT     last_rc;
} TrayIcon;

static TrayIcon g_tray[MAX_TRAY_ICONS];
static int      g_tray_cnt = 0;
static HWND     g_tray_last_click_h = NULL;
static uint32_t g_tray_last_click_id = 0;
static DWORD    g_tray_last_click_tick = 0;

static wchar_t  g_toast_title[96] = {0};
static wchar_t  g_toast_body[256] = {0};

void diadem_notify_toast(const wchar_t *title, const wchar_t *body) {
    lstrcpynW(g_toast_title, title ? title : L"Necropane", 96);
    lstrcpynW(g_toast_body, body ? body : L"", 256);
    if (g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_TOAST, 0, 0);
}

int32_t diadem_toast_title(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w <= 1) return 0;
    int n = 0; while (g_toast_title[n] && n + 1 < cap_w) { out_w[n] = g_toast_title[n]; n++; }
    out_w[n] = 0; return n;
}

int32_t diadem_toast_body(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w <= 1) return 0;
    int n = 0; while (g_toast_body[n] && n + 1 < cap_w) { out_w[n] = g_toast_body[n]; n++; }
    out_w[n] = 0; return n;
}

int32_t diadem_tray_tip(int32_t idx, uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w <= 1) return 0;
    int vis = 0;
    for (int i = 0; i < g_tray_cnt; i++) {
        if (!g_tray[i].hidden && g_tray[i].icon) {
            if (vis == idx) {
                int n = 0; while (g_tray[i].tip[n] && n + 1 < cap_w) { out_w[n] = g_tray[i].tip[n]; n++; }
                out_w[n] = 0; return n;
            }
            vis++;
        }
    }
    out_w[0] = 0; return 0;
}

static uint32_t rd_u32(const uint8_t *p, size_t off) {
    return (uint32_t)p[off] | ((uint32_t)p[off+1] << 8) | ((uint32_t)p[off+2] << 16) | ((uint32_t)p[off+3] << 24);
}

static int guid_nonzero(const uint8_t g[16]) {
    for (int i = 0; i < 16; i++) if (g[i]) return 1;
    return 0;
}

static int is_explorer_builtin_tray(const uint8_t g[16]) {
    /* Explorer's own Volume/Network/Power GUIDs ({7820AE73/74/75-23E3-4229-82C1-E41CB67D5B9C}) */
    static const uint8_t tail[15] = { 0xAE, 0x20, 0x78, 0xE3, 0x23, 0x29, 0x42, 0x82, 0xC1, 0xE4, 0x1C, 0xB6, 0x7D, 0x5B, 0x9C };
    return (g[0] >= 0x73 && g[0] <= 0x75 && memcmp(g + 1, tail, 15) == 0);
}

static void prune_dead_tray(void) {
    int out = 0;
    for (int i = 0; i < g_tray_cnt; i++) {
        if (g_tray[i].hwnd && !IsWindow(g_tray[i].hwnd)) {
            if (g_tray[i].icon) DestroyIcon(g_tray[i].icon);
            continue;
        }
        if (out != i) g_tray[out] = g_tray[i];
        out++;
    }
    g_tray_cnt = out;
}

static LRESULT handle_tray_notify(const uint8_t *d, size_t len) {
    if (len < TRAY_DATA_MIN) return 0;
    uint32_t op    = rd_u32(d, 4);
    HWND     h     = (HWND)(intptr_t)(int32_t)rd_u32(d, 12);
    uint32_t uid   = rd_u32(d, 16);
    uint32_t flags = rd_u32(d, 20);
    uint8_t  guid[16];
    if (flags & 0x20) memcpy(guid, d + 944, 16); else ZeroMemory(guid, 16);
    int has_guid = guid_nonzero(guid);

    if (op == 0 && !h) return 0;
    if (has_guid && is_explorer_builtin_tray(guid)) return 1;

    prune_dead_tray();
    int pos = -1;
    for (int i = 0; i < g_tray_cnt; i++) {
        if (has_guid) {
            if (memcmp(g_tray[i].guid, guid, 16) == 0) { pos = i; break; }
        } else {
            if (g_tray[i].hwnd == h && g_tray[i].uid == uid && !guid_nonzero(g_tray[i].guid)) { pos = i; break; }
        }
    }

    int changed = 0;
    if (op == 2) { /* NIM_DELETE */
        if (pos >= 0) {
            if (g_tray[pos].icon) DestroyIcon(g_tray[pos].icon);
            for (int k = pos; k + 1 < g_tray_cnt; k++) g_tray[k] = g_tray[k + 1];
            g_tray_cnt--;
            changed = 1;
        }
        if (changed && g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_TRAY_CHANGED, 0, 0);
        return 1;
    }
    if (op == 4) { /* NIM_SETVERSION */
        if (pos >= 0) g_tray[pos].ver = rd_u32(d, 808);
        return 1;
    }
    if (op == 0 || op == 1) { /* NIM_ADD or NIM_MODIFY */
        if (pos < 0) {
            if (op == 1) return 0; /* Modify of unknown icon -> fail so app sends NIM_ADD */
            if (g_tray_cnt >= MAX_TRAY_ICONS) return 0;
            pos = g_tray_cnt++;
            ZeroMemory(&g_tray[pos], sizeof(TrayIcon));
            g_tray[pos].hwnd = h;
            g_tray[pos].uid  = uid;
            memcpy(g_tray[pos].guid, guid, 16);
            GetWindowThreadProcessId(h, &g_tray[pos].pid);
            changed = 1;
        }
        TrayIcon *t = &g_tray[pos];
        if (h) { t->hwnd = h; t->uid = uid; }
        if (flags & 1) t->cb = rd_u32(d, 24);
        if (flags & 2) {
            HICON raw = (HICON)(intptr_t)(int32_t)rd_u32(d, 28);
            if (!raw) {
                if (t->icon) { DestroyIcon(t->icon); t->icon = NULL; changed = 1; }
            } else {
                HICON cp = CopyIcon(raw);
                if (cp) {
                    if (t->icon) DestroyIcon(t->icon);
                    t->icon = cp;
                    changed = 1;
                }
            }
        }
        if (flags & 4) {
            const uint16_t *src = (const uint16_t *)(d + 32);
            int n = 0;
            while (n < 127 && src[n]) { t->tip[n] = src[n]; n++; }
            t->tip[n] = 0;
        }
        if (flags & 0x10) { /* NIF_INFO tray balloon notification -> native Necropane toast! */
            const uint16_t *bsrc = (const uint16_t *)(d + 296);
            const uint16_t *tsrc = (const uint16_t *)(d + 812);
            int bn = 0; while (bn < 255 && bsrc[bn]) { g_toast_body[bn] = bsrc[bn]; bn++; } g_toast_body[bn] = 0;
            int tn = 0; while (tn < 95  && tsrc[tn]) { g_toast_title[tn] = tsrc[tn]; tn++; } g_toast_title[tn] = 0;
            if (tn == 0 && t->tip[0]) lstrcpynW(g_toast_title, t->tip, 96);
            if (bn > 0 && g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_TOAST, 0, 0);
        }
        if ((flags & 8) && (rd_u32(d, 292) & 1)) {
            int hid = (rd_u32(d, 288) & 1) ? 1 : 0;
            if (t->hidden != hid) { t->hidden = hid; changed = 1; }
        }
        if (changed && g_bar_main_hwnd) PostMessageW(g_bar_main_hwnd, WM_DIADEM_TRAY_CHANGED, 0, 0);
        return 1;
    }
    return 1;
}

static LRESULT CALLBACK tray_host_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == 0x4EF) { /* SHQueryUserNotificationState */
        HWND other = find_explorer_tray();
        DWORD_PTR res = 0;
        if (other) SendMessageTimeoutW(other, msg, wp, lp, SMTO_ABORTIFHUNG, 250, &res);
        return res ? (LRESULT)res : 5; /* QUNS_ACCEPTS_NOTIFICATIONS */
    }
    if (msg == WM_COPYDATA && lp) {
        const COPYDATASTRUCT *cds = (const COPYDATASTRUCT *)lp;
        if (cds->dwData == 1 && cds->cbData >= TRAY_DATA_MIN && cds->lpData) {
            return handle_tray_notify((const uint8_t *)cds->lpData, cds->cbData);
        }
        if (cds->dwData == 3 && cds->cbData >= 40 && cds->lpData) {
            /* Shell_NotifyIconGetRect */
            const uint8_t *d = (const uint8_t *)cds->lpData;
            uint32_t qop = rd_u32(d, 4);
            HWND qh = (HWND)(intptr_t)(int32_t)rd_u32(d, 16);
            uint32_t quid = rd_u32(d, 20);
            const uint8_t *qguid = d + 24;
            int has_g = guid_nonzero(qguid);
            for (int i = 0; i < g_tray_cnt; i++) {
                if (g_tray[i].hidden) continue;
                int match = has_g ? (memcmp(g_tray[i].guid, qguid, 16) == 0)
                                  : (g_tray[i].hwnd == qh && g_tray[i].uid == quid);
                if (match) {
                    RECT r = g_tray[i].last_rc;
                    if (r.right <= r.left && g_bar_main_hwnd) GetWindowRect(g_bar_main_hwnd, &r);
                    int a = (qop == 1) ? r.left : (r.right - r.left);
                    int b = (qop == 1) ? r.top  : (r.bottom - r.top);
                    return (LRESULT)(int32_t)(((uint32_t)a & 0xFFFFu) | (((uint32_t)b & 0xFFFFu) << 16));
                }
            }
        }
        /* Forward SHAppBarMessage and all other WM_COPYDATA to Explorer's real Shell_TrayWnd! */
        HWND other = find_explorer_tray();
        if (other) {
            DWORD_PTR res = 0;
            SendMessageTimeoutW(other, msg, wp, lp, SMTO_ABORTIFHUNG, 300, &res);
            return (LRESULT)res;
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void diadem_tray_start(uint64_t bar_hwnd_u) {
    g_bar_main_hwnd = (HWND)(uintptr_t)bar_hwnd_u;
    if (g_tray_host) return;
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc; ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = tray_host_proc;
    wc.hInstance = hi;
    wc.lpszClassName = L"Shell_TrayWnd";
    RegisterClassW(&wc);
    g_tray_host = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
        L"Shell_TrayWnd", NULL, WS_POPUP, 0, 0, 0, 0, NULL, NULL, hi, NULL);
    if (!g_tray_host) return;
    ChangeWindowMessageFilterEx(g_tray_host, WM_COPYDATA, MSGFLT_ALLOW, NULL);
    ChangeWindowMessageFilterEx(g_tray_host, 0x4EF, MSGFLT_ALLOW, NULL);
    SetPropW(g_tray_host, L"TaskbandHWND", (HANDLE)g_tray_host);

    WNDCLASSW nc; ZeroMemory(&nc, sizeof(nc));
    nc.lpfnWndProc = DefWindowProcW;
    nc.hInstance = hi;
    nc.lpszClassName = L"TrayNotifyWnd";
    RegisterClassW(&nc);
    g_tray_notify = CreateWindowExW(0, L"TrayNotifyWnd", NULL, WS_CHILD, 0, 0, 0, 0, g_tray_host, NULL, hi, NULL);

    g_msg_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    if (g_msg_taskbar_created) {
        SendNotifyMessageW(HWND_BROADCAST, g_msg_taskbar_created, 0, 0);
    }
}

void diadem_tray_sync(uint64_t bar_hwnd_u) {
    if (!g_tray_host || !bar_hwnd_u) return;
    RECT r;
    if (GetWindowRect((HWND)(uintptr_t)bar_hwnd_u, &r)) {
        HWND first = FindWindowW(L"Shell_TrayWnd", NULL);
        UINT zflags = (first != g_tray_host) ? SWP_NOACTIVATE : (SWP_NOZORDER | SWP_NOACTIVATE);
        SetWindowPos(g_tray_host, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, zflags);
        if (g_tray_notify) {
            SetWindowPos(g_tray_notify, NULL, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    prune_dead_tray();
}

void diadem_tray_stop(void) {
    for (int i = 0; i < g_tray_cnt; i++) {
        if (g_tray[i].icon) DestroyIcon(g_tray[i].icon);
    }
    g_tray_cnt = 0;
    if (g_tray_host) {
        DestroyWindow(g_tray_host);
        g_tray_host = NULL;
        g_tray_notify = NULL;
    }
    if (g_msg_taskbar_created) {
        SendNotifyMessageW(HWND_BROADCAST, g_msg_taskbar_created, 0, 0);
    }
}

int32_t diadem_tray_count(void) {
    prune_dead_tray();
    int vis = 0;
    for (int i = 0; i < g_tray_cnt; i++) {
        if (!g_tray[i].hidden && g_tray[i].icon) vis++;
    }
    return vis;
}

static int tray_nth_visible(int idx) {
    int vis = 0;
    for (int i = 0; i < g_tray_cnt; i++) {
        if (!g_tray[i].hidden && g_tray[i].icon) {
            if (vis == idx) return i;
            vis++;
        }
    }
    return -1;
}

int32_t diadem_tray_draw(uint64_t hdc_u, uint64_t bar_hwnd_u, int32_t idx, int32_t x, int32_t y, int32_t sz) {
    if (!hdc_u || sz <= 0) return 0;
    int real = tray_nth_visible(idx);
    if (real < 0 || !g_tray[real].icon) return 0;
    if (bar_hwnd_u) {
        POINT pt = { x, y };
        ClientToScreen((HWND)(uintptr_t)bar_hwnd_u, &pt);
        g_tray[real].last_rc.left = pt.x;
        g_tray[real].last_rc.top = pt.y;
        g_tray[real].last_rc.right = pt.x + sz;
        g_tray[real].last_rc.bottom = pt.y + sz;
    }
    return DrawIconEx((HDC)(uintptr_t)hdc_u, x, y, g_tray[real].icon, sz, sz, 0, NULL, DI_NORMAL) ? 1 : 0;
}

static void post_tray_ev(const TrayIcon *t, UINT ev) {
    if (t->ver >= 4) {
        POINT pt = {0, 0};
        GetCursorPos(&pt);
        WPARAM wp = (WPARAM)(((uint32_t)pt.x & 0xFFFFu) | (((uint32_t)pt.y & 0xFFFFu) << 16));
        LPARAM lp = (LPARAM)(ev | ((t->uid & 0xFFFFu) << 16));
        PostMessageW(t->hwnd, t->cb, wp, lp);
    } else {
        PostMessageW(t->hwnd, t->cb, (WPARAM)t->uid, (LPARAM)ev);
    }
}

void diadem_tray_click(int32_t idx, int32_t right) {
    int real = tray_nth_visible(idx);
    if (real < 0) return;
    TrayIcon *t = &g_tray[real];
    if (!t->hwnd || !t->cb) return;
    DWORD pid = 0;
    GetWindowThreadProcessId(t->hwnd, &pid);
    if (pid) AllowSetForegroundWindow(pid);
    if (!right) {
        DWORD now = GetTickCount();
        int dbl = (g_tray_last_click_h == t->hwnd && g_tray_last_click_id == t->uid &&
                   (now - g_tray_last_click_tick) <= GetDoubleClickTime());
        g_tray_last_click_h = dbl ? NULL : t->hwnd;
        g_tray_last_click_id = dbl ? 0 : t->uid;
        g_tray_last_click_tick = dbl ? 0 : now;
        post_tray_ev(t, WM_LBUTTONDOWN);
        post_tray_ev(t, WM_LBUTTONUP);
        if (t->ver >= 3) post_tray_ev(t, 0x400); /* NIN_SELECT */
        if (dbl) post_tray_ev(t, WM_LBUTTONDBLCLK);
    } else {
        post_tray_ev(t, WM_RBUTTONDOWN);
        post_tray_ev(t, WM_RBUTTONUP);
        if (t->ver >= 3) post_tray_ev(t, WM_CONTEXTMENU);
    }
}

/* ---- 6. Real Windows Start Menu App Index + Search + Shell Icon Cache ---- */
#define MAX_START_APPS 384

typedef struct {
    wchar_t name[96];
    wchar_t path[MAX_PATH];
    wchar_t args[64];
    HICON   icon;
    int     icon_loaded;
    int     pinned; /* 1 = built-in system / Necropane entry */
} StartApp;

static StartApp g_sapps[MAX_START_APPS];
static int      g_sapps_cnt = 0;
static int      g_sfilt[MAX_START_APPS];
static int      g_sfilt_cnt = 0;
static int      g_sapps_scanned = 0;

static wchar_t wlower(wchar_t c) { return (c >= L'A' && c <= L'Z') ? (wchar_t)(c + 32) : c; }

static int wstarts_ci(const wchar_t *s, const wchar_t *pre) {
    while (*pre) { if (wlower(*s++) != wlower(*pre++)) return 0; }
    return 1;
}

static int wcontains_ci(const wchar_t *s, const wchar_t *sub) {
    if (!sub || !sub[0]) return 1;
    for (const wchar_t *p = s; *p; p++) {
        if (wstarts_ci(p, sub)) return 1;
    }
    return 0;
}

static int start_is_noise(const wchar_t *name) {
    return wstarts_ci(name, L"uninstall") || wstarts_ci(name, L"readme") ||
           wstarts_ci(name, L"website") || wstarts_ci(name, L"license") ||
           wstarts_ci(name, L"documentation") || wstarts_ci(name, L"help ") ||
           wcontains_ci(name, L"uninstall ");
}

static void start_add_app(const wchar_t *name, const wchar_t *path, const wchar_t *args, int pinned) {
    if (g_sapps_cnt >= MAX_START_APPS || !name || !name[0] || !path || !path[0]) return;
    for (int i = 0; i < g_sapps_cnt; i++) {
        if (lstrcmpiW(g_sapps[i].name, name) == 0) return;
    }
    StartApp *a = &g_sapps[g_sapps_cnt++];
    ZeroMemory(a, sizeof(*a));
    lstrcpynW(a->name, name, 96);
    lstrcpynW(a->path, path, MAX_PATH);
    if (args) lstrcpynW(a->args, args, 64);
    a->pinned = pinned;
}

static void scan_start_dir(const wchar_t *dir, int depth) {
    if (depth > 4 || g_sapps_cnt >= MAX_START_APPS) return;
    wchar_t pat[MAX_PATH];
    wsprintfW(pat, L"%ls\\*", dir);
    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(pat, &fd);
    if (hf == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == L'.') continue;
        wchar_t full[MAX_PATH];
        if (lstrlenW(dir) + lstrlenW(fd.cFileName) + 2 >= MAX_PATH) continue;
        wsprintfW(full, L"%ls\\%ls", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            scan_start_dir(full, depth + 1);
        } else {
            int len = lstrlenW(fd.cFileName);
            if (len > 4 && lstrcmpiW(fd.cFileName + len - 4, L".lnk") == 0) {
                wchar_t disp[96];
                int n = len - 4; if (n > 95) n = 95;
                memcpy(disp, fd.cFileName, (size_t)n * sizeof(wchar_t));
                disp[n] = 0;
                if (!start_is_noise(disp)) {
                    start_add_app(disp, full, NULL, 0);
                }
            }
        }
    } while (FindNextFileW(hf, &fd) && g_sapps_cnt < MAX_START_APPS);
    FindClose(hf);
}

static void sort_start_apps(void) {
    /* Simple insertion sort keeping pinned items first, then alphabetical by display name. */
    for (int i = 1; i < g_sapps_cnt; i++) {
        StartApp cur = g_sapps[i];
        int j = i - 1;
        while (j >= 0) {
            int cmp = 0;
            if (g_sapps[j].pinned != cur.pinned) cmp = (g_sapps[j].pinned < cur.pinned) ? 1 : -1;
            else cmp = lstrcmpiW(g_sapps[j].name, cur.name);
            if (cmp <= 0) break;
            g_sapps[j + 1] = g_sapps[j];
            j--;
        }
        g_sapps[j + 1] = cur;
    }
}

void diadem_start_scan(void) {
    for (int i = 0; i < g_sapps_cnt; i++) {
        if (g_sapps[i].icon) DestroyIcon(g_sapps[i].icon);
    }
    g_sapps_cnt = 0;

    wchar_t dir[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, dir, MAX_PATH);
    int dl = lstrlenW(dir);
    while (dl > 0 && dir[dl - 1] != L'\\') dl--;
    dir[dl] = 0;

    /* Core Necropane & Essential Windows Tools always available and searchable */
    wchar_t p[MAX_PATH];
    wsprintfW(p, L"%lsvena.exe", dir);        if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) start_add_app(L"File Manager", p, NULL, 1);
    wsprintfW(p, L"%lspulse.exe", dir);       if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) start_add_app(L"Task Manager", p, NULL, 1);
    wsprintfW(p, L"%lshumours.exe", dir);     if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) start_add_app(L"Settings", p, NULL, 1);
    wsprintfW(p, L"%lsphiltre.exe", dir);     if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) start_add_app(L"Theme & Glass", p, NULL, 1);
    wsprintfW(p, L"%lschirurgeon.exe", dir);  if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) start_add_app(L"Accessories", p, NULL, 1);
    wsprintfW(p, L"%lsarteria.exe", dir);     if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) start_add_app(L"Disk Map", p, NULL, 1);
    wsprintfW(p, L"%lssigil.exe", dir);       if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) start_add_app(L"Shortcuts", p, NULL, 1);
    wsprintfW(p, L"%lsbanshee.exe", dir);     if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) start_add_app(L"Media Bar", p, NULL, 1);
    start_add_app(L"Control Panel", L"C:\\Windows\\System32\\control.exe", NULL, 1);
    start_add_app(L"Windows Settings", L"ms-settings:", NULL, 1);
    start_add_app(L"PowerShell", L"C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe", NULL, 1);
    start_add_app(L"Command Prompt", L"C:\\Windows\\System32\\cmd.exe", NULL, 1);
    start_add_app(L"Registry Editor", L"C:\\Windows\\regedit.exe", NULL, 0);
    start_add_app(L"Device Manager", L"C:\\Windows\\System32\\devmgmt.msc", NULL, 0);
    start_add_app(L"Disk Management", L"C:\\Windows\\System32\\diskmgmt.msc", NULL, 0);

    wchar_t base[MAX_PATH] = {0};
    if (GetEnvironmentVariableW(L"ProgramData", base, MAX_PATH) > 0) {
        wchar_t sm[MAX_PATH];
        wsprintfW(sm, L"%ls\\Microsoft\\Windows\\Start Menu\\Programs", base);
        scan_start_dir(sm, 0);
    }
    if (GetEnvironmentVariableW(L"APPDATA", base, MAX_PATH) > 0) {
        wchar_t sm[MAX_PATH];
        wsprintfW(sm, L"%ls\\Microsoft\\Windows\\Start Menu\\Programs", base);
        scan_start_dir(sm, 0);
    }

    sort_start_apps();
    g_sapps_scanned = 1;
    g_sfilt_cnt = g_sapps_cnt;
    for (int i = 0; i < g_sapps_cnt; i++) g_sfilt[i] = i;
}

int32_t diadem_start_filter(const uint16_t *query_w) {
    if (!g_sapps_scanned) diadem_start_scan();
    const wchar_t *q = (const wchar_t *)query_w;
    g_sfilt_cnt = 0;
    if (!q || !q[0]) {
        for (int i = 0; i < g_sapps_cnt; i++) g_sfilt[g_sfilt_cnt++] = i;
        return g_sfilt_cnt;
    }
    /* Prefix matches first, then substring matches */
    for (int i = 0; i < g_sapps_cnt; i++) {
        if (wstarts_ci(g_sapps[i].name, q)) g_sfilt[g_sfilt_cnt++] = i;
    }
    for (int i = 0; i < g_sapps_cnt; i++) {
        if (!wstarts_ci(g_sapps[i].name, q) && wcontains_ci(g_sapps[i].name, q)) g_sfilt[g_sfilt_cnt++] = i;
    }
    return g_sfilt_cnt;
}

int32_t diadem_start_name(int32_t idx, uint16_t *out_w, int32_t cap_w) {
    if (idx < 0 || idx >= g_sfilt_cnt || !out_w || cap_w <= 1) return 0;
    const wchar_t *nm = g_sapps[g_sfilt[idx]].name;
    int n = 0;
    while (nm[n] && n + 1 < cap_w) { out_w[n] = nm[n]; n++; }
    out_w[n] = 0;
    return n;
}

int32_t diadem_start_draw_icon(uint64_t hdc_u, int32_t idx, int32_t x, int32_t y, int32_t sz) {
    if (!hdc_u || idx < 0 || idx >= g_sfilt_cnt || sz <= 0) return 0;
    StartApp *a = &g_sapps[g_sfilt[idx]];
    if (!a->icon_loaded) {
        a->icon_loaded = 1;
        SHFILEINFOW sfi;
        ZeroMemory(&sfi, sizeof(sfi));
        if (SHGetFileInfoW(a->path, 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON) && sfi.hIcon) {
            a->icon = sfi.hIcon;
        }
    }
    if (!a->icon) return 0;
    return DrawIconEx((HDC)(uintptr_t)hdc_u, x, y, a->icon, sz, sz, 0, NULL, DI_NORMAL) ? 1 : 0;
}

int32_t diadem_start_launch(int32_t idx) {
    if (idx < 0 || idx >= g_sfilt_cnt) return 0;
    StartApp *a = &g_sapps[g_sfilt[idx]];
    HINSTANCE r = ShellExecuteW(NULL, L"open", a->path, a->args[0] ? a->args : NULL, NULL, SW_SHOWNORMAL);
    return ((intptr_t)r > 32) ? 1 : 0;
}

void diadem_open_uri(const uint16_t *uri_w) {
    if (!uri_w || !uri_w[0]) return;
    ShellExecuteW(NULL, L"open", (const wchar_t *)uri_w, NULL, NULL, SW_SHOWNORMAL);
}

/* Reliably give foreground & keyboard focus to Start / Flyout popup even when triggered from Win-key hook. */
void diadem_focus_popup(uint64_t hwnd_u) {
    if (!hwnd_u) return;
    HWND h = (HWND)(uintptr_t)hwnd_u;
    HWND fg = GetForegroundWindow();
    DWORD fg_tid = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
    DWORD my_tid = GetCurrentThreadId();
    int attached = 0;
    if (fg_tid && fg_tid != my_tid) {
        attached = AttachThreadInput(my_tid, fg_tid, TRUE) ? 1 : 0;
    }
    BringWindowToTop(h);
    SetForegroundWindow(h);
    SetActiveWindow(h);
    SetFocus(h);
    if (attached) AttachThreadInput(my_tid, fg_tid, FALSE);
}

/* ---- 7. Window Chrome & Icon Extraction Helpers ---- */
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

/* ---- 8. Crisp Anti-Aliased SDF Vector Icon Renderer ---- */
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
    float pxw = inv;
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
                /* Crisp 4-pane Necropane architectural glass mark (zero blood drop; 4th pane uses live accent `cr`) */
                float p1 = sd_box(u, v, 0.30f, 0.30f, 0.16f, 0.16f, 0.05f);
                float p2 = sd_box(u, v, 0.70f, 0.30f, 0.16f, 0.16f, 0.05f);
                float p3 = sd_box(u, v, 0.30f, 0.70f, 0.16f, 0.16f, 0.05f);
                float p4 = sd_box(u, v, 0.70f, 0.70f, 0.16f, 0.16f, 0.05f);
                float dw = p1; if (p2 < dw) dw = p2; if (p3 < dw) dw = p3;
                float cw = 0.5f - dw / pxw;
                float ca = 0.5f - p4 / pxw;
                if (ca > cw && ca > 0.0f) { cov = ca; col = cr; }
                else if (cw > 0.0f) { cov = cw; col = (param != 0) ? 0x0018181Bu : 0x00F2EDF0u; }
            } else if (kind == 1) {
                float rc = d_sqrtf((u - 0.43f) * (u - 0.43f) + (v - 0.43f) * (v - 0.43f)) - 0.25f;
                if (rc < 0) rc = -rc;
                float d = rc - stroke * 0.55f;
                float h = sd_seg(u, v, 0.62f, 0.62f, 0.85f, 0.85f) - stroke * 0.60f;
                if (h < d) d = h;
                cov = 0.5f - d / pxw;
            } else if (kind == 2) {
                float body = sd_box(u, v, 0.50f, 0.57f, 0.37f, 0.26f, 0.08f);
                float tab  = sd_box(u, v, 0.32f, 0.32f, 0.17f, 0.09f, 0.05f);
                float outer = body < tab ? body : tab;
                float ring = outer < 0 ? -outer : outer;
                float d = ring - stroke * 0.52f;
                if (outer < 0 && d > 0) cov = 0.18f;
                float edge = 0.5f - d / pxw;
                if (edge > cov) cov = edge;
            } else if (kind == 3) {
                float d = sd_seg(u, v, 0.08f, 0.54f, 0.28f, 0.54f);
                float s1 = sd_seg(u, v, 0.28f, 0.54f, 0.40f, 0.20f); if (s1 < d) d = s1;
                float s2 = sd_seg(u, v, 0.40f, 0.20f, 0.56f, 0.80f); if (s2 < d) d = s2;
                float s3 = sd_seg(u, v, 0.56f, 0.80f, 0.68f, 0.48f); if (s3 < d) d = s3;
                float s4 = sd_seg(u, v, 0.68f, 0.48f, 0.92f, 0.48f); if (s4 < d) d = s4;
                d -= stroke * 0.55f;
                cov = 0.5f - d / pxw;
            } else if (kind == 4) {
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
                float body = sd_box(u, v, 0.50f, 0.65f, 0.27f, 0.22f, 0.06f);
                float sh = d_sqrtf((u - 0.50f) * (u - 0.50f) + (v - 0.36f) * (v - 0.36f)) - 0.17f;
                if (sh < 0) sh = -sh;
                sh -= stroke * 0.52f;
                if (v > 0.45f) sh = 1.0f;
                float d = body < sh ? body : sh;
                cov = 0.5f - d / pxw;
            } else if (kind == 9) {
                float b1 = sd_box(u, v, 0.32f, 0.50f, 0.18f, 0.33f, 0.05f);
                float b2 = sd_box(u, v, 0.70f, 0.33f, 0.15f, 0.16f, 0.05f);
                float b3 = sd_box(u, v, 0.70f, 0.69f, 0.15f, 0.14f, 0.05f);
                float d = b1; if (b2 < d) d = b2; if (b3 < d) d = b3;
                cov = 0.5f - d / pxw;
            } else if (kind == 10) {
                float c1 = d_sqrtf((u - 0.42f) * (u - 0.42f) + (v - 0.46f) * (v - 0.46f)) - 0.24f;
                float c2 = d_sqrtf((u - 0.62f) * (u - 0.62f) + (v - 0.58f) * (v - 0.58f)) - 0.21f;
                float r1 = (c1 < 0 ? -c1 : c1) - stroke * 0.5f;
                float r2 = (c2 < 0 ? -c2 : c2) - stroke * 0.5f;
                float d = r1 < r2 ? r1 : r2;
                cov = 0.5f - d / pxw;
            } else if (kind == 11) {
                float head = d_sqrtf((u - 0.36f) * (u - 0.36f) + (v - 0.72f) * (v - 0.72f)) - 0.13f;
                float stem = sd_seg(u, v, 0.47f, 0.70f, 0.47f, 0.22f) - stroke * 0.50f;
                float flag = sd_seg(u, v, 0.47f, 0.22f, 0.74f, 0.32f) - stroke * 0.55f;
                float d = head < stem ? head : stem; if (flag < d) d = flag;
                cov = 0.5f - d / pxw;
            } else if (kind == 12) {
                float d = 1.0f;
                float cs[2] = { 0.33f, 0.67f };
                for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) {
                    float b = sd_box(u, v, cs[i], cs[j], 0.12f, 0.12f, 0.04f);
                    if (b < d) d = b;
                }
                cov = 0.5f - d / pxw;
            } else if (kind == 13) {
                float b = sd_box(u, v, 0.50f, 0.52f, 0.37f, 0.23f, 0.06f);
                float ring = (b < 0 ? -b : b) - stroke * 0.48f;
                float bar  = sd_seg(u, v, 0.32f, 0.62f, 0.68f, 0.62f) - stroke * 0.45f;
                float k1   = sd_seg(u, v, 0.28f, 0.44f, 0.42f, 0.44f) - stroke * 0.45f;
                float k2   = sd_seg(u, v, 0.56f, 0.44f, 0.72f, 0.44f) - stroke * 0.45f;
                float d = ring; if (bar < d) d = bar; if (k1 < d) d = k1; if (k2 < d) d = k2;
                cov = 0.5f - d / pxw;
            } else if (kind == 14) {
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
    int32_t *rects;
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

/* ---- 9. Core Audio Volume & Software Brightness / Night Light ---- */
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

static int32_t g_bright = 100;
static int32_t g_night  = 0;

static int32_t apply_gamma(void) {
    HDC dc = GetDC(NULL);
    if (!dc) return 0;
    WORD ramp[3][256];
    float rb = (float)g_bright / 100.0f;
    float rg = g_night ? (rb * 0.84f) : rb;
    float rbl = g_night ? (rb * 0.62f) : rb;
    for (int i = 0; i < 256; i++) {
        uint32_t vr = (uint32_t)((float)i * 257.0f * rb);  if (vr > 65535u) vr = 65535u;
        uint32_t vg = (uint32_t)((float)i * 257.0f * rg);  if (vg > 65535u) vg = 65535u;
        uint32_t vb = (uint32_t)((float)i * 257.0f * rbl); if (vb > 65535u) vb = 65535u;
        ramp[0][i] = (WORD)vr;
        ramp[1][i] = (WORD)vg;
        ramp[2][i] = (WORD)vb;
    }
    BOOL ok = SetDeviceGammaRamp(dc, ramp);
    ReleaseDC(NULL, dc);
    return ok ? 1 : 0;
}

int32_t diadem_get_bright(void) { return g_bright; }
int32_t diadem_set_bright(int32_t pct) {
    if (pct < 20) pct = 20;
    if (pct > 100) pct = 100;
    g_bright = pct;
    return apply_gamma();
}
int32_t diadem_get_night(void) { return g_night; }
int32_t diadem_toggle_night(void) { g_night = g_night ? 0 : 1; return apply_gamma(); }
