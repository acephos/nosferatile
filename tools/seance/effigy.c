/* Stand-ins for Windows' power plans and screen, linked in place of the real ones.
   The pretend state lives in the file named by NF_EFFIGY, so it lasts from one run to the next. */
#include <windows.h>
#include <string.h>

typedef struct { GUID id; WCHAR name[32]; DWORD set[7]; } Plan;
static struct { DWORD plans, active, rate, tested, fail; Plan plan[8]; } s;

static void turn(int save) {
    WCHAR path[600]; DWORD n;
    GetEnvironmentVariableW(L"NF_EFFIGY", path, 600);
    HANDLE f = CreateFileW(path, save ? GENERIC_WRITE : GENERIC_READ, 0, 0, save ? CREATE_ALWAYS : OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) ExitProcess(99);
    if (save) WriteFile(f, &s, sizeof s, &n, 0); else ReadFile(f, &s, sizeof s, &n, 0);
    CloseHandle(f);
}
static Plan *at(const GUID *g) {
    for (DWORD i = 0; i < s.plans; i++) if (!memcmp(g, &s.plan[i].id, 16)) return &s.plan[i];
    return 0;
}
DWORD WINAPI PowerGetActiveScheme(HKEY k, GUID **out) {
    turn(0); *out = LocalAlloc(LPTR, 16); **out = s.plan[s.active].id; return 0;
}
DWORD WINAPI PowerSetActiveScheme(HKEY k, const GUID *g) {
    turn(0); Plan *p = at(g); if (!p) return 2; s.active = (DWORD)(p - s.plan); turn(1); return 0;
}
DWORD WINAPI PowerDuplicateScheme(HKEY k, const GUID *from, GUID **out) {
    turn(0); Plan *p = at(from); if (!p) return 2; if (s.fail) return 5;
    Plan *q = &s.plan[s.plans]; *q = *p; q->id.Data1 = 0x1000 + s.plans++;
    if (!*out) *out = LocalAlloc(LPTR, 16);
    **out = q->id; turn(1); return 0;
}
DWORD WINAPI PowerWriteFriendlyName(HKEY k, const GUID *g, const GUID *a, const GUID *b, UCHAR *t, DWORD n) {
    turn(0); Plan *p = at(g); if (!p || a || b || n > 64 || n < 2 || t[n - 2]) return 87; memcpy(p->name, t, n); turn(1); return 0;
}
DWORD WINAPI PowerWriteDescription(HKEY k, const GUID *g, const GUID *a, const GUID *b, UCHAR *t, DWORD n) { return at(g) ? 0 : 2; }
DWORD WINAPI PowerReadFriendlyName(HKEY k, const GUID *g, const GUID *a, const GUID *b, UCHAR *t, DWORD *n) {
    turn(0); Plan *p = at(g); if (!p) return 2; DWORD len = (lstrlenW(p->name) + 1) * 2;
    if (*n < len) return 234; memcpy(t, p->name, len); *n = len; return 0;
}
DWORD WINAPI PowerEnumerate(HKEY k, const GUID *g, const GUID *sub, DWORD kind, ULONG i, UCHAR *out, DWORD *n) {
    turn(0); if (kind != 16 || i >= s.plans) return 259; if (*n < 16) return 234; memcpy(out, &s.plan[i].id, 16); *n = 16; return 0;
}
DWORD WINAPI PowerWriteDCValueIndex(HKEY k, const GUID *g, const GUID *sub, const GUID *set, DWORD v) {
    static const struct { DWORD sub, set; } known[7] = {
        {0x54533251, 0xbc5038f7}, {0x54533251, 0xbe337238}, {0x54533251, 0x94d3a615},
        {0x7516b95f, 0x3c0bc021}, {0x7516b95f, 0xaded5e82}, {0x238c9fa8, 0x29f6c1db} };
    turn(0); Plan *p = at(g); if (!p) return 2;
    for (int i = 0; i < 6; i++) if (known[i].sub == sub->Data1 && known[i].set == set->Data1) { p->set[i] = v; p->set[6]++; turn(1); return 0; }
    return 2;
}
BOOL WINAPI EnumDisplaySettingsW(LPCWSTR d, DWORD which, DEVMODEW *m) {
    turn(0); if (d || which != ENUM_CURRENT_SETTINGS || m->dmSize != sizeof *m || m->dmDriverExtra) return 0;
    m->dmDisplayFrequency = s.rate; m->dmPelsWidth = 2560; return 1;
}
LONG WINAPI ChangeDisplaySettingsW(DEVMODEW *m, DWORD how) {
    turn(0); if (m->dmFields != DM_DISPLAYFREQUENCY) return -5;
    DWORD r = m->dmDisplayFrequency; if (r != 60 && r != 300) return -2;
    if (how == CDS_TEST) s.tested++; else if (how == CDS_UPDATEREGISTRY) s.rate = r; else return -4;
    turn(1); return 0;
}
