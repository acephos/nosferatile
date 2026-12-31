#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dxgi.h>
#include <stdint.h>

typedef HRESULT (WINAPI *PFN_CreateDXGIFactory1)(REFIID, void **);

uint32_t hg_dxgi_name(uint32_t luid_lo, int32_t luid_hi, uint16_t *out_w, uint32_t cap_chars, uint64_t *out_vram) {
    if (!out_w || cap_chars == 0) return 0;
    if (out_vram) *out_vram = 0;
    HMODULE mod = LoadLibraryW(L"dxgi.dll");
    if (!mod) return 0;
    PFN_CreateDXGIFactory1 pCreate = (PFN_CreateDXGIFactory1)GetProcAddress(mod, "CreateDXGIFactory1");
    if (!pCreate) return 0;
    static const GUID IID_IDXGIFactory1_local = {0x770aae78, 0xf26f, 0x4dba, {0xa8,0x29,0x25,0x3c,0x83,0xd1,0xb3,0x87}};
    IDXGIFactory1 *fac = NULL;
    if (FAILED(pCreate(&IID_IDXGIFactory1_local, (void **)&fac)) || !fac) return 0;
    uint32_t written = 0;
    for (UINT i = 0; i < 16; i++) {
        IDXGIAdapter1 *ad = NULL;
        if (FAILED(IDXGIFactory1_EnumAdapters1(fac, i, &ad)) || !ad) break;
        DXGI_ADAPTER_DESC1 desc;
        if (SUCCEEDED(IDXGIAdapter1_GetDesc1(ad, &desc))) {
            if ((uint32_t)desc.AdapterLuid.LowPart == luid_lo && (int32_t)desc.AdapterLuid.HighPart == luid_hi) {
                uint32_t n = 0;
                while (n + 1 < cap_chars && desc.Description[n]) {
                    out_w[n] = (uint16_t)desc.Description[n];
                    n++;
                }
                out_w[n] = 0;
                written = n;
                if (out_vram) *out_vram = (uint64_t)desc.DedicatedVideoMemory;
                IDXGIAdapter1_Release(ad);
                break;
            }
        }
        IDXGIAdapter1_Release(ad);
    }
    IDXGIFactory1_Release(fac);
    return written;
}
