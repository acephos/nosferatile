#define _CRT_SECURE_NO_WARNINGS
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <iphlpapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <powrprof.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ============================================================================
   1. SOUND: Core Audio master volume, mute, and active endpoint enumeration
   ============================================================================ */

static IAudioEndpointVolume *open_endpoint_vol(void) {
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

int32_t hum_get_volume(int32_t *out_muted) {
    if (out_muted) *out_muted = 0;
    IAudioEndpointVolume *v = open_endpoint_vol();
    if (!v) return -1;
    float lvl = 0.0f;
    BOOL m = FALSE;
    IAudioEndpointVolume_GetMasterVolumeLevelScalar(v, &lvl);
    IAudioEndpointVolume_GetMute(v, &m);
    IAudioEndpointVolume_Release(v);
    if (out_muted) *out_muted = m ? 1 : 0;
    int32_t pct = (int32_t)(lvl * 100.0f + 0.5f);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return pct;
}

int32_t hum_set_volume(int32_t pct, int32_t muted) {
    IAudioEndpointVolume *v = open_endpoint_vol();
    if (!v) return 0;
    if (pct >= 0) {
        if (pct > 100) pct = 100;
        IAudioEndpointVolume_SetMasterVolumeLevelScalar(v, (float)pct / 100.0f, NULL);
    }
    if (muted >= 0) {
        IAudioEndpointVolume_SetMute(v, muted ? TRUE : FALSE, NULL);
    }
    IAudioEndpointVolume_Release(v);
    return 1;
}

/* Lists active audio output & input endpoints as "Output|Input\tFriendlyName\n". */
int32_t hum_enum_audio(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 64) return 0;
    static const GUID CLSID_MMDevEnum = {0xbcde0395, 0xe52f, 0x467c, {0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
    static const GUID IID_IMMDevEnum  = {0xa95664d2, 0x9614, 0x4f35, {0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
    static const PROPERTYKEY PK_FRIENDLY = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}}, 14};
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IMMDeviceEnumerator *en = NULL;
    if (FAILED(CoCreateInstance(&CLSID_MMDevEnum, NULL, CLSCTX_ALL, &IID_IMMDevEnum, (void **)&en)) || !en) return 0;
    int32_t pos = 0;
    for (int flow = 0; flow < 2; flow++) {
        IMMDeviceCollection *col = NULL;
        if (FAILED(IMMDeviceEnumerator_EnumAudioEndpoints(en, flow == 0 ? eRender : eCapture, DEVICE_STATE_ACTIVE, &col)) || !col) continue;
        UINT cnt = 0;
        IMMDeviceCollection_GetCount(col, &cnt);
        for (UINT i = 0; i < cnt && i < 12; i++) {
            IMMDevice *dev = NULL;
            if (FAILED(IMMDeviceCollection_Item(col, i, &dev)) || !dev) continue;
            IPropertyStore *ps = NULL;
            if (SUCCEEDED(IMMDevice_OpenPropertyStore(dev, STGM_READ, &ps)) && ps) {
                PROPVARIANT pv;
                PropVariantInit(&pv);
                if (SUCCEEDED(IPropertyStore_GetValue(ps, &PK_FRIENDLY, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal) {
                    wchar_t line[256];
                    int rn = swprintf(line, 256, L"%ls\t%ls\n", flow == 0 ? L"Output" : L"Input", pv.pwszVal);
                    if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, line, (size_t)rn * sizeof(wchar_t)); pos += rn; }
                }
                PropVariantClear(&pv);
                IPropertyStore_Release(ps);
            }
            IMMDevice_Release(dev);
        }
        IMMDeviceCollection_Release(col);
    }
    IMMDeviceEnumerator_Release(en);
    out_w[pos] = 0;
    return pos;
}

/* ============================================================================
   2. DISPLAY: Night Light gamma ramp + safe ChangeDisplaySettingsExW wrapper
   ============================================================================ */

int32_t hum_set_nightlight(int32_t warm) {
    HDC dc = GetDC(NULL);
    if (!dc) return 0;
    WORD ramp[3][256];
    for (int i = 0; i < 256; i++) {
        uint32_t base = (uint32_t)i * 257u;
        if (warm) {
            ramp[0][i] = (WORD)base;
            ramp[1][i] = (WORD)((base * 212u) / 256u);
            ramp[2][i] = (WORD)((base * 148u) / 256u);
        } else {
            ramp[0][i] = (WORD)base;
            ramp[1][i] = (WORD)base;
            ramp[2][i] = (WORD)base;
        }
    }
    BOOL ok = SetDeviceGammaRamp(dc, ramp);
    ReleaseDC(NULL, dc);
    return ok ? 1 : 0;
}

/* Lists up to 10 distinct available modes for primary display, sorted highest resolution & Hz first: "WxH @ Hz\n" */
int32_t hum_enum_disp_modes(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 64) return 0;
    DEVMODEW dm;
    uint32_t seen_w[128], seen_h[128], seen_hz[128];
    int scnt = 0;
    for (DWORD i = 0; i < 1024 && scnt < 128; i++) {
        memset(&dm, 0, sizeof(dm));
        dm.dmSize = sizeof(dm);
        if (!EnumDisplaySettingsW(NULL, i, &dm)) break;
        if (dm.dmBitsPerPel < 32 || dm.dmPelsWidth < 800) continue;
        int dup = 0;
        for (int k = 0; k < scnt; k++) {
            if (seen_w[k] == dm.dmPelsWidth && seen_h[k] == dm.dmPelsHeight && seen_hz[k] == dm.dmDisplayFrequency) { dup = 1; break; }
        }
        if (dup) continue;
        seen_w[scnt] = dm.dmPelsWidth; seen_h[scnt] = dm.dmPelsHeight; seen_hz[scnt] = dm.dmDisplayFrequency;
        scnt++;
    }
    for (int a = 0; a < scnt; a++) {
        for (int b = a + 1; b < scnt; b++) {
            uint64_t pa = (uint64_t)seen_w[a] * (uint64_t)seen_h[a];
            uint64_t pb = (uint64_t)seen_w[b] * (uint64_t)seen_h[b];
            if (pb > pa || (pb == pa && seen_hz[b] > seen_hz[a])) {
                uint32_t tw = seen_w[a]; seen_w[a] = seen_w[b]; seen_w[b] = tw;
                uint32_t th = seen_h[a]; seen_h[a] = seen_h[b]; seen_h[b] = th;
                uint32_t tz = seen_hz[a]; seen_hz[a] = seen_hz[b]; seen_hz[b] = tz;
            }
        }
    }
    int32_t pos = 0;
    int limit = scnt < 10 ? scnt : 10;
    for (int k = 0; k < limit; k++) {
        wchar_t line[64];
        int rn = swprintf(line, 64, L"%ux%u @ %u Hz\n", seen_w[k], seen_h[k], seen_hz[k]);
        if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, line, (size_t)rn * sizeof(wchar_t)); pos += rn; }
    }
    out_w[pos] = 0;
    return pos;
}

