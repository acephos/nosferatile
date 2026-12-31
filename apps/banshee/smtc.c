#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <stdint.h>
#include <string.h>

typedef void *HSTRING;
typedef struct { void *Reserved1; uint32_t Reserved2[4]; } HSTRING_HEADER;

typedef HRESULT (WINAPI *PFN_RoInitialize)(int);
typedef HRESULT (WINAPI *PFN_RoGetActivationFactory)(HSTRING, REFIID, void **);
typedef HRESULT (WINAPI *PFN_WindowsCreateStringReference)(PCWSTR, UINT32, HSTRING_HEADER *, HSTRING *);
typedef PCWSTR  (WINAPI *PFN_WindowsGetStringRawBuffer)(HSTRING, UINT32 *);
typedef HRESULT (WINAPI *PFN_WindowsDeleteString)(HSTRING);
typedef HRESULT (WINAPI *PFN_CreateStreamOverRandomAccessStream)(IUnknown *, REFIID, void **);

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG   (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(void *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(void *, int *);
} IInspectableVtbl_min;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_Id)(void *, UINT32 *);
    HRESULT (STDMETHODCALLTYPE *get_Status)(void *, int *);
    HRESULT (STDMETHODCALLTYPE *get_ErrorCode)(void *, HRESULT *);
    HRESULT (STDMETHODCALLTYPE *Cancel)(void *);
    HRESULT (STDMETHODCALLTYPE *Close)(void *);
} IAsyncInfoVtbl_min;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *put_Completed)(void *, void *);
    HRESULT (STDMETHODCALLTYPE *get_Completed)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *GetResults)(void *, void **);
} IAsyncOpPtrVtbl_min;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_Value)(void *, uint8_t *);
} IRefBoolVtbl;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_Value)(void *, int *);
} IRefIntVtbl;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *RequestAsync)(void *, void **);
} ISMTCManagerStaticsVtbl;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *GetAt)(void *, uint32_t, void **);
    HRESULT (STDMETHODCALLTYPE *get_Size)(void *, uint32_t *);
} IVectorViewVtbl_min;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *GetCurrentSession)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *GetSessions)(void *, void **);
} ISMTCManagerVtbl;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_SourceAppUserModelId)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *TryGetMediaPropertiesAsync)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *GetTimelineProperties)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *GetPlaybackInfo)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *TryPlayAsync)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *TryPauseAsync)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *TryStopAsync)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *TryRecordAsync)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *TryFastForwardAsync)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *TryRewindAsync)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *TrySkipNextAsync)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *TrySkipPreviousAsync)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *TryChangePlaybackPositionAsync)(void *, int64_t, void **);
    HRESULT (STDMETHODCALLTYPE *TryChangeShuffleActiveAsync)(void *, uint8_t, void **);
    HRESULT (STDMETHODCALLTYPE *TryChangeAutoRepeatModeAsync)(void *, int, void **);
    HRESULT (STDMETHODCALLTYPE *TryTogglePlayPauseAsync)(void *, void **);
} ISMTCSessionVtbl;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_Title)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *get_Subtitle)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *get_AlbumArtist)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *get_Artist)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *get_AlbumTitle)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *get_TrackNumber)(void *, int32_t *);
    HRESULT (STDMETHODCALLTYPE *get_Genres)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *get_AlbumTrackCount)(void *, int32_t *);
    HRESULT (STDMETHODCALLTYPE *get_PlaybackType)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *get_Thumbnail)(void *, void **);
} ISMTCMediaPropsVtbl;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *OpenReadAsync)(void *, void **);
} IRandomAccessStreamRefVtbl;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_StartTime)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_EndTime)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_MinSeekTime)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_MaxSeekTime)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_Position)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_LastUpdatedTime)(void *, int64_t *);
} ISMTCTimelineVtbl;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_IsPlayEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsPauseEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsStopEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsRecordEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsFastForwardEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsRewindEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsNextEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsPreviousEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsChannelUpEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsChannelDownEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsPlayPauseToggleEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsShuffleEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsRepeatEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsPlaybackRateEnabled)(void *, uint8_t *);
    HRESULT (STDMETHODCALLTYPE *get_IsPlaybackPositionEnabled)(void *, uint8_t *);
} ISMTCControlsVtbl;

typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_Controls)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *get_PlaybackStatus)(void *, int *);
    HRESULT (STDMETHODCALLTYPE *get_PlaybackType)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *get_AutoRepeatMode)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *get_PlaybackRate)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *get_IsShuffleActive)(void *, void **);
} ISMTCPlaybackInfoVtbl;

static const GUID IID_IAsyncInfo_local = {0x00000036, 0x0000, 0x0000, {0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID IID_SMTCManagerStatics = {0x2050c4ee, 0x11a0, 0x57de, {0xae,0xd7,0xc9,0x7c,0x70,0x33,0x82,0x45}};
static const GUID IID_IStream_local = {0x0000000c, 0x0000, 0x0000, {0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID CLSID_WICFactory_local = {0xcacaf262, 0x9370, 0x4615, {0xa1,0x3b,0x9f,0x55,0x39,0xda,0x4c,0x0a}};
static const GUID IID_IWICFactory_local = {0xec5ec8a9, 0xc395, 0x4314, {0x9c,0x77,0x54,0xd7,0xa9,0x35,0xff,0x70}};
static const GUID PIXEL_32BPP_PBGRA = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1,0x85,0x3d,0x77,0x76,0x8d,0xc9,0x10}};

static int g_init = 0;
static PFN_WindowsGetStringRawBuffer pGetBuf = NULL;
static PFN_WindowsDeleteString pDelStr = NULL;
static PFN_CreateStreamOverRandomAccessStream pRasToStream = NULL;
static void *g_mgr = NULL;
static IWICImagingFactory *g_wic = NULL;

#define COVER_MAX_SIDE 192
static uint8_t  g_cover_px[COVER_MAX_SIDE * COVER_MAX_SIDE * 4];
static uint32_t g_cover_w = 0;
static uint32_t g_cover_h = 0;
static uint32_t g_cover_gen = 0;
static uint16_t g_last_title[128];
static uint16_t g_last_artist[128];
static uint16_t g_last_id[128];
static uint32_t g_last_id_len = 0;
static uint16_t g_owner_id[128];
static uint32_t g_owner_id_len = 0;
static int64_t  g_seek_at100 = 0;
static int64_t  g_seek_pos100 = 0;

static int eq_w(const uint16_t *a, uint32_t alen, const uint16_t *b, uint32_t blen) {
    if (alen != blen) return 0;
    if (alen == 0) return 1;
    return memcmp(a, b, alen * 2) == 0;
}

static int is_spotify_w(const uint16_t *id, uint32_t len) {
    static const char needle[7] = "spotify";
    if (!id || len < 7) return 0;
    for (uint32_t i = 0; i + 7 <= len; i++) {
        int eq = 1;
        for (uint32_t k = 0; k < 7; k++) {
            uint16_t c = id[i + k];
            if (c >= 'A' && c <= 'Z') c += 32;
            if (c != (uint16_t)(unsigned char)needle[k]) { eq = 0; break; }
        }
        if (eq) return 1;
    }
    return 0;
}

/* Exact 5-tier multi-player selector matching view-bar-spotify/src/media.rs::read_state:
   After filtering sessions by `allow_others || is_spotify(id)`:
   1. Spotify playing
   2. Last-followed session (`last_id`) playing
   3. First allowed session playing
   4. Last-followed session present (paused/stopped)
   5. Spotify present (paused/stopped)
   6. None (-1)
   `ids_flat` stores `count` UTF-16 strings at stride 128 code units. */
int32_t smtc_pick_session(const uint16_t *ids_flat, const uint32_t *lens, const uint8_t *playing,
                          uint32_t count, uint32_t allow_others, const uint16_t *last_id, uint32_t last_len) {
    if (!ids_flat || !lens || !playing || count == 0) return -1;
    int32_t t1 = -1, t2 = -1, t3 = -1, t4 = -1, t5 = -1;
    for (uint32_t i = 0; i < count; i++) {
        const uint16_t *id = ids_flat + (size_t)i * 128;
        uint32_t len = lens[i];
        int spot = is_spotify_w(id, len);
        if (!allow_others && !spot) continue;
        int is_last = (last_len > 0) && eq_w(id, len, last_id, last_len);
        if (playing[i]) {
            if (spot && t1 < 0) t1 = (int32_t)i;
            if (is_last && t2 < 0) t2 = (int32_t)i;
            if (t3 < 0) t3 = (int32_t)i;
        }
        if (is_last && t4 < 0) t4 = (int32_t)i;
        if (spot && t5 < 0) t5 = (int32_t)i;
    }
    if (t1 >= 0) return t1;
    if (t2 >= 0) return t2;
    if (t3 >= 0) return t3;
    if (t4 >= 0) return t4;
    if (t5 >= 0) return t5;
    return -1;
}

static int wait_async(void *op, uint32_t max_ms) {
    if (!op) return 0;
    void *ai = NULL;
    IInspectableVtbl_min *vt = *(IInspectableVtbl_min **)op;
    if (FAILED(vt->QueryInterface(op, &IID_IAsyncInfo_local, &ai)) || !ai) return 0;
    IAsyncInfoVtbl_min *avt = *(IAsyncInfoVtbl_min **)ai;
    int st = 0;
    uint32_t waited = 0;
    while (waited < max_ms) {
        if (FAILED(avt->get_Status(ai, &st))) { st = 3; break; }
        if (st != 0) break;
        Sleep(2);
        waited += 2;
    }
    avt->base.Release(ai);
    return st == 1;
}

static void init_smtc(void) {
    if (g_init) return;
    g_init = 1;
    HMODULE mod = LoadLibraryW(L"combase.dll");
    if (!mod) return;
    PFN_RoInitialize pRoInit = (PFN_RoInitialize)GetProcAddress(mod, "RoInitialize");
    PFN_RoGetActivationFactory pRoFac = (PFN_RoGetActivationFactory)GetProcAddress(mod, "RoGetActivationFactory");
    PFN_WindowsCreateStringReference pMkRef = (PFN_WindowsCreateStringReference)GetProcAddress(mod, "WindowsCreateStringReference");
    pGetBuf = (PFN_WindowsGetStringRawBuffer)GetProcAddress(mod, "WindowsGetStringRawBuffer");
    pDelStr = (PFN_WindowsDeleteString)GetProcAddress(mod, "WindowsDeleteString");
    HMODULE shc = LoadLibraryW(L"shcore.dll");
    if (shc) pRasToStream = (PFN_CreateStreamOverRandomAccessStream)GetProcAddress(shc, "CreateStreamOverRandomAccessStream");
    if (!pRoInit || !pRoFac || !pMkRef || !pGetBuf || !pDelStr) return;
    pRoInit(1);
    CoCreateInstance(&CLSID_WICFactory_local, NULL, CLSCTX_INPROC_SERVER, &IID_IWICFactory_local, (void **)&g_wic);
    static const WCHAR cls[] = L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
    HSTRING_HEADER hdr;
    HSTRING hcls = NULL;
    if (FAILED(pMkRef(cls, (UINT32)(sizeof(cls)/sizeof(WCHAR) - 1), &hdr, &hcls))) return;
    void *stat = NULL;
    if (FAILED(pRoFac(hcls, &IID_SMTCManagerStatics, &stat)) || !stat) return;
    void *op = NULL;
    ISMTCManagerStaticsVtbl *svt = *(ISMTCManagerStaticsVtbl **)stat;
    if (SUCCEEDED(svt->RequestAsync(stat, &op)) && op) {
        if (wait_async(op, 500)) {
            IAsyncOpPtrVtbl_min *ovt = *(IAsyncOpPtrVtbl_min **)op;
            ovt->GetResults(op, &g_mgr);
        }
        (*(IInspectableVtbl_min **)op)->Release(op);
    }
    svt->base.Release(stat);
}

static int decode_wic_stream(IStream *stm, uint32_t max_h, uint8_t *out_bgra, uint32_t out_cap, uint32_t *out_w, uint32_t *out_h) {
    if (!g_wic || !stm || !out_bgra || !out_w || !out_h) return 0;
    *out_w = 0; *out_h = 0;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *conv = NULL;
    int ok = 0;
    if (SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(g_wic, stm, NULL, WICDecodeMetadataCacheOnDemand, &dec)) && dec) {
        if (SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &frame)) && frame) {
            UINT w = 0, h = 0;
            if (SUCCEEDED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) && w > 0 && h > 0) {
                UINT th = h < max_h ? h : max_h;
                UINT tw = (UINT)(((uint64_t)w * th) / h);
                if (tw == 0) tw = 1;
                if (tw > max_h) {
                    tw = max_h;
                    th = (UINT)(((uint64_t)h * tw) / w);
                    if (th == 0) th = 1;
                }
                if (tw * th * 4 <= out_cap) {
                    if (SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(g_wic, &scaler)) && scaler &&
                        SUCCEEDED(IWICBitmapScaler_Initialize(scaler, (IWICBitmapSource *)frame, tw, th, WICBitmapInterpolationModeFant)) &&
                        SUCCEEDED(IWICImagingFactory_CreateFormatConverter(g_wic, &conv)) && conv &&
                        SUCCEEDED(IWICFormatConverter_Initialize(conv, (IWICBitmapSource *)scaler, &PIXEL_32BPP_PBGRA, WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom)) &&
                        SUCCEEDED(IWICFormatConverter_CopyPixels(conv, NULL, tw * 4, tw * th * 4, out_bgra))) {
                        *out_w = tw;
                        *out_h = th;
                        ok = 1;
                    }
                }
            }
        }
    }
    if (conv) IWICFormatConverter_Release(conv);
    if (scaler) IWICBitmapScaler_Release(scaler);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (dec) IWICBitmapDecoder_Release(dec);
    return ok;
}

