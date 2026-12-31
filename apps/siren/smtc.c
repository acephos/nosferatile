#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>

/* Minimal WinRT ABI declarations so we compile cleanly under clang/MSVC without WinRT headers or C++/WinRT bloat. */
typedef void *HSTRING;
typedef struct { void *Reserved1; uint32_t Reserved2[4]; } HSTRING_HEADER;

typedef HRESULT (WINAPI *PFN_RoInitialize)(int);
typedef HRESULT (WINAPI *PFN_RoGetActivationFactory)(HSTRING, REFIID, void **);
typedef HRESULT (WINAPI *PFN_WindowsCreateStringReference)(PCWSTR, UINT32, HSTRING_HEADER *, HSTRING *);
typedef PCWSTR  (WINAPI *PFN_WindowsGetStringRawBuffer)(HSTRING, UINT32 *);
typedef HRESULT (WINAPI *PFN_WindowsDeleteString)(HSTRING);

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG   (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *GetIids)(void *, ULONG *, IID **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(void *, int *);
} IInspectableVtbl_min;

/* IAsyncInfo: 6..10 */
typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_Id)(void *, UINT32 *);
    HRESULT (STDMETHODCALLTYPE *get_Status)(void *, int *); /* 0=Started, 1=Completed, 2=Canceled, 3=Error */
    HRESULT (STDMETHODCALLTYPE *get_ErrorCode)(void *, HRESULT *);
    HRESULT (STDMETHODCALLTYPE *Cancel)(void *);
    HRESULT (STDMETHODCALLTYPE *Close)(void *);
} IAsyncInfoVtbl_min;

/* IAsyncOperation<T>: put_Completed @6, get_Completed @7, GetResults @8 */
typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *put_Completed)(void *, void *);
    HRESULT (STDMETHODCALLTYPE *get_Completed)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *GetResults)(void *, void **);
} IAsyncOpPtrVtbl_min;

/* IVectorView<T>: GetAt @6, get_Size @7 */
typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *GetAt)(void *, uint32_t, void **);
    HRESULT (STDMETHODCALLTYPE *get_Size)(void *, uint32_t *);
} IVectorViewVtbl_min;

/* IGlobalSystemMediaTransportControlsSessionManagerStatics: RequestAsync @6 */
typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *RequestAsync)(void *, void **);
} ISMTCManagerStaticsVtbl;

/* IGlobalSystemMediaTransportControlsSessionManager: GetCurrentSession @6, GetSessions @7 */
typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *GetCurrentSession)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *GetSessions)(void *, void **);
} ISMTCManagerVtbl;

/* IGlobalSystemMediaTransportControlsSession */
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

/* IGlobalSystemMediaTransportControlsSessionMediaProperties */
typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_Title)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *get_Subtitle)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *get_AlbumArtist)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *get_Artist)(void *, HSTRING *);
    HRESULT (STDMETHODCALLTYPE *get_AlbumTitle)(void *, HSTRING *);
} ISMTCMediaPropsVtbl;

/* IGlobalSystemMediaTransportControlsSessionTimelineProperties */
typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_StartTime)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_EndTime)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_MinSeekTime)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_MaxSeekTime)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_Position)(void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *get_LastUpdatedTime)(void *, int64_t *);
} ISMTCTimelineVtbl;

/* IGlobalSystemMediaTransportControlsSessionPlaybackInfo */
typedef struct {
    IInspectableVtbl_min base;
    HRESULT (STDMETHODCALLTYPE *get_Controls)(void *, void **);
    HRESULT (STDMETHODCALLTYPE *get_PlaybackStatus)(void *, int *);
} ISMTCPlaybackInfoVtbl;