int32_t hum_current_disp_mode(uint32_t *out_w, uint32_t *out_h, uint32_t *out_hz) {
    DEVMODEW dm;
    memset(&dm, 0, sizeof(dm));
    dm.dmSize = sizeof(dm);
    if (!EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &dm)) return 0;
    if (out_w) *out_w = dm.dmPelsWidth;
    if (out_h) *out_h = dm.dmPelsHeight;
    if (out_hz) *out_hz = dm.dmDisplayFrequency;
    return 1;
}

int32_t hum_apply_disp_mode(uint32_t w, uint32_t h, uint32_t hz) {
    if (w < 640 || h < 480) return 0;
    DEVMODEW dm;
    memset(&dm, 0, sizeof(dm));
    dm.dmSize = sizeof(dm);
    dm.dmPelsWidth = w;
    dm.dmPelsHeight = h;
    dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
    if (hz >= 24 && hz <= 600) { dm.dmDisplayFrequency = hz; dm.dmFields |= DM_DISPLAYFREQUENCY; }
    return ChangeDisplaySettingsExW(NULL, &dm, NULL, CDS_UPDATEREGISTRY, NULL) == DISP_CHANGE_SUCCESSFUL ? 1 : 0;
}

/* ============================================================================
   3. POWER: Active plan get/set
   ============================================================================ */

static const GUID GUID_BALANCED = {0x381b4222, 0xf694, 0x41f0, {0x96,0x85,0xff,0x5b,0xb2,0x60,0xdf,0x2e}};
static const GUID GUID_HIGHPERF = {0x8c5e7fda, 0xe8bf, 0x4a96, {0x9a,0x85,0xa6,0xe2,0x3a,0x8c,0x63,0x5c}};
static const GUID GUID_SAVER    = {0xa1841308, 0x3541, 0x4fab, {0xbc,0x81,0xf7,0x15,0x56,0xf2,0x0b,0x4a}};