uint32_t smtc_decode_cover(const uint8_t *bytes, uint32_t len, uint32_t max_h, uint8_t *out_bgra, uint32_t out_cap, uint32_t *out_w, uint32_t *out_h) {
    init_smtc();
    if (!g_wic || !bytes || len == 0) return 0;
    IWICStream *wstm = NULL;
    if (FAILED(IWICImagingFactory_CreateStream(g_wic, &wstm)) || !wstm) return 0;
    uint32_t ok = 0;
    if (SUCCEEDED(IWICStream_InitializeFromMemory(wstm, (BYTE *)bytes, len))) {
        ok = (uint32_t)decode_wic_stream((IStream *)wstm, max_h, out_bgra, out_cap, out_w, out_h);
    }
    IWICStream_Release(wstm);
    return ok;
}

static void fetch_thumbnail(void *mp) {
    g_cover_w = 0; g_cover_h = 0;
    if (!mp || !g_wic || !pRasToStream) return;
    ISMTCMediaPropsVtbl *mpvt = *(ISMTCMediaPropsVtbl **)mp;
    void *tref = NULL;
    if (FAILED(mpvt->get_Thumbnail(mp, &tref)) || !tref) return;
    void *op = NULL;
    if (SUCCEEDED((*(IRandomAccessStreamRefVtbl **)tref)->OpenReadAsync(tref, &op)) && op) {
        if (wait_async(op, 400)) {
            void *ras = NULL;
            if (SUCCEEDED((*(IAsyncOpPtrVtbl_min **)op)->GetResults(op, &ras)) && ras) {
                IStream *stm = NULL;
                if (SUCCEEDED(pRasToStream((IUnknown *)ras, &IID_IStream_local, (void **)&stm)) && stm) {
                    if (decode_wic_stream(stm, COVER_MAX_SIDE, g_cover_px, sizeof(g_cover_px), &g_cover_w, &g_cover_h)) {
                        g_cover_gen++;
                    }
                    IStream_Release(stm);
                }
                (*(IInspectableVtbl_min **)ras)->Release(ras);
            }
        }
        (*(IInspectableVtbl_min **)op)->Release(op);
    }
    (*(IInspectableVtbl_min **)tref)->Release(tref);
}

