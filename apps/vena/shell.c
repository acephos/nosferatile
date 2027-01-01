/* What only Windows' shell can do, and only through COM, which Blood 0.0.28 can't speak: copying with its progress window
   and questions, the Recycle Bin, its long menus, pictures of files, dragging, and shortcuts. Everything else is Blood.
   A list of paths is each path with a zero behind it, and one more zero at the end. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#define INITGUID
#include <windows.h>
#include <ole2.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <shlguid.h>
#include <sherrors.h>
#include <propsys.h>
#include <propkey.h>
#include <wincodec.h>
#include <commoncontrols.h>
#include <stdint.h>

static int same_id(const IID *a, const IID *b) {
    const uint64_t *x = (const uint64_t *)a, *y = (const uint64_t *)b;
    return x[0] == y[0] && x[1] == y[1];
}

static uint32_t copy_text(WCHAR *to, uint32_t most, const WCHAR *from) {
    uint32_t n = 0;
    while (from[n] && n + 1 < most) { to[n] = from[n]; n++; }
    to[n] = 0;
    return n;
}

static uint32_t text_len(const WCHAR *s) { uint32_t n = 0; while (s[n]) n++; return n; }

/* ---- pictures ---- */

/* A picture of a file: what is in it, or with `icon` its symbol. 0 when there is none. */
uint64_t vn_picture(const WCHAR *path, int32_t size, uint32_t icon) {
    IShellItemImageFactory *f = NULL;
    HBITMAP b = NULL;
    if (FAILED(SHCreateItemFromParsingName(path, NULL, &IID_IShellItemImageFactory, (void **)&f)) || !f) return 0;
    SIZE s = { size, size };
    /* 4 is only the symbol, 8 only what is in it. */
    if (FAILED(IShellItemImageFactory_GetImage(f, s, icon ? SIIGBF_ICONONLY : SIIGBF_THUMBNAILONLY, &b))) b = NULL;
    IShellItemImageFactory_Release(f);
    /* Some have no transparency and say so by none of it being there. */
    DIBSECTION d;
    if (b && GetObjectW(b, sizeof d, &d) == sizeof d && d.dsBm.bmBitsPixel == 32 && d.dsBm.bmBits) {
        uint32_t *p = (uint32_t *)d.dsBm.bmBits, n = (uint32_t)(d.dsBm.bmWidth * d.dsBm.bmHeight), i = 0;
        while (i < n && !(p[i] >> 24)) i++;
        if (i == n) for (i = 0; i < n; i++) p[i] |= 0xFF000000;
    }
    return (uint64_t)b;
}

/* The symbol for an ending or a folder that need not exist. */
uint64_t vn_symbol(const WCHAR *name, uint32_t folder, int32_t size) {
    if (folder == 2) {
        SHSTOCKICONINFO sii;
        ZeroMemory(&sii, sizeof(sii));
        sii.cbSize = sizeof(sii);
        if (SUCCEEDED(SHGetStockIconInfo(SIID_RECYCLER, SHGSI_ICON | (size <= 16 ? SHGSI_SMALLICON : SHGSI_LARGEICON), &sii))) {
            return (uint64_t)sii.hIcon;
        }
    }
    SHFILEINFOW info;
    IImageList *list = NULL;
    HICON icon = NULL;
    if (!SHGetFileInfoW(name, folder ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &info, sizeof info, SHGFI_SYSICONINDEX | SHGFI_USEFILEATTRIBUTES)) return 0;
    if (FAILED(SHGetImageList(size <= 16 ? SHIL_SMALL : size <= 32 ? SHIL_LARGE : size <= 48 ? SHIL_EXTRALARGE : SHIL_JUMBO, &IID_IImageList, (void **)&list))) return 0;
    IImageList_GetIcon(list, info.iIcon, ILD_TRANSPARENT, &icon);
    IImageList_Release(list);
    return (uint64_t)icon;
}

/* ---- files ---- */

typedef struct { WCHAR *text; uint32_t len, most, failed; } Log;

typedef struct { IFileOperationProgressSink face; LONG refs; Log *log; } Sink;

static void note(Log *log, WCHAR kind, IShellItem *from, IShellItem *to) {
    WCHAR *a = NULL, *b = NULL;
    if (from) IShellItem_GetDisplayName(from, SIGDN_FILESYSPATH, &a);
    if (to) IShellItem_GetDisplayName(to, SIGDN_FILESYSPATH, &b);
    if (a && b && log->len + text_len(a) + text_len(b) + 4 < log->most) {
        log->text[log->len++] = kind;
        log->len += copy_text(log->text + log->len, log->most - log->len, a) + 1;
        log->len += copy_text(log->text + log->len, log->most - log->len, b) + 1;
    } else log->failed |= 2;
    if (a) CoTaskMemFree(a);
    if (b) CoTaskMemFree(b);
}

/* What was skipped says so with a success. A folder that went into one of the same name is not a new one: only what went
   into it is. */
static BOOL counts(HRESULT r) { return SUCCEEDED(r) && r != COPYENGINE_S_USER_IGNORED && r != COPYENGINE_S_MERGE; }