int32_t hum_get_power_plan(void) {
    GUID *active = NULL;
    if (PowerGetActiveScheme(NULL, &active) != ERROR_SUCCESS || !active) return 0;
    int32_t res = 0;
    if (IsEqualGUID(active, &GUID_HIGHPERF)) res = 1;
    else if (IsEqualGUID(active, &GUID_SAVER)) res = 2;
    LocalFree(active);
    return res;
}

int32_t hum_set_power_plan(int32_t plan) {
    const GUID *g = (plan == 1) ? &GUID_HIGHPERF : (plan == 2 ? &GUID_SAVER : &GUID_BALANCED);
    return PowerSetActiveScheme(NULL, g) == ERROR_SUCCESS ? 1 : 0;
}

/* ============================================================================
   4. NETWORK: Real IPv4 / DNS / Adapter details via GetAdaptersAddresses
   ============================================================================ */

int32_t hum_read_adapters(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 128) return 0;
    ULONG sz = 32768;
    PIP_ADAPTER_ADDRESSES buf = (PIP_ADAPTER_ADDRESSES)HeapAlloc(GetProcessHeap(), 0, sz);
    if (!buf) return 0;
    if (GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_PREFIX, NULL, buf, &sz) != ERROR_SUCCESS) {
        HeapFree(GetProcessHeap(), 0, buf);
        return 0;
    }
    int32_t pos = 0;
    for (PIP_ADAPTER_ADDRESSES a = buf; a; a = a->Next) {
        if (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        wchar_t ip[64] = L"-";
        if (a->FirstUnicastAddress && a->FirstUnicastAddress->Address.lpSockaddr) {
            SOCKADDR_IN *sin = (SOCKADDR_IN *)a->FirstUnicastAddress->Address.lpSockaddr;
            uint8_t *b = (uint8_t *)&sin->sin_addr;
            swprintf(ip, 64, L"%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
        }
        wchar_t dns[64] = L"-";
        if (a->FirstDnsServerAddress && a->FirstDnsServerAddress->Address.lpSockaddr && a->FirstDnsServerAddress->Address.lpSockaddr->sa_family == AF_INET) {
            SOCKADDR_IN *sin = (SOCKADDR_IN *)a->FirstDnsServerAddress->Address.lpSockaddr;
            uint8_t *b = (uint8_t *)&sin->sin_addr;
            swprintf(dns, 64, L"%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
        }
        const wchar_t *st = (a->OperStatus == IfOperStatusUp) ? L"Connected" : L"Disconnected";
        unsigned long long mbps = (a->OperStatus == IfOperStatusUp && a->TransmitLinkSpeed < 0x0001000000000000ULL)
            ? (a->TransmitLinkSpeed / 1000000ULL) : 0ULL;
        wchar_t row[384];
        int rn = swprintf(row, 384, L"%ls\t%ls  |  IP %ls  |  DNS %ls  |  %llu Mbps\n",
                          a->FriendlyName ? a->FriendlyName : L"Adapter", st, ip, dns, mbps);
        if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, row, (size_t)rn * sizeof(wchar_t)); pos += rn; }
    }
    HeapFree(GetProcessHeap(), 0, buf);
    out_w[pos] = 0;
    return pos;
}

/* ============================================================================
   5. WI-FI (wlanapi.dll dynamically loaded; NEVER reads or exposes passwords!)
   ============================================================================ */

typedef struct { GUID guid; wchar_t desc[256]; uint32_t state; } HumWlanIf;
typedef struct { uint32_t count; uint32_t idx; HumWlanIf item[1]; } HumWlanIfList;
typedef struct { uint32_t len; uint8_t ssid[32]; } HumSsid;
typedef struct {
    wchar_t profile[256];
    HumSsid ssid;
    uint32_t bss_type;
    uint32_t num_bss;
    BOOL connectable;
    uint32_t not_conn_reason;
    uint32_t num_phy;
    uint32_t phy[8];
    BOOL more_phy;
    uint32_t signal_quality;
    BOOL sec_enabled;
    uint32_t auth_alg;
    uint32_t cipher_alg;
    uint32_t flags;
    uint32_t reserved;
} HumWlanNet;
typedef struct { uint32_t count; uint32_t idx; HumWlanNet net[1]; } HumWlanNetList;

typedef DWORD (WINAPI *pfn_WlanOpenHandle)(DWORD, PVOID, PDWORD, PHANDLE);
typedef DWORD (WINAPI *pfn_WlanCloseHandle)(HANDLE, PVOID);
typedef DWORD (WINAPI *pfn_WlanEnumInterfaces)(HANDLE, PVOID, void **);
typedef DWORD (WINAPI *pfn_WlanGetAvailableNetworkList)(HANDLE, const GUID *, DWORD, PVOID, void **);
typedef VOID  (WINAPI *pfn_WlanFreeMemory)(PVOID);