uint32_t smtc_get_cover(uint8_t *out_bgra, uint32_t out_cap, uint32_t *out_w, uint32_t *out_h) {
    if (!g_cover_w || !g_cover_h || !out_bgra || !out_w || !out_h) return 0;
    uint32_t bytes = g_cover_w * g_cover_h * 4;
    if (bytes > out_cap) return 0;
    memcpy(out_bgra, g_cover_px, bytes);
    *out_w = g_cover_w;
    *out_h = g_cover_h;
    return g_cover_gen;
}

static uint32_t copy_hstr(HSTRING hs, uint16_t *dst, uint32_t cap) {
    if (!hs || !dst || cap == 0 || !pGetBuf) return 0;
    UINT32 len = 0;
    PCWSTR raw = pGetBuf(hs, &len);
    if (!raw || len == 0) return 0;
    if (len >= cap) len = cap - 1;
    memcpy(dst, raw, len * 2);
    dst[len] = 0;
    return len;
}

/* Extended SmtcInfo layout (1088 bytes):
   @0    title[128] (256 B)
   @256  artist[128] (256 B)
   @512  album[128] (256 B)
   @768  title_len (u32), @772 artist_len (u32), @776 album_len (u32), @780 status (u32)
   @784  pos_ms (u64), @792 dur_ms (u64)
   @800  shuffle (u32), @804 repeat (u32: 0=Off, 1=All/List, 2=One/Track), @808 caps (u32 bitmask: 1=prev,2=next,4=shuffle,8=repeat,16=seek)
   @812  source_len (u32)
   @816  source_id[128] (256 B) -> total 1072 B
*/
typedef struct {
    uint16_t title[128];
    uint16_t artist[128];
    uint16_t album[128];
    uint32_t title_len;
    uint32_t artist_len;
    uint32_t album_len;
    uint32_t status;
    uint64_t pos_ms;
    uint64_t dur_ms;
    uint32_t shuffle;
    uint32_t repeat;
    uint32_t caps;
    uint32_t source_len;
    uint16_t source_id[128];
} SmtcInfo;