static const GUID IID_IAsyncInfo_local = {0x00000036, 0x0000, 0x0000, {0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID IID_SMTCManagerStatics = {0x2050c4ee, 0x11a0, 0x57de, {0xae,0xd7,0xc9,0x7c,0x70,0x33,0x82,0x45}};

static int g_init = 0;
static PFN_WindowsGetStringRawBuffer pGetBuf = NULL;
static PFN_WindowsDeleteString pDelStr = NULL;
static void *g_mgr = NULL;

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
    if (!pRoInit || !pRoFac || !pMkRef || !pGetBuf || !pDelStr) return;
    pRoInit(1); /* RO_INIT_MULTITHREADED */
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

static int contains_ci_w(PCWSTR hay, uint32_t hlen, const char *needle) {
    uint32_t nlen = (uint32_t)strlen(needle);
    if (nlen == 0 || hlen < nlen) return 0;
    for (uint32_t i = 0; i + nlen <= hlen; i++) {
        int eq = 1;
        for (uint32_t k = 0; k < nlen; k++) {
            uint16_t c = (uint16_t)hay[i + k];
            if (c >= 'A' && c <= 'Z') c += 32;
            if (c != (uint16_t)(unsigned char)needle[k]) { eq = 0; break; }
        }
        if (eq) return 1;
    }
    return 0;
}

/* Matches rusty-lyrics/src/player.rs::PLAYERS: only Spotify and Mystify sessions are followed. */
uint32_t smtc_is_player(const uint16_t *id, uint32_t len) {
    if (!id || len == 0) return 0;
    return (contains_ci_w((PCWSTR)id, len, "spotify") || contains_ci_w((PCWSTR)id, len, "mystify")) ? 1 : 0;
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

/* Picks the playing Spotify/Mystify session, else the first open Spotify/Mystify session. */
static void *pick_player_session(void) {
    if (!g_mgr || !pGetBuf || !pDelStr) return NULL;
    void *vec = NULL;
    ISMTCManagerVtbl *mvt = *(ISMTCManagerVtbl **)g_mgr;
    if (FAILED(mvt->GetSessions(g_mgr, &vec)) || !vec) return NULL;
    IVectorViewVtbl_min *vvt = *(IVectorViewVtbl_min **)vec;
    uint32_t count = 0;
    if (FAILED(vvt->get_Size(vec, &count))) count = 0;
    void *best = NULL;
    for (uint32_t i = 0; i < count; i++) {
        void *s = NULL;
        if (FAILED(vvt->GetAt(vec, i, &s)) || !s) continue;
        ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)s;
        HSTRING hid = NULL;
        int match = 0;
        if (SUCCEEDED(svt->get_SourceAppUserModelId(s, &hid)) && hid) {
            UINT32 len = 0;
            PCWSTR raw = pGetBuf(hid, &len);
            if (raw && smtc_is_player((const uint16_t *)raw, len)) match = 1;
            pDelStr(hid);
        }
        if (!match) {
            svt->base.Release(s);
            continue;
        }
        if (session_is_playing(s)) {
            if (best) (*(IInspectableVtbl_min **)best)->Release(best);
            best = s;
            break;
        }
        if (!best) best = s;
        else svt->base.Release(s);
    }
    vvt->base.Release(vec);
    return best;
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

typedef struct {
    uint16_t title[128];
    uint16_t artist[128];
    uint16_t album[128];
    uint32_t title_len;
    uint32_t artist_len;
    uint32_t album_len;
    uint32_t status;      /* 4 = Playing, 5 = Paused, 0 = None */
    uint64_t pos_ms;
    uint64_t dur_ms;
} SmtcInfo;

/* Polls Windows SMTC for Spotify/Mystify session metadata & timeline. Returns 1 if a matching track exists. */
uint32_t smtc_poll(SmtcInfo *out) {
    if (!out) return 0;
    ZeroMemory(out, sizeof(*out));
    init_smtc();
    void *sess = pick_player_session();
    if (!sess) return 0;

    ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)sess;
    void *pinfo = NULL;
    if (SUCCEEDED(svt->GetPlaybackInfo(sess, &pinfo)) && pinfo) {
        int st = 0;
        (*(ISMTCPlaybackInfoVtbl **)pinfo)->get_PlaybackStatus(pinfo, &st);
        out->status = (uint32_t)st;
        (*(IInspectableVtbl_min **)pinfo)->Release(pinfo);
    }
    void *tl = NULL;
    if (SUCCEEDED(svt->GetTimelineProperties(sess, &tl)) && tl) {
        int64_t pos = 0, end = 0, start = 0, updated = 0;
        ISMTCTimelineVtbl *tvt = *(ISMTCTimelineVtbl **)tl;
        tvt->get_StartTime(tl, &start);
        tvt->get_EndTime(tl, &end);
        tvt->get_Position(tl, &pos);
        tvt->get_LastUpdatedTime(tl, &updated);
        int64_t dur = end - start;
        int64_t cur = pos - start;
        if (out->status == 4 && updated > 0) {
            FILETIME ft;
            GetSystemTimeAsFileTime(&ft);
            int64_t now100 = ((int64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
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
                mpvt->base.Release(mp);
            }
        }
        (*(IInspectableVtbl_min **)op)->Release(op);
    }
    svt->base.Release(sess);
    return (out->title_len > 0) ? 1 : 0;
}

static DWORD WINAPI cmd_worker(LPVOID param) {
    uint32_t cmd = (uint32_t)(uintptr_t)param;
    init_smtc();
    void *sess = pick_player_session();
    if (!sess) return 0;
    ISMTCSessionVtbl *svt = *(ISMTCSessionVtbl **)sess;
    void *op = NULL;
    HRESULT hr = E_FAIL;
    if (cmd == 0) hr = svt->TryTogglePlayPauseAsync(sess, &op);
    else if (cmd == 1) hr = svt->TrySkipNextAsync(sess, &op);
    else if (cmd == 2) hr = svt->TrySkipPreviousAsync(sess, &op);
    if (SUCCEEDED(hr) && op) {
        wait_async(op, 400);
        (*(IInspectableVtbl_min **)op)->Release(op);
    }
    svt->base.Release(sess);
    return 0;
}

/* Executes SMTC transport command on a worker thread so UI animations never stall: 0 = TogglePlayPause, 1 = Next, 2 = Prev. */
uint32_t smtc_command(uint32_t cmd) {
    HANDLE th = CreateThread(NULL, 0, cmd_worker, (LPVOID)(uintptr_t)cmd, 0, NULL);
    if (th) { CloseHandle(th); return 1; }
    return 0;
}