/* Enumerates Wi-Fi adapters and visible SSIDs (signal % and security flag only; ZERO password access). */
int32_t hum_read_wifi(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 128) return 0;
    HMODULE wl = LoadLibraryExW(L"wlanapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!wl) return 0;
    pfn_WlanOpenHandle fn_open = (pfn_WlanOpenHandle)GetProcAddress(wl, "WlanOpenHandle");
    pfn_WlanCloseHandle fn_close = (pfn_WlanCloseHandle)GetProcAddress(wl, "WlanCloseHandle");
    pfn_WlanEnumInterfaces fn_enum = (pfn_WlanEnumInterfaces)GetProcAddress(wl, "WlanEnumInterfaces");
    pfn_WlanGetAvailableNetworkList fn_nets = (pfn_WlanGetAvailableNetworkList)GetProcAddress(wl, "WlanGetAvailableNetworkList");
    pfn_WlanFreeMemory fn_free = (pfn_WlanFreeMemory)GetProcAddress(wl, "WlanFreeMemory");
    if (!fn_open || !fn_close || !fn_enum || !fn_nets || !fn_free) { FreeLibrary(wl); return 0; }

    DWORD ver = 0; HANDLE h = NULL;
    int32_t pos = 0;
    if (fn_open(2, NULL, &ver, &h) == ERROR_SUCCESS && h) {
        HumWlanIfList *ifs = NULL;
        if (fn_enum(h, NULL, (void **)&ifs) == ERROR_SUCCESS && ifs) {
            for (uint32_t i = 0; i < ifs->count && i < 4; i++) {
                const wchar_t *st = (ifs->item[i].state == 1) ? L"Connected" : L"Disconnected";
                wchar_t row[320];
                int rn = swprintf(row, 320, L"%ls\t%ls\n", ifs->item[i].desc, st);
                if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, row, (size_t)rn * sizeof(wchar_t)); pos += rn; }

                HumWlanNetList *nl = NULL;
                if (fn_nets(h, &ifs->item[i].guid, 0, NULL, (void **)&nl) == ERROR_SUCCESS && nl) {
                    for (uint32_t k = 0; k < nl->count && k < 12; k++) {
                        if (nl->net[k].ssid.len == 0 || nl->net[k].ssid.len > 32) continue;
                        wchar_t sname[40];
                        for (uint32_t c = 0; c < nl->net[k].ssid.len; c++) sname[c] = (wchar_t)nl->net[k].ssid.ssid[c];
                        sname[nl->net[k].ssid.len] = 0;
                        const wchar_t *sec = nl->net[k].sec_enabled ? L"Secured" : L"Open";
                        const wchar_t *conn = (nl->net[k].flags & 1) ? L" (Connected)" : L"";
                        rn = swprintf(row, 320, L"Wi-Fi: %ls\t%u%%  |  %ls%ls\n", sname, nl->net[k].signal_quality, sec, conn);
                        if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, row, (size_t)rn * sizeof(wchar_t)); pos += rn; }
                    }
                    fn_free(nl);
                }
            }
            fn_free(ifs);
        }
        fn_close(h, NULL);
    }
    FreeLibrary(wl);
    out_w[pos] = 0;
    return pos;
}

typedef struct {
    uint32_t mode;
    const wchar_t *profile;
    void *ssid;
    void *bssid;
    uint32_t bss_type;
    uint32_t flags;
} HumWlanConn;
typedef DWORD (WINAPI *pfn_WlanConnect)(HANDLE, const GUID *, const HumWlanConn *, PVOID);
typedef DWORD (WINAPI *pfn_WlanDisconnect)(HANDLE, const GUID *, PVOID);