static int64_t now_filetime100(void) {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return ((int64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}

static int session_is_playing(void *sess) {
    ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)sess;
    void *pinfo = NULL;
    int playing = 0;
    if (SUCCEEDED(svt->GetPlaybackInfo(sess, &pinfo)) && pinfo) {
        int st = 0;
        if (SUCCEEDED((*(ISMTCPlaybackInfoVtbl **)pinfo)->get_PlaybackStatus(pinfo, &st)) && st == 4) playing = 1;
        (*(IInspectableVtbl_min **)pinfo)->Release(pinfo);
    }
    return playing;
}

/* Finds the currently followed session (`g_last_id`) via GetSessions(), matching media.rs::session(). */
static void *find_followed_session(void) {
    if (!g_mgr || g_last_id_len == 0) return NULL;
    void *vec = NULL;
    ISMTCManagerVtbl *mvt = *(ISMTCManagerVtbl **)g_mgr;
    if (FAILED(mvt->GetSessions(g_mgr, &vec)) || !vec) return NULL;
    IVectorViewVtbl_min *vvt = *(IVectorViewVtbl_min **)vec;
    uint32_t count = 0;
    if (FAILED(vvt->get_Size(vec, &count))) count = 0;
    void *found = NULL;
    for (uint32_t i = 0; i < count; i++) {
        void *s = NULL;
        if (FAILED(vvt->GetAt(vec, i, &s)) || !s) continue;
        ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)s;
        HSTRING hsrc = NULL;
        uint16_t tmp[128];
        uint32_t tlen = 0;
        if (SUCCEEDED(svt->get_SourceAppUserModelId(s, &hsrc)) && hsrc) {
            tlen = copy_hstr(hsrc, tmp, 128);
            pDelStr(hsrc);
        }
        if (eq_w(tmp, tlen, g_last_id, g_last_id_len)) {
            found = s;
            break;
        }
        svt->base.Release(s);
    }
    vvt->base.Release(vec);
    return found;
}

