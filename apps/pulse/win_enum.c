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