/* Connects to a saved profile name or disconnects active WLAN interface (ZERO password access). */
int32_t hum_wifi_toggle(const uint16_t *profile, int32_t disconnect) {
    HMODULE wl = LoadLibraryExW(L"wlanapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!wl) return 0;
    pfn_WlanOpenHandle fn_open = (pfn_WlanOpenHandle)GetProcAddress(wl, "WlanOpenHandle");
    pfn_WlanCloseHandle fn_close = (pfn_WlanCloseHandle)GetProcAddress(wl, "WlanCloseHandle");
    pfn_WlanEnumInterfaces fn_enum = (pfn_WlanEnumInterfaces)GetProcAddress(wl, "WlanEnumInterfaces");
    pfn_WlanFreeMemory fn_free = (pfn_WlanFreeMemory)GetProcAddress(wl, "WlanFreeMemory");
    pfn_WlanConnect fn_conn = (pfn_WlanConnect)GetProcAddress(wl, "WlanConnect");
    pfn_WlanDisconnect fn_disc = (pfn_WlanDisconnect)GetProcAddress(wl, "WlanDisconnect");
    int32_t ok = 0;
    if (fn_open && fn_close && fn_enum && fn_free) {
        DWORD ver = 0; HANDLE h = NULL;
        if (fn_open(2, NULL, &ver, &h) == ERROR_SUCCESS && h) {
            HumWlanIfList *ifs = NULL;
            if (fn_enum(h, NULL, (void **)&ifs) == ERROR_SUCCESS && ifs && ifs->count > 0) {
                if (disconnect && fn_disc) {
                    ok = fn_disc(h, &ifs->item[0].guid, NULL) == ERROR_SUCCESS ? 1 : 0;
                } else if (!disconnect && fn_conn && profile && profile[0]) {
                    HumWlanConn cp;
                    memset(&cp, 0, sizeof(cp));
                    cp.mode = 0;
                    cp.profile = (const wchar_t *)profile;
                    cp.bss_type = 1;
                    ok = fn_conn(h, &ifs->item[0].guid, &cp, NULL) == ERROR_SUCCESS ? 1 : 0;
                }
                fn_free(ifs);
            }
            fn_close(h, NULL);
        }
    }
    FreeLibrary(wl);
    return ok;
}

/* ============================================================================
   6. BLUETOOTH (BluetoothAPIs.dll dynamically loaded: radio + paired devices)
   ============================================================================ */

typedef struct { DWORD dwSize; } HumBtRadioParams;
typedef struct {
    DWORD dwSize;
    BOOL fReturnAuthenticated;
    BOOL fReturnRemembered;
    BOOL fReturnUnknown;
    BOOL fReturnConnected;
    BOOL fIssueInquiry;
    UCHAR cTimeoutMultiplier;
    HANDLE hRadio;
} HumBtDevSearch;
typedef struct {
    DWORD dwSize;
    uint64_t Address;
    ULONG ulClassofDevice;
    BOOL fConnected;
    BOOL fRemembered;
    BOOL fAuthenticated;
    SYSTEMTIME stLastSeen;
    SYSTEMTIME stLastUsed;
    wchar_t szName[248];
} HumBtDevInfo;

typedef HANDLE (WINAPI *pfn_BtFindFirstRadio)(const HumBtRadioParams *, HANDLE *);
typedef BOOL   (WINAPI *pfn_BtFindRadioClose)(HANDLE);
typedef HANDLE (WINAPI *pfn_BtFindFirstDev)(const HumBtDevSearch *, HumBtDevInfo *);
typedef BOOL   (WINAPI *pfn_BtFindNextDev)(HANDLE, HumBtDevInfo *);
typedef BOOL   (WINAPI *pfn_BtFindDevClose)(HANDLE);

int32_t hum_read_bluetooth(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 128) return 0;
    HMODULE bt = LoadLibraryExW(L"BluetoothAPIs.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!bt) return 0;
    pfn_BtFindFirstRadio fn_fr = (pfn_BtFindFirstRadio)GetProcAddress(bt, "BluetoothFindFirstRadio");
    pfn_BtFindRadioClose fn_frc = (pfn_BtFindRadioClose)GetProcAddress(bt, "BluetoothFindRadioClose");
    pfn_BtFindFirstDev fn_fd = (pfn_BtFindFirstDev)GetProcAddress(bt, "BluetoothFindFirstDevice");
    pfn_BtFindNextDev fn_nd = (pfn_BtFindNextDev)GetProcAddress(bt, "BluetoothFindNextDevice");
    pfn_BtFindDevClose fn_fdc = (pfn_BtFindDevClose)GetProcAddress(bt, "BluetoothFindDeviceClose");
    if (!fn_fr || !fn_frc || !fn_fd || !fn_nd || !fn_fdc) { FreeLibrary(bt); return 0; }

    int32_t pos = 0;
    HumBtRadioParams rp = { sizeof(rp) };
    HANDLE radio = NULL;
    HANDLE rf = fn_fr(&rp, &radio);
    wchar_t row[320];
    if (rf) {
        int rn = swprintf(row, 320, L"Bluetooth Radio\tActive\n");
        if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, row, (size_t)rn * sizeof(wchar_t)); pos += rn; }
        HumBtDevSearch ds;
        memset(&ds, 0, sizeof(ds));
        ds.dwSize = sizeof(ds);
        ds.fReturnAuthenticated = TRUE;
        ds.fReturnRemembered = TRUE;
        ds.fReturnConnected = TRUE;
        ds.hRadio = radio;
        HumBtDevInfo di;
        memset(&di, 0, sizeof(di));
        di.dwSize = sizeof(di);
        HANDLE df = fn_fd(&ds, &di);
        int cnt = 0;
        if (df) {
            do {
                const wchar_t *st = di.fConnected ? L"Connected" : L"Paired";
                rn = swprintf(row, 320, L"%ls\t%ls\n", di.szName[0] ? di.szName : L"Bluetooth Device", st);
                if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, row, (size_t)rn * sizeof(wchar_t)); pos += rn; }
                cnt++;
                memset(&di, 0, sizeof(di));
                di.dwSize = sizeof(di);
            } while (cnt < 20 && fn_nd(df, &di));
            fn_fdc(df);
        }
        if (radio) CloseHandle(radio);
        fn_frc(rf);
    }
    FreeLibrary(bt);
    out_w[pos] = 0;
    return pos;
}