uint32_t smtc_poll(SmtcInfo *out, uint32_t allow_others) {
    if (!out) return 0;
    ZeroMemory(out, sizeof(*out));
    init_smtc();
    if (!g_mgr) return 0;

    void *vec = NULL;
    ISMTCManagerVtbl *mvt = *(ISMTCManagerVtbl **)g_mgr;
    if (FAILED(mvt->GetSessions(g_mgr, &vec)) || !vec) {
        g_last_id_len = 0;
        return 0;
    }
    IVectorViewVtbl_min *vvt = *(IVectorViewVtbl_min **)vec;
    uint32_t raw_cnt = 0;
    if (FAILED(vvt->get_Size(vec, &raw_cnt))) raw_cnt = 0;
    if (raw_cnt > 32) raw_cnt = 32;

    void *sessions[32];
    uint16_t ids[32 * 128];
    uint32_t lens[32];
    uint8_t  play[32];
    uint32_t n = 0;
    for (uint32_t i = 0; i < raw_cnt; i++) {
        void *s = NULL;
        if (FAILED(vvt->GetAt(vec, i, &s)) || !s) continue;
        ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)s;
        HSTRING hsrc = NULL;
        uint32_t slen = 0;
        if (SUCCEEDED(svt->get_SourceAppUserModelId(s, &hsrc)) && hsrc) {
            slen = copy_hstr(hsrc, ids + (size_t)n * 128, 128);
            pDelStr(hsrc);
        }
        sessions[n] = s;
        lens[n] = slen;
        play[n] = (uint8_t)session_is_playing(s);
        n++;
    }
    vvt->base.Release(vec);

    int32_t win = smtc_pick_session(ids, lens, play, n, allow_others, g_last_id, g_last_id_len);
    void *sess = NULL;
    uint16_t win_id[128];
    uint32_t win_len = 0;
    for (uint32_t i = 0; i < n; i++) {
        if ((int32_t)i == win) {
            sess = sessions[i];
            win_len = lens[i];
            if (win_len > 0) memcpy(win_id, ids + (size_t)i * 128, win_len * 2);
        } else {
            (*(IInspectableVtbl_min **)sessions[i])->Release(sessions[i]);
        }
    }
    if (!sess) {
        g_last_id_len = 0;
        return 0;
    }

    if (!eq_w(win_id, win_len, g_last_id, g_last_id_len)) {
        g_seek_at100 = 0;
        g_last_id_len = win_len;
        if (win_len > 0) memcpy(g_last_id, win_id, win_len * 2);
    }
    /* Never keep previous player's cached title/artist/cover when switching to a different player. */
    if (win_len > 0 && !eq_w(win_id, win_len, g_owner_id, g_owner_id_len)) {
        g_owner_id_len = win_len;
        memcpy(g_owner_id, win_id, win_len * 2);
        ZeroMemory(g_last_title, sizeof(g_last_title));
        ZeroMemory(g_last_artist, sizeof(g_last_artist));
        g_cover_w = 0;
        g_cover_h = 0;
        g_cover_gen++;
    }

    out->source_len = win_len;
    if (win_len > 0) memcpy(out->source_id, win_id, win_len * 2);
    ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)sess;
    void *pinfo = NULL;
    if (SUCCEEDED(svt->GetPlaybackInfo(sess, &pinfo)) && pinfo) {
        ISMTCPlaybackInfoVtbl *pivt = *(ISMTCPlaybackInfoVtbl **)pinfo;
        int st = 0;
        pivt->get_PlaybackStatus(pinfo, &st);
        out->status = (uint32_t)st;

        void *rshuf = NULL;
        if (SUCCEEDED(pivt->get_IsShuffleActive(pinfo, &rshuf)) && rshuf) {
            uint8_t b = 0;
            if (SUCCEEDED((*(IRefBoolVtbl **)rshuf)->get_Value(rshuf, &b))) out->shuffle = b ? 1 : 0;
            (*(IInspectableVtbl_min **)rshuf)->Release(rshuf);
        }
        void *rrep = NULL;
        if (SUCCEEDED(pivt->get_AutoRepeatMode(pinfo, &rrep)) && rrep) {
            int rm = 0;
            if (SUCCEEDED((*(IRefIntVtbl **)rrep)->get_Value(rrep, &rm))) {
                /* WinRT MediaPlaybackAutoRepeatMode: 0=None, 1=Track, 2=List -> our 0=Off, 1=All, 2=One */
                out->repeat = (rm == 2) ? 1 : (rm == 1) ? 2 : 0;
            }
            (*(IInspectableVtbl_min **)rrep)->Release(rrep);
        }
        void *ctl = NULL;
        if (SUCCEEDED(pivt->get_Controls(pinfo, &ctl)) && ctl) {
            ISMTCControlsVtbl *cvt = *(ISMTCControlsVtbl **)ctl;
            uint8_t b = 0;
            if (SUCCEEDED(cvt->get_IsPreviousEnabled(ctl, &b)) && b) out->caps |= 1;
            b = 0; if (SUCCEEDED(cvt->get_IsNextEnabled(ctl, &b)) && b) out->caps |= 2;
            b = 0; if (SUCCEEDED(cvt->get_IsShuffleEnabled(ctl, &b)) && b) out->caps |= 4;
            b = 0; if (SUCCEEDED(cvt->get_IsRepeatEnabled(ctl, &b)) && b) out->caps |= 8;
            b = 0; if (SUCCEEDED(cvt->get_IsPlaybackPositionEnabled(ctl, &b)) && b) out->caps |= 16;
            cvt->base.Release(ctl);
        }
        pivt->base.Release(pinfo);
    }
    void *tl = NULL;
    if (SUCCEEDED(svt->GetTimelineProperties(sess, &tl)) && tl) {
        int64_t pos = 0, end = 0, start = 0, updated = 0;
        ISMTCTimelineVtbl *tvt = *(ISMTCTimelineVtbl **)tl;
        tvt->get_StartTime(tl, &start);
        tvt->get_EndTime(tl, &end);
        tvt->get_Position(tl, &pos);
        tvt->get_LastUpdatedTime(tl, &updated);
        int64_t now100 = now_filetime100();
        /* Guard against stale timeline right after seeking (matches media.rs 3-second guard) */
        if (g_seek_at100 != 0 && updated < g_seek_at100 && (now100 - g_seek_at100) < 30000000LL) {
            pos = g_seek_pos100;
            updated = g_seek_at100;
        }
        int64_t dur = end - start;
        int64_t cur = pos - start;
        if (out->status == 4 && updated > 0) {
            int64_t delta = now100 - updated;
            if (delta > 0 && delta < 3000000000LL) cur += delta;
        }
        if (cur < 0) cur = 0;
        if (dur > 0 && cur > dur) cur = dur;
        out->pos_ms = (uint64_t)(cur / 10000);
        out->dur_ms = dur > 0 ? (uint64_t)(dur / 10000) : 0;
        tvt->base.Release(tl);
    }
    void *op = NULL;
    if (SUCCEEDED(svt->TryGetMediaPropertiesAsync(sess, &op)) && op) {
        if (wait_async(op, 120)) {
            void *mp = NULL;
            if (SUCCEEDED((*(IAsyncOpPtrVtbl_min **)op)->GetResults(op, &mp)) && mp) {
                ISMTCMediaPropsVtbl *mpvt = *(ISMTCMediaPropsVtbl **)mp;
                HSTRING hs = NULL;
                if (SUCCEEDED(mpvt->get_Title(mp, &hs)) && hs) {
                    out->title_len = copy_hstr(hs, out->title, 128);
                    pDelStr(hs); hs = NULL;
                }
                if (SUCCEEDED(mpvt->get_Artist(mp, &hs)) && hs) {
                    out->artist_len = copy_hstr(hs, out->artist, 128);
                    pDelStr(hs); hs = NULL;
                }
                if (SUCCEEDED(mpvt->get_AlbumTitle(mp, &hs)) && hs) {
                    out->album_len = copy_hstr(hs, out->album, 128);
                    pDelStr(hs); hs = NULL;
                }
                if (out->title_len > 0 && (memcmp(out->title, g_last_title, sizeof(g_last_title)) != 0 ||
                                           memcmp(out->artist, g_last_artist, sizeof(g_last_artist)) != 0)) {
                    memcpy(g_last_title, out->title, sizeof(g_last_title));
                    memcpy(g_last_artist, out->artist, sizeof(g_last_artist));
                    g_seek_at100 = 0;
                    fetch_thumbnail(mp);
                }
                mpvt->base.Release(mp);
            }
        }
        (*(IInspectableVtbl_min **)op)->Release(op);
    }
    svt->base.Release(sess);
    return 1;
}

