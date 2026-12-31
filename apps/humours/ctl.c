#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <powrprof.h>
#include <stdint.h>

/* Core Audio master volume (0..100) and mute control via IMMDeviceEnumerator + IAudioEndpointVolume. */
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

/* Night Light warm gamma ramp (warm=1 -> ~3800K warm tint, warm=0 -> neutral 6500K). */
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

/* Power plan helper: 0=Balanced, 1=High Performance, 2=Power Saver. */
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