/* ============================================================================
   7. WALLPAPER & REGISTRY DWORD HELPER
   ============================================================================ */

int32_t hum_get_wallpaper(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 32) return 0;
    out_w[0] = 0;
    if (!SystemParametersInfoW(SPI_GETDESKWALLPAPER, (UINT)cap_w, out_w, 0)) return 0;
    return (int32_t)wcslen((const wchar_t *)out_w);
}

int32_t hum_reg_dword(uint32_t is_hkcu, const uint16_t *sub, const uint16_t *val, int32_t fallback) {
    HKEY k = NULL;
    if (RegOpenKeyExW(is_hkcu ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE, (const wchar_t *)sub, 0, KEY_READ, &k) != ERROR_SUCCESS) {
        return fallback;
    }
    DWORD d = 0, cb = sizeof(d), ty = 0;
    LONG r = RegQueryValueExW(k, (const wchar_t *)val, NULL, &ty, (LPBYTE)&d, &cb);
    RegCloseKey(k);
    return (r == ERROR_SUCCESS && ty == REG_DWORD) ? (int32_t)d : fallback;
}

int32_t hum_set_proxy(int32_t enable) {
    DWORD val = enable ? 1u : 0u;
    LONG r = RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings",
        L"ProxyEnable", REG_DWORD, &val, sizeof(val));
    if (r == ERROR_SUCCESS) {
        SendNotifyMessageW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"Internet Settings");
        return 1;
    }
    return 0;
}

int32_t hum_pick_wallpaper(uint64_t owner) {
    wchar_t file[MAX_PATH * 2];
    file[0] = 0;
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = (HWND)(uintptr_t)owner;
    ofn.lpstrFilter = L"Images (*.jpg;*.jpeg;*.png;*.bmp)\0*.jpg;*.jpeg;*.png;*.bmp\0All Files\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return 0;
    return SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, file, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE) ? 1 : 0;
}

int32_t hum_launch_cmd(const uint16_t *cmd) {
    if (!cmd || !cmd[0]) return 0;
    wchar_t buf[1024];
    int n = 0;
    while (cmd[n] && n < 1022) { buf[n] = (wchar_t)cmd[n]; n++; }
    buf[n] = 0;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si)); memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    if (CreateProcessW(NULL, buf, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return 1;
    }
    if (GetLastError() == ERROR_ELEVATION_REQUIRED) {
        SHELLEXECUTEINFOW sei;
        memset(&sei, 0, sizeof(sei));
        sei.cbSize = sizeof(sei);
        sei.lpVerb = L"runas";
        sei.lpFile = buf;
        sei.nShow = SW_SHOWNORMAL;
        return ShellExecuteExW(&sei) ? 1 : 0;
    }
    return 0;
}

static int hum_diadem_ini(wchar_t *out, DWORD cap) {
    wchar_t ad[MAX_PATH] = {0};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", ad, MAX_PATH);
    if (n == 0 || n >= MAX_PATH - 32 || cap < MAX_PATH) return 0;
    wchar_t dir[MAX_PATH];
    wsprintfW(dir, L"%ls\\WinRust", ad);
    CreateDirectoryW(dir, NULL);
    wsprintfW(out, L"%ls\\diadem.ini", dir);
    return 1;
}