uint32_t smtc_command(uint32_t cmd) {
    init_smtc();
    void *sess = find_followed_session();
    if (!sess) return 0;
    ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)sess;
    void *op = NULL;
    HRESULT hr = E_FAIL;
    if (cmd == 0) hr = svt->TryTogglePlayPauseAsync(sess, &op);
    else if (cmd == 1) hr = svt->TrySkipNextAsync(sess, &op);
    else if (cmd == 2) hr = svt->TrySkipPreviousAsync(sess, &op);
    if (op) (*(IInspectableVtbl_min **)op)->Release(op);
    svt->base.Release(sess);
    return SUCCEEDED(hr) ? 1 : 0;
}

/* Seeks followed SMTC session to `pos_ms` milliseconds. */
uint32_t smtc_seek(uint64_t pos_ms) {
    init_smtc();
    void *sess = find_followed_session();
    if (!sess) return 0;
    ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)sess;
    void *op = NULL;
    int64_t pos100 = (int64_t)pos_ms * 10000LL;
    HRESULT hr = svt->TryChangePlaybackPositionAsync(sess, pos100, &op);
    if (SUCCEEDED(hr)) {
        g_seek_pos100 = pos100;
        g_seek_at100 = now_filetime100();
    }
    if (op) (*(IInspectableVtbl_min **)op)->Release(op);
    svt->base.Release(sess);
    return SUCCEEDED(hr) ? 1 : 0;
}