static HRESULT STDMETHODCALLTYPE sink_ask(IFileOperationProgressSink *me, REFIID id, void **out) {
    if (same_id(id, &IID_IUnknown) || same_id(id, &IID_IFileOperationProgressSink)) { *out = me; IFileOperationProgressSink_AddRef(me); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE sink_hold(IFileOperationProgressSink *me) { return InterlockedIncrement(&((Sink *)me)->refs); }
static ULONG STDMETHODCALLTYPE sink_drop(IFileOperationProgressSink *me) { return InterlockedDecrement(&((Sink *)me)->refs); }
static HRESULT STDMETHODCALLTYPE sink_start(IFileOperationProgressSink *me) { return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_finish(IFileOperationProgressSink *me, HRESULT r) { return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_pre_rename(IFileOperationProgressSink *me, DWORD f, IShellItem *i, LPCWSTR n) { return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_renamed(IFileOperationProgressSink *me, DWORD f, IShellItem *i, LPCWSTR n, HRESULT r, IShellItem *now) { if (counts(r) && now) note(((Sink *)me)->log, 'r', i, now); else if (FAILED(r)) ((Sink *)me)->log->failed |= 1; return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_pre(IFileOperationProgressSink *me, DWORD f, IShellItem *i, IShellItem *d, LPCWSTR n) { return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_moved(IFileOperationProgressSink *me, DWORD f, IShellItem *i, IShellItem *d, LPCWSTR n, HRESULT r, IShellItem *now) { if (counts(r) && now) note(((Sink *)me)->log, 'm', i, now); else if (FAILED(r)) ((Sink *)me)->log->failed |= 1; return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_copied(IFileOperationProgressSink *me, DWORD f, IShellItem *i, IShellItem *d, LPCWSTR n, HRESULT r, IShellItem *now) { if (counts(r) && now) note(((Sink *)me)->log, 'c', i, now); else if (FAILED(r)) ((Sink *)me)->log->failed |= 1; return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_pre_delete(IFileOperationProgressSink *me, DWORD f, IShellItem *i) { return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_deleted(IFileOperationProgressSink *me, DWORD f, IShellItem *i, HRESULT r, IShellItem *now) { if (SUCCEEDED(r) && now) note(((Sink *)me)->log, 'd', i, now); else if (FAILED(r)) ((Sink *)me)->log->failed |= 1; return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_pre_new(IFileOperationProgressSink *me, DWORD f, IShellItem *d, LPCWSTR n) { return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_made(IFileOperationProgressSink *me, DWORD f, IShellItem *d, LPCWSTR n, LPCWSTR t, DWORD a, HRESULT r, IShellItem *now) { return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_progress(IFileOperationProgressSink *me, UINT all, UINT done) { return S_OK; }
static HRESULT STDMETHODCALLTYPE sink_none(IFileOperationProgressSink *me) { return S_OK; }
static IFileOperationProgressSinkVtbl sink_table = {
    sink_ask, sink_hold, sink_drop, sink_start, sink_finish, sink_pre_rename, sink_renamed, sink_pre, sink_moved, sink_pre, sink_copied,
    sink_pre_delete, sink_deleted, sink_pre_new, sink_made, sink_progress, sink_none, sink_none, sink_none,
};

/* Copies (1), moves (2), recycles (3), deletes for good (4) or renames to `name` (5) what `list` says. `flags`: 1 gives copies
   another name where one is there already, 2 asks and shows nothing. What was done is written to `out` as a letter, the old
   path and the new one, each with a zero behind it. Returns 0, 1 when somebody stopped it, or Windows' error. */
uint32_t vn_operate(HWND owner, uint32_t what, const WCHAR *list, const WCHAR *target, const WCHAR *name, uint32_t flags, WCHAR *out, uint32_t most, uint32_t *used, uint32_t *failed) {
    HRESULT init = OleInitialize(NULL);
    IFileOperation *op = NULL;
    IShellItem *to = NULL;
    Log log = { out, 0, most, 0 };
    Sink sink = { { &sink_table }, 1, &log };
    BOOL stopped = FALSE;
    HRESULT hr = CoCreateInstance(&CLSID_FileOperation, NULL, CLSCTX_ALL, &IID_IFileOperation, (void **)&op);
    if (SUCCEEDED(hr)) {
        DWORD f = FOF_NOCONFIRMMKDIR | FOFX_SHOWELEVATIONPROMPT;
        /* Whoever wanted it gone was asked already. A file too large for the bin is still asked about. */
        if (what == 3) f |= FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING;
        else if (what == 4) f |= FOF_NOCONFIRMATION;
        else f |= FOF_ALLOWUNDO;
        if (flags & 1) f |= FOF_RENAMEONCOLLISION | FOFX_PRESERVEFILEEXTENSIONS;
        if (flags & 2) f |= FOF_SILENT | FOF_NOERRORUI | FOF_NOCONFIRMATION;
        IFileOperation_SetOperationFlags(op, f);
        if (owner) IFileOperation_SetOwnerWindow(op, owner);
        if (target) hr = SHCreateItemFromParsingName(target, NULL, &IID_IShellItem, (void **)&to);
        DWORD cookie = 0;
        if (SUCCEEDED(hr)) hr = IFileOperation_Advise(op, &sink.face, &cookie);
        uint32_t n = 0;
        for (const WCHAR *p = list; SUCCEEDED(hr) && *p; p += text_len(p) + 1) {
            IShellItem *item = NULL;
            /* Something that has gone since is no reason to leave the others. */
            if (FAILED(SHCreateItemFromParsingName(p, NULL, &IID_IShellItem, (void **)&item))) { log.failed |= 1; continue; }
            if (what == 1) hr = IFileOperation_CopyItem(op, item, to, NULL, NULL);
            else if (what == 2) hr = IFileOperation_MoveItem(op, item, to, NULL, NULL);
            else if (what == 5) hr = IFileOperation_RenameItem(op, item, name, NULL);
            else hr = IFileOperation_DeleteItem(op, item, NULL);
            IShellItem_Release(item);
            n++;
        }
        if (SUCCEEDED(hr) && n) hr = IFileOperation_PerformOperations(op);
        IFileOperation_GetAnyOperationsAborted(op, &stopped);
        if (cookie) IFileOperation_Unadvise(op, cookie);
        if (to) IShellItem_Release(to);
        IFileOperation_Release(op);
    }
    if (SUCCEEDED(init)) OleUninitialize();
    *used = log.len;
    *failed = log.failed;
    if (stopped || hr == HRESULT_FROM_WIN32(ERROR_CANCELLED) || hr == (HRESULT)0x80270000) return 1;
    return FAILED(hr) ? (uint32_t)hr : 0;
}

/* ---- several files as one thing: for menus, dragging and properties ---- */

static IShellItemArray *gather(const WCHAR *list) {
    PIDLIST_ABSOLUTE few[64], *ids = few;
    uint32_t all = 0, n = 0;
    IShellItemArray *got = NULL;
    for (const WCHAR *p = list; *p; p += text_len(p) + 1) all++;
    if (!all) return NULL;
    if (all > 64) { ids = (PIDLIST_ABSOLUTE *)CoTaskMemAlloc(all * sizeof *ids); if (!ids) return NULL; }
    for (const WCHAR *p = list; *p; p += text_len(p) + 1) if (SUCCEEDED(SHParseDisplayName(p, NULL, &ids[n], 0, NULL))) n++;
    if (n) SHCreateShellItemArrayFromIDLists(n, (PCIDLIST_ABSOLUTE_ARRAY)ids, &got);
    for (uint32_t i = 0; i < n; i++) CoTaskMemFree(ids[i]);
    if (ids != few) CoTaskMemFree(ids);
    return got;
}

void vn_facts(HWND h, const WCHAR *list) {
    if (list[text_len(list) + 1] == 0) { SHObjectProperties(h, SHOP_FILEPATH, list, NULL); return; }
    IShellItemArray *a = gather(list);
    IDataObject *data = NULL;
    if (!a) return;
    if (SUCCEEDED(IShellItemArray_BindToHandler(a, NULL, &BHID_DataObject, &IID_IDataObject, (void **)&data))) { SHMultiFileProperties(data, 0); IDataObject_Release(data); }
    IShellItemArray_Release(a);
}

/* ---- Windows' own long menu ---- */

static IContextMenu2 *menu2;
static IContextMenu3 *menu3;

/* The window hands over what Windows asks while such a menu is open. */
int32_t vn_menu_hears(uint32_t m, uint64_t w, int64_t l, int64_t *out) {
    LRESULT r = 0;
    *out = 0;
    if (menu3 && SUCCEEDED(IContextMenu3_HandleMenuMsg2(menu3, m, (WPARAM)w, (LPARAM)l, &r))) { *out = r; return 1; }
    if (menu2 && m != WM_MENUCHAR && SUCCEEDED(IContextMenu2_HandleMenuMsg(menu2, m, (WPARAM)w, (LPARAM)l))) return 1;
    return 0;
}

/* Shows the menu of the files in `list`, or with `ground` that of the folder `list` names. Returns 0 nothing was chosen, 1 it
   was done, 2 renaming, 3 deleting, 4 opening: these the window does better itself. `verb` runs that without any menu. */
uint32_t vn_menu(HWND h, const WCHAR *list, uint32_t ground, int32_t x, int32_t y, uint32_t more, const char *verb) {
    IContextMenu *menu = NULL;
    uint32_t did = 0;
    if (ground) {
        IShellItem *item = NULL;
        IShellFolder *folder = NULL;
        if (FAILED(SHCreateItemFromParsingName(list, NULL, &IID_IShellItem, (void **)&item))) return 0;
        if (SUCCEEDED(IShellItem_BindToHandler(item, NULL, &BHID_SFObject, &IID_IShellFolder, (void **)&folder))) { IShellFolder_CreateViewObject(folder, h, &IID_IContextMenu, (void **)&menu); IShellFolder_Release(folder); }
        IShellItem_Release(item);
    } else {
        IShellItemArray *a = gather(list);
        if (!a) return 0;
        IShellItemArray_BindToHandler(a, NULL, &BHID_SFUIObject, &IID_IContextMenu, (void **)&menu);
        IShellItemArray_Release(a);
    }
    if (!menu) return 0;
    HMENU m = CreatePopupMenu();
    if (SUCCEEDED(IContextMenu_QueryContextMenu(menu, m, 0, 1, 0x7FFF, CMF_NORMAL | CMF_CANRENAME | (more ? CMF_EXTENDEDVERBS : 0)))) {
        CMINVOKECOMMANDINFOEX run = { sizeof run };
        run.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
        run.hwnd = h;
        run.nShow = SW_SHOWNORMAL;
        run.ptInvoke.x = x;
        run.ptInvoke.y = y;
        if (verb) { run.lpVerb = verb; if (SUCCEEDED(IContextMenu_InvokeCommand(menu, (CMINVOKECOMMANDINFO *)&run))) did = 1; }
        else {
            IContextMenu_QueryInterface(menu, &IID_IContextMenu3, (void **)&menu3);
            if (!menu3) IContextMenu_QueryInterface(menu, &IID_IContextMenu2, (void **)&menu2);
            UINT id = (UINT)TrackPopupMenuEx(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, h, NULL);
            if (menu3) IContextMenu3_Release(menu3);
            if (menu2) IContextMenu2_Release(menu2);
            menu3 = NULL;
            menu2 = NULL;
            if (id) {
                WCHAR name[64];
                name[0] = 0;
                IContextMenu_GetCommandString(menu, id - 1, GCS_VERBW, NULL, (char *)name, 64);
                if (!ground && lstrcmpiW(name, L"rename") == 0) did = 2;
                else if (!ground && lstrcmpiW(name, L"delete") == 0) did = 3;
                else if (!ground && lstrcmpiW(name, L"open") == 0) did = 4;
                else {
                    run.lpVerb = MAKEINTRESOURCEA(id - 1);
                    run.lpVerbW = MAKEINTRESOURCEW(id - 1);
                    IContextMenu_InvokeCommand(menu, (CMINVOKECOMMANDINFO *)&run);
                    did = 1;
                }
            }
        }
    }
    DestroyMenu(m);
    IContextMenu_Release(menu);
    return did;
}

/* ---- dragging ---- */

typedef struct { IDropSource face; LONG refs; DWORD button; } Source;
static HRESULT STDMETHODCALLTYPE source_ask(IDropSource *me, REFIID id, void **out) {
    if (same_id(id, &IID_IUnknown) || same_id(id, &IID_IDropSource)) { *out = me; IDropSource_AddRef(me); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE source_hold(IDropSource *me) { return InterlockedIncrement(&((Source *)me)->refs); }
static ULONG STDMETHODCALLTYPE source_drop(IDropSource *me) { return InterlockedDecrement(&((Source *)me)->refs); }
static HRESULT STDMETHODCALLTYPE source_go_on(IDropSource *me, BOOL esc, DWORD keys) { return esc ? DRAGDROP_S_CANCEL : keys & ((Source *)me)->button ? S_OK : DRAGDROP_S_DROP; }
static HRESULT STDMETHODCALLTYPE source_shape(IDropSource *me, DWORD effect) { return DRAGDROP_S_USEDEFAULTCURSORS; }
static IDropSourceVtbl source_table = { source_ask, source_hold, source_drop, source_go_on, source_shape };

/* Drags files until they are let go. Returns what became of them: 0 nothing, 1 copied, 2 moved, 4 linked. */
uint32_t vn_drag(const WCHAR *list, uint32_t right) {
    IShellItemArray *a = gather(list);
    IDataObject *data = NULL;
    DWORD effect = 0;
    Source source = { { &source_table }, 1, right ? MK_RBUTTON : MK_LBUTTON };
    if (!a) return 0;
    if (SUCCEEDED(IShellItemArray_BindToHandler(a, NULL, &BHID_DataObject, &IID_IDataObject, (void **)&data))) {
        if (DoDragDrop(data, &source.face, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &effect) != DRAGDROP_S_DROP) effect = 0;
        IDataObject_Release(data);
    }
    IShellItemArray_Release(a);
    return effect;
}

/* What the window is told while something is dragged over it, by message `ask`: which step (0 enters or moves, 1 leaves, 2 let
   go), and this. It answers with what would become of it. */
typedef struct { int32_t x, y; uint32_t keys, allowed; const WCHAR *list; uint32_t len; } Over;
typedef struct { IDropTarget face; LONG refs; HWND window; uint32_t ask; WCHAR *list; uint32_t len; uint32_t right; } Target;

static void forget(Target *t) { if (t->list) CoTaskMemFree(t->list); t->list = NULL; t->len = 0; }

static void learn(Target *t, IDataObject *data) {
    FORMATETC want = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM got;
    forget(t);
    if (FAILED(IDataObject_GetData(data, &want, &got))) return;
    HDROP drop = (HDROP)got.hGlobal;
    UINT n = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
    uint32_t len = 1;
    for (UINT i = 0; i < n; i++) len += DragQueryFileW(drop, i, NULL, 0) + 1;
    t->list = (WCHAR *)CoTaskMemAlloc(len * sizeof(WCHAR));
    if (t->list) {
        uint32_t at = 0;
        for (UINT i = 0; i < n; i++) at += DragQueryFileW(drop, i, t->list + at, len - at) + 1;
        t->list[at] = 0;
        t->len = at;
    }
    ReleaseStgMedium(&got);
}

static DWORD tell(Target *t, WPARAM step, DWORD keys, POINTL at, DWORD allowed) {
    Over o = { at.x, at.y, keys | (t->right ? 0x100 : 0), allowed, t->list, t->len };
    return t->list ? (DWORD)SendMessageW(t->window, t->ask, step, (LPARAM)&o) : 0;
}

static HRESULT STDMETHODCALLTYPE target_ask(IDropTarget *me, REFIID id, void **out) {
    if (same_id(id, &IID_IUnknown) || same_id(id, &IID_IDropTarget)) { *out = me; IDropTarget_AddRef(me); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE target_hold(IDropTarget *me) { return InterlockedIncrement(&((Target *)me)->refs); }
static ULONG STDMETHODCALLTYPE target_drop(IDropTarget *me) { return InterlockedDecrement(&((Target *)me)->refs); }
static HRESULT STDMETHODCALLTYPE target_enters(IDropTarget *me, IDataObject *data, DWORD keys, POINTL at, DWORD *effect) {
    Target *t = (Target *)me;
    learn(t, data);
    t->right = keys & MK_RBUTTON;
    *effect = tell(t, 0, keys, at, *effect);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE target_moves(IDropTarget *me, DWORD keys, POINTL at, DWORD *effect) { *effect = tell((Target *)me, 0, keys, at, *effect); return S_OK; }
static HRESULT STDMETHODCALLTYPE target_leaves(IDropTarget *me) { POINTL none = { 0, 0 }; tell((Target *)me, 1, 0, none, 0); forget((Target *)me); return S_OK; }
static HRESULT STDMETHODCALLTYPE target_lets_go(IDropTarget *me, IDataObject *data, DWORD keys, POINTL at, DWORD *effect) {
    Target *t = (Target *)me;
    DWORD did = tell(t, 2, keys, at, *effect);
    /* The window moves files itself: whoever gave them must not delete them as well. */
    *effect = did == DROPEFFECT_MOVE ? DROPEFFECT_NONE : did;
    forget(t);
    return S_OK;
}
static IDropTargetVtbl target_table = { target_ask, target_hold, target_drop, target_enters, target_moves, target_leaves, target_lets_go };
static Target target = { { &target_table }, 1 };

int32_t vn_welcome(HWND h, uint32_t ask) {
    if (FAILED(OleInitialize(NULL))) return 0;
    target.window = h;
    target.ask = ask;
    return SUCCEEDED(RegisterDragDrop(h, &target.face));
}

/* ---- odds and ends ---- */

/* 0 Desktop, 1 Downloads, 2 Documents, 3 Pictures, 4 Music, 5 Videos, 6 Recent, 7 OneDrive. Returns its length. */
uint32_t vn_known(uint32_t which, WCHAR *out, uint32_t most) {
    static const KNOWNFOLDERID *ids[] = { &FOLDERID_Desktop, &FOLDERID_Downloads, &FOLDERID_Documents, &FOLDERID_Pictures, &FOLDERID_Music, &FOLDERID_Videos, &FOLDERID_Recent, &FOLDERID_SkyDrive };
    WCHAR *p = NULL;
    uint32_t n = 0;
    if (SUCCEEDED(SHGetKnownFolderPath(ids[which], KF_FLAG_DONT_VERIFY, NULL, &p))) n = copy_text(out, most, p);
    CoTaskMemFree(p);
    return n;
}

/* Where a shortcut leads. Asks nobody and looks for nothing that has moved. */
uint32_t vn_leads(const WCHAR *link, WCHAR *out, uint32_t most) {
    IShellLinkW *l = NULL;
    IPersistFile *f = NULL;
    uint32_t n = 0;
    out[0] = 0;
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&l))) return 0;
    if (SUCCEEDED(IShellLinkW_QueryInterface(l, &IID_IPersistFile, (void **)&f))) {
        if (SUCCEEDED(IPersistFile_Load(f, link, STGM_READ | STGM_SHARE_DENY_NONE)) && IShellLinkW_GetPath(l, out, (int)most, NULL, 0) == S_OK) n = text_len(out);
        IPersistFile_Release(f);
    }
    IShellLinkW_Release(l);
    return n;
}

int32_t vn_link(const WCHAR *to, const WCHAR *words, const WCHAR *link) {
    IShellLinkW *l = NULL;
    IPersistFile *f = NULL;
    WCHAR dir[MAX_PATH * 4];
    HRESULT hr = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&l);
    if (FAILED(hr)) return hr;
    IShellLinkW_SetPath(l, to);
    if (words && *words) IShellLinkW_SetArguments(l, words);
    uint32_t n = copy_text(dir, MAX_PATH * 4, to);
    while (n && dir[n - 1] != '\\') n--;
    if (n > 1) { dir[n - (n > 3)] = 0; IShellLinkW_SetWorkingDirectory(l, dir); }
    hr = IShellLinkW_QueryInterface(l, &IID_IPersistFile, (void **)&f);
    if (SUCCEEDED(hr)) { hr = IPersistFile_Save(f, link, TRUE); IPersistFile_Release(f); }
    IShellLinkW_Release(l);
    return hr;
}

/* Asks for a folder, or with `files` for a file. Returns its length. */
uint32_t vn_pick(HWND h, uint32_t files, WCHAR *out, uint32_t most) {
    IFileOpenDialog *d = NULL;
    IShellItem *item = NULL;
    WCHAR *p = NULL;
    uint32_t n = 0;
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d))) return 0;
    IFileOpenDialog_SetOptions(d, FOS_FORCEFILESYSTEM | (files ? 0 : FOS_PICKFOLDERS));
    if (SUCCEEDED(IFileOpenDialog_Show(d, h)) && SUCCEEDED(IFileOpenDialog_GetResult(d, &item))) {
        if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &p))) { n = copy_text(out, most, p); CoTaskMemFree(p); }
        IShellItem_Release(item);
    }
    IFileOpenDialog_Release(d);
    return n;
}

/* What Windows knows about a file, as it writes it: 0 how large a picture is, 1 how long something plays, 2 a film's width,
   3 its height, 4 who wrote it, 5 its title, 6 what company made it, 7 its version. */
uint32_t vn_told(const WCHAR *path, uint32_t which, WCHAR *out, uint32_t most) {
    static const PROPERTYKEY *keys[] = { &PKEY_Image_Dimensions, &PKEY_Media_Duration, &PKEY_Video_FrameWidth, &PKEY_Video_FrameHeight, &PKEY_Author, &PKEY_Title, &PKEY_Company, &PKEY_FileVersion };
    IShellItem2 *i = NULL;
    PROPVARIANT v;
    uint32_t n = 0;
    out[0] = 0;
    if (FAILED(SHCreateItemFromParsingName(path, NULL, &IID_IShellItem2, (void **)&i))) return 0;
    PropVariantInit(&v);
    if (SUCCEEDED(IShellItem2_GetProperty(i, keys[which], &v)) && v.vt != VT_EMPTY && SUCCEEDED(PSFormatForDisplay(keys[which], &v, PDFF_DEFAULT, out, most))) n = text_len(out);
    PropVariantClear(&v);
    IShellItem2_Release(i);
    return n;
}

/* Writes a picture as a PNG file. */
int32_t vn_png(uint64_t picture, const WCHAR *path) {
    IWICImagingFactory *f = NULL;
    IWICBitmap *b = NULL;
    IWICStream *s = NULL;
    IWICBitmapEncoder *e = NULL;
    IWICBitmapFrameEncode *p = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateBitmapFromHBITMAP(f, (HBITMAP)picture, NULL, WICBitmapIgnoreAlpha, &b);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateStream(f, &s);
    if (SUCCEEDED(hr)) hr = IWICStream_InitializeFromFilename(s, path, GENERIC_WRITE);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateEncoder(f, &GUID_ContainerFormatPng, NULL, &e);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_Initialize(e, (IStream *)s, WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_CreateNewFrame(e, &p, NULL);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_Initialize(p, NULL);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_WriteSource(p, (IWICBitmapSource *)b, NULL);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_Commit(p);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_Commit(e);
    if (p) IWICBitmapFrameEncode_Release(p);
    if (e) IWICBitmapEncoder_Release(e);
    if (s) IWICStream_Release(s);
    if (b) IWICBitmap_Release(b);
    if (f) IWICImagingFactory_Release(f);
    return hr;
}

/* Whether Windows asks before something goes to the bin; 0 or 1 changes it, anything else only looks. */
uint32_t vn_bin_asks(uint32_t set) {
    SHELLSTATEW st;
    ZeroMemory(&st, sizeof st);
    if (set < 2) { st.fNoConfirmRecycle = !set; SHGetSetSettings((SHELLSTATEA *)&st, SSF_NOCONFIRMRECYCLE, TRUE); return set; }
    SHGetSetSettings((SHELLSTATEA *)&st, SSF_NOCONFIRMRECYCLE, FALSE);
    return !st.fNoConfirmRecycle;
}

/* Tells Windows that a folder changed, or everything did. */
void vn_changed(const WCHAR *folder) { SHChangeNotify(folder ? SHCNE_UPDATEDIR : SHCNE_ASSOCCHANGED, SHCNF_PATHW | SHCNF_FLUSHNOWAIT, folder, NULL); }

/* Empties the bin of all drives, without asking and without a window. */
int32_t vn_empty_bin(HWND h) { return SHEmptyRecycleBinW(h, NULL, SHERB_NOCONFIRMATION | SHERB_NOSOUND); }

/* Whoever packs into a pipe fills the last block with zeros. An archive ends where its list does. */
void vn_trim_zip(HANDLE file) {
    LARGE_INTEGER size, at;
    static uint8_t end[16384];
    DWORD got = 0;
    if (!GetFileSizeEx(file, &size)) return;
    at.QuadPart = size.QuadPart > (LONGLONG)sizeof end ? size.QuadPart - (LONGLONG)sizeof end : 0;
    if (!SetFilePointerEx(file, at, NULL, FILE_BEGIN) || !ReadFile(file, end, sizeof end, &got, NULL)) return;
    for (int i = (int)got - 22; i >= 0; i--) if (end[i] == 'P' && end[i + 1] == 'K' && end[i + 2] == 5 && end[i + 3] == 6 && !end[i + 20] && !end[i + 21]) {
        at.QuadPart += i + 22;
        if (SetFilePointerEx(file, at, NULL, FILE_BEGIN)) SetEndOfFile(file);
        return;
    }
}

/* ---- desktop (lair) helpers ---- */

typedef struct { int32_t *out; int32_t count; int32_t max_n; } MonList;

static BOOL CALLBACK vn_mon_cb(HMONITOR hm, HDC dc, LPRECT rc, LPARAM lp) {
    (void)dc; (void)rc;
    MonList *ml = (MonList *)lp;
    if (ml->count >= ml->max_n) return FALSE;
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hm, &mi)) {
        int32_t *p = ml->out + ml->count * 4;
        p[0] = mi.rcWork.left; p[1] = mi.rcWork.top; p[2] = mi.rcWork.right; p[3] = mi.rcWork.bottom;
        ml->count++;
    }
    return TRUE;
}

int32_t vn_monitors(int32_t *out, int32_t max_n) {
    MonList ml = { out, 0, max_n };
    EnumDisplayMonitors(NULL, NULL, vn_mon_cb, (LPARAM)&ml);
    return ml.count;
}

extern LRESULT CALLBACK vn_desk_proc(HWND h, UINT m, WPARAM w, LPARAM l);

uint64_t vn_desk_window(int32_t x, int32_t y, int32_t w, int32_t h) {
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = vn_desk_proc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = L"Progman";
    RegisterClassW(&wc);
    HWND hw = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"Progman", L"rs-desktop",
        WS_POPUP | WS_CLIPCHILDREN, x, y, w, h, NULL, NULL, hi, NULL);
    if (hw) SetWindowPos(hw, HWND_BOTTOM, x, y, w, h, SWP_NOACTIVATE);
    return (uint64_t)hw;
}

void vn_draw_icon(uint64_t dc, uint64_t icon, int32_t x, int32_t y, int32_t sz) {
    if (dc && icon) DrawIconEx((HDC)dc, x, y, (HICON)icon, sz, sz, 0, NULL, DI_NORMAL);
}

/* Decodes a wallpaper image (or current registry wallpaper if wp_in is NULL) via WIC into a 32-bpp DIB HBITMAP. */
uint64_t vn_wallpaper_path(const WCHAR *wp_in, int32_t tw, int32_t th) {
    if (tw <= 0 || th <= 0) return 0;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    WCHAR wp[MAX_PATH * 2];
    const WCHAR *src = wp_in;
    if (!src || !src[0]) {
        DWORD len = sizeof(wp);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"WallPaper", RRF_RT_REG_SZ, NULL, wp, &len) != 0 || !wp[0]) return 0;
        src = wp;
    }
    IWICImagingFactory *f = NULL;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *frm = NULL;
    IWICBitmapScaler *scl = NULL;
    IWICFormatConverter *conv = NULL;
    HBITMAP bmp = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateDecoderFromFilename(f, src, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec);
    if (SUCCEEDED(hr)) hr = IWICBitmapDecoder_GetFrame(dec, 0, &frm);
    UINT sw = 0, sh = 0;
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameDecode_GetSize(frm, &sw, &sh);
    if (SUCCEEDED(hr) && sw > 0 && sh > 0) {
        double sx = (double)tw / (double)sw;
        double sy = (double)th / (double)sh;
        double sc = sx > sy ? sx : sy;
        UINT nw = (UINT)(sw * sc + 0.5); if (nw < (UINT)tw) nw = (UINT)tw;
        UINT nh = (UINT)(sh * sc + 0.5); if (nh < (UINT)th) nh = (UINT)th;
        hr = IWICImagingFactory_CreateBitmapScaler(f, &scl);
        if (SUCCEEDED(hr)) hr = IWICBitmapScaler_Initialize(scl, (IWICBitmapSource *)frm, nw, nh, WICBitmapInterpolationModeFant);
        if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateFormatConverter(f, &conv);
        if (SUCCEEDED(hr)) hr = IWICFormatConverter_Initialize(conv, (IWICBitmapSource *)scl, &GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
        if (SUCCEEDED(hr)) {
            BITMAPINFO bi;
            ZeroMemory(&bi, sizeof(bi));
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = tw;
            bi.bmiHeader.biHeight = -th;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            void *bits = NULL;
            bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
            if (bmp && bits) {
                WICRect rc = { (INT)((nw - (UINT)tw) / 2), (INT)((nh - (UINT)th) / 2), tw, th };
                if (FAILED(IWICFormatConverter_CopyPixels(conv, &rc, (UINT)tw * 4, (UINT)tw * (UINT)th * 4, (BYTE *)bits))) {
                    DeleteObject(bmp);
                    bmp = NULL;
                }
            }
        }
    }
    if (conv) IWICFormatConverter_Release(conv);
    if (scl) IWICBitmapScaler_Release(scl);
    if (frm) IWICBitmapFrameDecode_Release(frm);
    if (dec) IWICBitmapDecoder_Release(dec);
    if (f) IWICImagingFactory_Release(f);
    return (uint64_t)bmp;
}

uint64_t vn_wallpaper(int32_t tw, int32_t th) { return vn_wallpaper_path(NULL, tw, th); }

typedef struct { HWND h; int32_t w; int32_t h_px; WCHAR path[MAX_PATH * 2]; } WpJob;

static DWORD WINAPI vn_wp_thread(LPVOID arg) {
    WpJob *job = (WpJob *)arg;
    uint64_t bmp = vn_wallpaper_path(job->path[0] ? job->path : NULL, job->w, job->h_px);
    if (bmp && IsWindow(job->h)) {
        if (!PostMessageW(job->h, WM_USER + 50, (WPARAM)bmp, 0)) DeleteObject((HGDIOBJ)bmp);
    } else if (bmp) {
        DeleteObject((HGDIOBJ)bmp);
    }
    HeapFree(GetProcessHeap(), 0, job);
    return 0;
}

void vn_wallpaper_async(uint64_t hwnd, const WCHAR *path, int32_t tw, int32_t th) {
    WpJob *job = (WpJob *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WpJob));
    if (!job) return;
    job->h = (HWND)(uintptr_t)hwnd;
    job->w = tw;
    job->h_px = th;
    if (path) {
        int i = 0;
        while (path[i] && i < MAX_PATH * 2 - 1) { job->path[i] = path[i]; i++; }
        job->path[i] = 0;
    }
    HANDLE thd = CreateThread(NULL, 0, vn_wp_thread, job, 0, NULL);
    if (thd) CloseHandle(thd); else HeapFree(GetProcessHeap(), 0, job);
}

static int vn_starts_ci(const WCHAR *s, const WCHAR *pre) {
    while (*pre) {
        WCHAR a = *s++, b = *pre++;
        if (a >= L'A' && a <= L'Z') a += 32;
        if (b >= L'A' && b <= L'Z') b += 32;
        if (a != b) return 0;
    }
    return 1;
}

static int vn_contains_ci(const WCHAR *s, const WCHAR *needle) {
    size_t nlen = text_len(needle);
    if (nlen == 0) return 1;
    for (const WCHAR *p = s; *p; p++) {
        if (vn_starts_ci(p, needle)) return 1;
    }
    return 0;
}

/* Forward non-filesystem Windows shell namespaces (Control Panel, Printers, Network Connections, Fonts, etc.)
 * back to Windows Explorer via the untouched `explore` verb with a loop guard, while letting Vena handle
 * This PC and Recycle Bin itself. Returns 1 if forwarded (caller should exit immediately), 0 otherwise. */
int32_t vn_forward_namespace(void) {
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 0;
    for (int i = 1; i < argc; i++) {
        if (lstrcmpiW(argv[i], L"--desktop") == 0 || lstrcmpiW(argv[i], L"--bin") == 0) {
            LocalFree(argv);
            return 0;
        }
    }
    int32_t forwarded = 0;
    for (int i = 1; i < argc; i++) {
        const WCHAR *raw = argv[i];
        /* Handle `/e,::{...}` or `,::{...}` forms by taking the segment after the last comma. */
        const WCHAR *t = raw;
        for (const WCHAR *p = raw; *p; p++) {
            if (*p == L',') t = p + 1;
        }
        while (*t == L'"' || *t == L' ') t++;
        if (!vn_starts_ci(t, L"::{") && !vn_starts_ci(t, L"shell:")) continue;
        /* Keep This PC and Recycle Bin in Vena. */
        if (vn_contains_ci(t, L"20d04fe0-3aea-1069-a2d8-08002b30309d") ||
            vn_contains_ci(t, L"mycomputerfolder") ||
            vn_contains_ci(t, L"645ff040-5081-101b-9f08-00aa002f954e") ||
            vn_contains_ci(t, L"recyclebinfolder")) {
            continue;
        }
        WCHAR hop[16] = {0};
        if (GetEnvironmentVariableW(L"VENA_NS_HOP", hop, 16) == 0) {
            WCHAR addr[1024];
            size_t tlen = text_len(t);
            while (tlen > 0 && (t[tlen - 1] == L'"' || t[tlen - 1] == L' ')) tlen--;
            if (tlen > 0 && tlen < 960) {
                size_t pos = 0;
                if (vn_starts_ci(t, L"::")) {
                    const WCHAR *pfx = L"shell:";
                    while (*pfx) addr[pos++] = *pfx++;
                }
                for (size_t k = 0; k < tlen; k++) addr[pos++] = t[k];
                addr[pos] = 0;
                SetEnvironmentVariableW(L"VENA_NS_HOP", L"1");
                SHELLEXECUTEINFOW sei;
                ZeroMemory(&sei, sizeof(sei));
                sei.cbSize = sizeof(sei);
                sei.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
                sei.lpVerb = L"explore";
                sei.lpFile = addr;
                sei.nShow = SW_SHOWNORMAL;
                ShellExecuteExW(&sei);
            }
        }
        forwarded = 1;
        break;
    }
    LocalFree(argv);
    return forwarded;
}