int32_t hum_get_diadem_edge(void) {
    wchar_t p[MAX_PATH];
    if (!hum_diadem_ini(p, MAX_PATH)) return 0;
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    char buf[128] = {0};
    DWORD got = 0;
    ReadFile(h, buf, sizeof(buf) - 1, &got, NULL);
    CloseHandle(h);
    for (DWORD i = 0; i + 6 <= got; i++) {
        if ((buf[i]=='b'||buf[i]=='B') && (buf[i+1]=='o'||buf[i+1]=='O') && (buf[i+2]=='t'||buf[i+2]=='T') &&
            (buf[i+3]=='t'||buf[i+3]=='T') && (buf[i+4]=='o'||buf[i+4]=='O') && (buf[i+5]=='m'||buf[i+5]=='M')) return 1;
    }
    return 0;
}

int32_t hum_set_diadem_edge(int32_t bottom) {
    wchar_t p[MAX_PATH];
    if (!hum_diadem_ini(p, MAX_PATH)) return 0;
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    const char *s = bottom ? "edge=bottom\r\n" : "edge=top\r\n";
    DWORD w = 0;
    WriteFile(h, s, (DWORD)lstrlenA(s), &w, NULL);
    CloseHandle(h);
    UINT msg = RegisterWindowMessageW(L"WinRustStyleChanged");
    if (msg) SendNotifyMessageW(HWND_BROADCAST, msg, 0, 0);
    return 1;
}

int32_t hum_toggle_theme(void) {
    const wchar_t *sub = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    int32_t cur = hum_reg_dword(1, (const uint16_t *)sub, (const uint16_t *)L"AppsUseLightTheme", 0);
    DWORD next = cur ? 0u : 1u;
    RegSetKeyValueW(HKEY_CURRENT_USER, sub, L"AppsUseLightTheme", REG_DWORD, &next, sizeof(next));
    RegSetKeyValueW(HKEY_CURRENT_USER, sub, L"SystemUsesLightTheme", REG_DWORD, &next, sizeof(next));
    SendNotifyMessageW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet");
    UINT msg = RegisterWindowMessageW(L"WinRustStyleChanged");
    if (msg) SendNotifyMessageW(HWND_BROADCAST, msg, 0, 0);
    return (int32_t)next;
}