/* Sets shuffle (`active` = 0 or 1) on the followed SMTC session. */
uint32_t smtc_set_shuffle(uint32_t active) {
    init_smtc();
    void *sess = find_followed_session();
    if (!sess) return 0;
    ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)sess;
    void *op = NULL;
    HRESULT hr = svt->TryChangeShuffleActiveAsync(sess, active ? 1 : 0, &op);
    if (op) (*(IInspectableVtbl_min **)op)->Release(op);
    svt->base.Release(sess);
    return SUCCEEDED(hr) ? 1 : 0;
}

/* Sets auto-repeat mode (`mode`: 0=Off -> WinRT None(0), 1=All -> WinRT List(2), 2=One -> WinRT Track(1)). */
uint32_t smtc_set_repeat(uint32_t mode) {
    init_smtc();
    void *sess = find_followed_session();
    if (!sess) return 0;
    ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)sess;
    void *op = NULL;
    int winrt_mode = (mode == 1) ? 2 : (mode == 2) ? 1 : 0;
    HRESULT hr = svt->TryChangeAutoRepeatModeAsync(sess, winrt_mode, &op);
    if (op) (*(IInspectableVtbl_min **)op)->Release(op);
    svt->base.Release(sess);
    return SUCCEEDED(hr) ? 1 : 0;
}
