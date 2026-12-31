#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>
#include <stdint.h>

/* The windows a person can see, one for each process: the topmost. table.blood reads these, see FACE. */
typedef struct { uint32_t pid, hung, len, none; WCHAR text[128]; } Face;
typedef struct { Face *rows; uint32_t count, most; } Bag;

static BOOL CALLBACK each(HWND h, LPARAM at) {
    Bag *b = (Bag *)at;
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER) || GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    /* A Store app that sleeps, or a window on another desktop, is still there but hidden. */
    DWORD veiled = 0;
    if (DwmGetWindowAttribute(h, DWMWA_CLOAKED, &veiled, sizeof veiled) == S_OK && veiled & 1) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (!pid || b->count >= b->most) return b->count < b->most;
    for (uint32_t i = 0; i < b->count; i++) if (b->rows[i].pid == pid) { if (IsHungAppWindow(h)) b->rows[i].hung = 1; return TRUE; }
    Face *f = &b->rows[b->count];
    /* This one reads the title without asking the window, which may not answer. */
    int n = InternalGetWindowText(h, f->text, 128);
    if (n <= 0) return TRUE;
    f->pid = pid;
    f->hung = IsHungAppWindow(h) != 0;
    f->len = (uint32_t)n * 2;
    f->none = 0;
    b->count++;
    return TRUE;
}

uint32_t pulse_faces(Face *rows, uint32_t most) {
    Bag b = { rows, 0, most };
    EnumWindows(each, (LPARAM)&b);
    return b.count;
}

uint32_t pulse_numa_nodes(void) {
    ULONG highest = 0;
    return GetNumaHighestNodeNumber(&highest) ? (uint32_t)(highest + 1) : 1u;
}

uint32_t pulse_boot_ms(void) {
    DWORD ms = 0, cb = sizeof(ms), ty = 0;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power",
        L"POSTTime", RRF_RT_REG_DWORD, &ty, &ms, &cb) == ERROR_SUCCESS) {
        return (uint32_t)ms;
    }
    return 0;
}

uint32_t pulse_npu_desc(uint16_t *out, uint32_t cap) {
    if (!out || cap < 8) return 0;
    out[0] = 0;
    HKEY k = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Control\\Class\\{f01a9d53-3ff6-48d2-9f97-c8a7004be10a}",
        0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    WCHAR sub[64];
    uint32_t len = 0;
    for (DWORD i = 0; i < 16; i++) {
        DWORD sl = 64;
        if (RegEnumKeyExW(k, i, sub, &sl, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        DWORD cb = cap * 2;
        if (RegGetValueW(k, sub, L"DriverDesc", RRF_RT_REG_SZ, NULL, out, &cb) == ERROR_SUCCESS && cb >= 4) {
            len = (cb / 2) - 1;
            break;
        }
    }
    RegCloseKey(k);
    return len;
}