static void hum_run_hidden(const wchar_t *cmd) {
    wchar_t buf[512];
    int n = 0; while (cmd[n] && n < 510) { buf[n] = cmd[n]; n++; } buf[n] = 0;
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si)); memset(&pi, 0, sizeof(pi)); si.cb = sizeof(si);
    if (CreateProcessW(NULL, buf, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
}

int32_t hum_flush_dns(void) {
    HMODULE dns = LoadLibraryExW(L"dnsapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dns) return 0;
    typedef BOOL (WINAPI *PFN_Flush)(void);
    PFN_Flush fn = (PFN_Flush)GetProcAddress(dns, "DnsFlushResolverCache");
    int32_t ok = (fn && fn()) ? 1 : 0;
    FreeLibrary(dns);
    return ok;
}

int32_t hum_wifi_scan(void) {
    HMODULE wl = LoadLibraryExW(L"wlanapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!wl) return 0;
    typedef DWORD (WINAPI *PFN_Open)(DWORD, PVOID, PDWORD, PHANDLE);
    typedef DWORD (WINAPI *PFN_Close)(HANDLE, PVOID);
    typedef DWORD (WINAPI *PFN_Enum)(HANDLE, PVOID, PVOID *);
    typedef VOID  (WINAPI *PFN_Free)(PVOID);
    typedef DWORD (WINAPI *PFN_Scan)(HANDLE, const GUID *, PVOID, PVOID, PVOID);
    PFN_Open  pOpen  = (PFN_Open)GetProcAddress(wl, "WlanOpenHandle");
    PFN_Close pClose = (PFN_Close)GetProcAddress(wl, "WlanCloseHandle");
    PFN_Enum  pEnum  = (PFN_Enum)GetProcAddress(wl, "WlanEnumInterfaces");
    PFN_Free  pFree  = (PFN_Free)GetProcAddress(wl, "WlanFreeMemory");
    PFN_Scan  pScan  = (PFN_Scan)GetProcAddress(wl, "WlanScan");
    int32_t ok = 0;
    DWORD nv = 0; HANDLE h = NULL;
    if (pOpen && pClose && pEnum && pFree && pScan && pOpen(2, NULL, &nv, &h) == 0 && h) {
        typedef struct { GUID g; WCHAR desc[256]; DWORD st; } IInfo;
        typedef struct { DWORD n; DWORD idx; IInfo info[1]; } IList;
        IList *list = NULL;
        if (pEnum(h, NULL, (PVOID *)&list) == 0 && list) {
            for (DWORD i = 0; i < list->n; i++) {
                if (pScan(h, &list->info[i].g, NULL, NULL, NULL) == 0) ok = 1;
            }
            pFree(list);
        }
        pClose(h, NULL);
    }
    FreeLibrary(wl);
    return ok;
}

int32_t hum_bt_toggle_discoverable(void) {
    HMODULE bt = LoadLibraryExW(L"BluetoothApis.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!bt) return 0;
    typedef struct { DWORD dwSize; } BFRP;
    typedef HANDLE (WINAPI *PFN_FindFirst)(const BFRP *, HANDLE *);
    typedef BOOL   (WINAPI *PFN_FindClose)(HANDLE);
    typedef BOOL   (WINAPI *PFN_IsDisc)(HANDLE);
    typedef BOOL   (WINAPI *PFN_EnDisc)(HANDLE, BOOL);
    PFN_FindFirst pFirst = (PFN_FindFirst)GetProcAddress(bt, "BluetoothFindFirstRadio");
    PFN_FindClose pClose = (PFN_FindClose)GetProcAddress(bt, "BluetoothFindRadioClose");
    PFN_IsDisc    pIs    = (PFN_IsDisc)GetProcAddress(bt, "BluetoothIsDiscoverable");
    PFN_EnDisc    pEn    = (PFN_EnDisc)GetProcAddress(bt, "BluetoothEnableDiscovery");
    int32_t res = -1;
    if (pFirst && pClose && pIs && pEn) {
        BFRP param = { sizeof(BFRP) };
        HANDLE radio = NULL;
        HANDLE hf = pFirst(&param, &radio);
        if (hf && radio) {
            BOOL cur = pIs(radio);
            if (pEn(radio, !cur)) res = cur ? 0 : 1;
            CloseHandle(radio);
            pClose(hf);
        }
    }
    FreeLibrary(bt);
    return res;
}

static int32_t g_mon_to_idx = 1; /* 5, 15, 30, 0(Never) */
static int32_t g_slp_to_idx = 1; /* 15, 30, 60, 0(Never) */

int32_t hum_power_timeout_cycle(int32_t is_sleep) {
    static const int32_t mon_vals[4] = { 5, 15, 30, 0 };
    static const int32_t slp_vals[4] = { 15, 30, 60, 0 };
    int32_t mins = 0;
    if (!is_sleep) {
        g_mon_to_idx = (g_mon_to_idx + 1) & 3;
        mins = mon_vals[g_mon_to_idx];
        wchar_t cmd[128]; wsprintfW(cmd, L"powercfg.exe /change monitor-timeout-ac %d", mins);
        hum_run_hidden(cmd);
    } else {
        g_slp_to_idx = (g_slp_to_idx + 1) & 3;
        mins = slp_vals[g_slp_to_idx];
        wchar_t cmd[128]; wsprintfW(cmd, L"powercfg.exe /change standby-timeout-ac %d", mins);
        hum_run_hidden(cmd);
    }
    return mins;
}

int32_t hum_defender_scan(void) {
    wchar_t pf[MAX_PATH] = {0};
    if (GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH) == 0) return 0;
    wchar_t cmd[MAX_PATH * 2];
    wsprintfW(cmd, L"\"%ls\\Windows Defender\\MpCmdRun.exe\" -Scan -ScanType 1", pf);
    hum_run_hidden(cmd);
    return 1;
}

int32_t hum_update_check(void) {
    hum_run_hidden(L"C:\\Windows\\System32\\UsoClient.exe StartInteractiveScan");
    return 1;
}

int32_t hum_toggle_corners(void) {
    wchar_t pd[MAX_PATH] = {0};
    if (GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH) == 0) return 0;
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    wsprintfW(dir, L"%ls\\WinRust", pd);
    CreateDirectoryW(dir, NULL);
    wsprintfW(path, L"%ls\\corners.txt", dir);
    int is_sq = 0;
    HANDLE hr = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hr != INVALID_HANDLE_VALUE) {
        char buf[32] = {0}; DWORD got = 0;
        ReadFile(hr, buf, sizeof(buf) - 1, &got, NULL);
        CloseHandle(hr);
        if (buf[0] == 's' || buf[0] == 'S') is_sq = 1;
    }
    HANDLE hw = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hw == INVALID_HANDLE_VALUE) return 0;
    const char *next = is_sq ? "round\r\n" : "square\r\n";
    DWORD w = 0; WriteFile(hw, next, (DWORD)lstrlenA(next), &w, NULL);
    CloseHandle(hw);
    UINT msg = RegisterWindowMessageW(L"WinRustStyleChanged");
    if (msg) SendNotifyMessageW(HWND_BROADCAST, msg, 0, 0);
    return is_sq ? 0 : 1;
}
