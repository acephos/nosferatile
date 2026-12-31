#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static const GUID CLSID_MMDeviceEnumerator_local = {0xbcde0395, 0xe52f, 0x467c, {0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
static const GUID IID_IMMDeviceEnumerator_local = {0xa95664d2, 0x9614, 0x4f35, {0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
static const GUID IID_IAudioSessionManager2_local = {0x77aa99a0, 0x1bd6, 0x484f, {0x8b,0xc7,0x2c,0x65,0x4c,0x9a,0x9b,0x6f}};
static const GUID IID_IAudioSessionControl2_local = {0xbfb7ff88, 0x7239, 0x4fc9, {0x8f,0xa2,0x07,0xc9,0x50,0xbe,0x9c,0x6d}};
static const GUID IID_ISimpleAudioVolume_local = {0x87ce5498, 0x68d6, 0x44e5, {0x92,0x15,0x6d,0xa4,0x7e,0xf8,0x83,0xd8}};

static int eq_proc_no_exe(const WCHAR *exe, const WCHAR *want) {
    if (!exe || !want || !want[0]) return 0;
    size_t elen = wcslen(exe);
    if (elen > 4 && _wcsicmp(exe + elen - 4, L".exe") == 0) elen -= 4;
    size_t wlen = wcslen(want);
    if (elen != wlen) return 0;
    return _wcsnicmp(exe, want, elen) == 0;
}

static uint32_t collect_pids(const WCHAR *proc_name, DWORD *out_pids, uint32_t cap) {
    uint32_t n = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (eq_proc_no_exe(pe.szExeFile, proc_name) && n < cap) {
                out_pids[n++] = pe.th32ProcessID;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return n;
}

static int pid_in(DWORD pid, const DWORD *pids, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) if (pids[i] == pid) return 1;
    return 0;
}

/* Adjusts ONLY audio sessions belonging to `proc_name` (never system master volume!).
   `step_pct` is signed percentage (-100..100). Returns new volume 0..100, or -1 if no matching session. */
int32_t banshee_player_volume(const uint16_t *proc_name, int32_t step_pct) {
    if (!proc_name || !proc_name[0]) return -1;
    DWORD pids[64];
    uint32_t npids = collect_pids((const WCHAR *)proc_name, pids, 64);
    if (npids == 0) return -1;

    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *en = NULL;
    if (FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator_local, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator_local, (void **)&en)) || !en) {
        return -1;
    }
    IMMDeviceCollection *list = NULL;
    int32_t result = -1;
    if (SUCCEEDED(IMMDeviceEnumerator_EnumAudioEndpoints(en, eRender, DEVICE_STATE_ACTIVE, &list)) && list) {
        UINT ndev = 0;
        IMMDeviceCollection_GetCount(list, &ndev);
        for (UINT d = 0; d < ndev; d++) {
            IMMDevice *dev = NULL;
            if (FAILED(IMMDeviceCollection_Item(list, d, &dev)) || !dev) continue;
            IAudioSessionManager2 *mgr = NULL;
            if (SUCCEEDED(IMMDevice_Activate(dev, &IID_IAudioSessionManager2_local, CLSCTX_ALL, NULL, (void **)&mgr)) && mgr) {
                IAudioSessionEnumerator *sen = NULL;
                if (SUCCEEDED(IAudioSessionManager2_GetSessionEnumerator(mgr, &sen)) && sen) {
                    int nses = 0;
                    IAudioSessionEnumerator_GetCount(sen, &nses);
                    for (int i = 0; i < nses; i++) {
                        IAudioSessionControl *ctl = NULL;
                        if (FAILED(IAudioSessionEnumerator_GetSession(sen, i, &ctl)) || !ctl) continue;
                        IAudioSessionControl2 *ctl2 = NULL;
                        if (SUCCEEDED(IAudioSessionControl_QueryInterface(ctl, &IID_IAudioSessionControl2_local, (void **)&ctl2)) && ctl2) {
                            DWORD spid = 0;
                            if (SUCCEEDED(IAudioSessionControl2_GetProcessId(ctl2, &spid)) && pid_in(spid, pids, npids)) {
                                ISimpleAudioVolume *vol = NULL;
                                if (SUCCEEDED(IAudioSessionControl2_QueryInterface(ctl2, &IID_ISimpleAudioVolume_local, (void **)&vol)) && vol) {
                                    float cur = 0.0f;
                                    if (SUCCEEDED(ISimpleAudioVolume_GetMasterVolume(vol, &cur))) {
                                        if (result < 0) {
                                            int32_t pct = (int32_t)(cur * 100.0f + 0.5f) + step_pct;
                                            if (pct < 0) pct = 0;
                                            if (pct > 100) pct = 100;
                                            result = pct;
                                        }
                                        if (step_pct != 0) {
                                            ISimpleAudioVolume_SetMasterVolume(vol, (float)result / 100.0f, NULL);
                                        }
                                    }
                                    ISimpleAudioVolume_Release(vol);
                                }
                            }
                            IAudioSessionControl2_Release(ctl2);
                        }
                        IAudioSessionControl_Release(ctl);
                    }
                    IAudioSessionEnumerator_Release(sen);
                }
                IAudioSessionManager2_Release(mgr);
            }
            IMMDevice_Release(dev);
        }
        IMMDeviceCollection_Release(list);
    }
    IMMDeviceEnumerator_Release(en);
    return result;
}

typedef struct {
    DWORD *pids;
    uint32_t n;
    HWND found;
} FocusCtx;

static BOOL CALLBACK enum_focus_proc(HWND h, LPARAM lp) {
    FocusCtx *ctx = (FocusCtx *)lp;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (!pid_in(pid, ctx->pids, ctx->n)) return TRUE;
    if (!IsWindowVisible(h) || GetWindowTextLengthW(h) == 0 || GetWindow(h, GW_OWNER) != NULL) return TRUE;
    ctx->found = h;
    return FALSE;
}

/* Brings the first visible top-level window of `proc_name` to the foreground (matches `bars.rs::focus`). */
uint32_t banshee_focus_process(const uint16_t *proc_name) {
    if (!proc_name || !proc_name[0]) return 0;
    DWORD pids[64];
    uint32_t n = collect_pids((const WCHAR *)proc_name, pids, 64);
    if (n == 0) return 0;
    FocusCtx ctx = { pids, n, NULL };
    EnumWindows(enum_focus_proc, (LPARAM)&ctx);
    if (ctx.found) {
        if (IsIconic(ctx.found)) ShowWindow(ctx.found, SW_RESTORE);
        SetForegroundWindow(ctx.found);
        return 1;
    }
    return 0;
}
