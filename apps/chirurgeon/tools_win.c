#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <propidl.h>
#include <setupapi.h>
#include <winioctl.h>
#include <aclapi.h>
#include <sddl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
   1. EVENTS (wevtapi.dll loaded dynamically: EvtQuery/EvtNext/EvtRender/EvtFormatMessage)
   ============================================================================ */

typedef HANDLE EVT_HANDLE;
typedef EVT_HANDLE (WINAPI *pfn_EvtQuery)(EVT_HANDLE, LPCWSTR, LPCWSTR, DWORD);
typedef BOOL (WINAPI *pfn_EvtNext)(EVT_HANDLE, DWORD, EVT_HANDLE *, DWORD, DWORD, PDWORD);
typedef BOOL (WINAPI *pfn_EvtRender)(EVT_HANDLE, EVT_HANDLE, DWORD, DWORD, PVOID, PDWORD, PDWORD);
typedef EVT_HANDLE (WINAPI *pfn_EvtOpenPublisherMetadata)(EVT_HANDLE, LPCWSTR, LPCWSTR, LCID, DWORD);
typedef BOOL (WINAPI *pfn_EvtFormatMessage)(EVT_HANDLE, EVT_HANDLE, DWORD, DWORD, PVOID, DWORD, DWORD, LPWSTR, PDWORD);
typedef BOOL (WINAPI *pfn_EvtClose)(EVT_HANDLE);

static HMODULE g_wevt = NULL;
static pfn_EvtQuery fn_EvtQuery = NULL;
static pfn_EvtNext fn_EvtNext = NULL;
static pfn_EvtRender fn_EvtRender = NULL;
static pfn_EvtOpenPublisherMetadata fn_EvtOpenPub = NULL;
static pfn_EvtFormatMessage fn_EvtFmt = NULL;
static pfn_EvtClose fn_EvtClose = NULL;

static int load_wevt(void) {
    if (fn_EvtQuery) return 1;
    g_wevt = LoadLibraryExW(L"wevtapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!g_wevt) return 0;
    fn_EvtQuery = (pfn_EvtQuery)GetProcAddress(g_wevt, "EvtQuery");
    fn_EvtNext = (pfn_EvtNext)GetProcAddress(g_wevt, "EvtNext");
    fn_EvtRender = (pfn_EvtRender)GetProcAddress(g_wevt, "EvtRender");
    fn_EvtOpenPub = (pfn_EvtOpenPublisherMetadata)GetProcAddress(g_wevt, "EvtOpenPublisherMetadata");
    fn_EvtFmt = (pfn_EvtFormatMessage)GetProcAddress(g_wevt, "EvtFormatMessage");
    fn_EvtClose = (pfn_EvtClose)GetProcAddress(g_wevt, "EvtClose");
    return fn_EvtQuery && fn_EvtNext && fn_EvtRender && fn_EvtOpenPub && fn_EvtFmt && fn_EvtClose;
}

typedef struct {
    uint32_t level;
    uint32_t event_id;
    wchar_t time[32];
    wchar_t source[96];
    wchar_t message[512];
} ChirEventRow;

static void extract_xml_tag(const wchar_t *xml, const wchar_t *open_tag, const wchar_t *close_tag, wchar_t *out, int cap) {
    out[0] = 0;
    const wchar_t *p = wcsstr(xml, open_tag);
    if (!p) return;
    p += wcslen(open_tag);
    /* If open_tag did not end with '>', skip attributes up to '>' */
    if (open_tag[wcslen(open_tag) - 1] != L'>') {
        const wchar_t *gt = wcschr(p, L'>');
        if (!gt) return;
        p = gt + 1;
    }
    const wchar_t *e = wcsstr(p, close_tag);
    if (!e) return;
    int n = (int)(e - p);
    if (n >= cap) n = cap - 1;
    if (n > 0) wcsncpy(out, p, (size_t)n);
    out[n > 0 ? n : 0] = 0;
}

static void extract_xml_attr(const wchar_t *xml, const wchar_t *tag, const wchar_t *attr, wchar_t *out, int cap) {
    out[0] = 0;
    const wchar_t *p = wcsstr(xml, tag);
    if (!p) return;
    const wchar_t *gt = wcschr(p, L'>');
    if (!gt) return;
    const wchar_t *a = wcsstr(p, attr);
    if (!a || a > gt) return;
    a += wcslen(attr);
    const wchar_t *e = wcschr(a, L'\'');
    if (!e || e > gt) e = wcschr(a, L'"');
    if (!e || e > gt) return;
    int n = (int)(e - a);
    if (n >= cap) n = cap - 1;
    if (n > 0) wcsncpy(out, a, (size_t)n);
    out[n > 0 ? n : 0] = 0;
}

static void utc_iso_to_local(const wchar_t *iso, wchar_t *out, int cap) {
    unsigned y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
    if (swscanf(iso, L"%u-%u-%uT%u:%u:%u", &y, &mo, &d, &h, &mi, &s) != 6) {
        wcsncpy(out, iso, (size_t)(cap - 1));
        out[cap - 1] = 0;
        return;
    }
    SYSTEMTIME utc = {0}, loc = {0};
    utc.wYear = (WORD)y; utc.wMonth = (WORD)mo; utc.wDay = (WORD)d;
    utc.wHour = (WORD)h; utc.wMinute = (WORD)mi; utc.wSecond = (WORD)s;
    if (SystemTimeToTzSpecificLocalTime(NULL, &utc, &loc)) {
        swprintf(out, (size_t)cap, L"%04u-%02u-%02u %02u:%02u:%02u", loc.wYear, loc.wMonth, loc.wDay, loc.wHour, loc.wMinute, loc.wSecond);
    } else {
        swprintf(out, (size_t)cap, L"%04u-%02u-%02u %02u:%02u:%02u", y, mo, d, h, mi, s);
    }
}

/* Queries up to max_rows events from a channel name (is_file=0) or saved .evtx file (is_file=1).
   Writes tab-separated UTF-16 lines: "LEVEL\tID\tTIME\tSOURCE\tMESSAGE\n" into out_w (cap in UTF-16 units). */
int32_t chir_ev_query(const uint16_t *path, int32_t is_file, int32_t max_rows, uint16_t *out_w, int32_t cap_w) {
    if (!path || !out_w || cap_w < 64 || !load_wevt()) return -1;
    DWORD flags = (is_file ? 2 : 1) | 0x200; /* EvtQueryFilePath(2) / ChannelPath(1) | ReverseDirection */
    EVT_HANDLE q = fn_EvtQuery(NULL, (LPCWSTR)path, L"*", flags);
    if (!q) return -2;

    /* Small publisher metadata cache (up to 16 providers) */
    wchar_t pub_names[16][96];
    EVT_HANDLE pub_handles[16];
    int pub_count = 0;
    memset(pub_handles, 0, sizeof(pub_handles));

    wchar_t *xml = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, 16384 * sizeof(wchar_t));
    wchar_t *msg = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, 2048 * sizeof(wchar_t));
    int32_t pos = 0;
    int32_t total = 0;
    if (max_rows > 120) max_rows = 120;

    while (total < max_rows) {
        EVT_HANDLE evs[16];
        DWORD ret = 0;
        if (!fn_EvtNext(q, 16, evs, 2000, 0, &ret) || ret == 0) break;
        for (DWORD i = 0; i < ret && total < max_rows; i++) {
            DWORD used = 0, prop_cnt = 0;
            if (xml && fn_EvtRender(NULL, evs[i], 1 /* EvtRenderEventXml */, 16384 * sizeof(wchar_t), xml, &used, &prop_cnt)) {
                wchar_t lvl_s[16], id_s[16], tm_raw[40], tm_loc[32], src[96];
                extract_xml_tag(xml, L"<Level>", L"</Level>", lvl_s, 16);
                extract_xml_tag(xml, L"<EventID", L"</EventID>", id_s, 16);
                extract_xml_attr(xml, L"<TimeCreated", L"SystemTime='", tm_raw, 40);
                if (!tm_raw[0]) extract_xml_attr(xml, L"<TimeCreated", L"SystemTime=\"", tm_raw, 40);
                extract_xml_attr(xml, L"<Provider", L"Name='", src, 96);
                if (!src[0]) extract_xml_attr(xml, L"<Provider", L"Name=\"", src, 96);

                int lvl = lvl_s[0] ? _wtoi(lvl_s) : 4;
                if (lvl < 1 || lvl > 5) lvl = 4;
                int eid = id_s[0] ? _wtoi(id_s) : 0;
                utc_iso_to_local(tm_raw, tm_loc, 32);

                /* Publisher message formatting via EvtFormatMessage */
                if (msg) msg[0] = 0;
                if (msg && src[0]) {
                    EVT_HANDLE meta = NULL;
                    int found = -1;
                    for (int p = 0; p < pub_count; p++) {
                        if (wcscmp(pub_names[p], src) == 0) { found = p; meta = pub_handles[p]; break; }
                    }
                    if (found < 0) {
                        meta = fn_EvtOpenPub(NULL, src, NULL, 0, 0);
                        if (pub_count < 16) {
                            wcsncpy(pub_names[pub_count], src, 95);
                            pub_names[pub_count][95] = 0;
                            pub_handles[pub_count] = meta;
                            pub_count++;
                        }
                    }
                    if (meta) {
                        DWORD m_used = 0;
                        fn_EvtFmt(meta, evs[i], 0, 0, NULL, 1 /* EvtFormatMessageEvent */, 2047, msg, &m_used);
                        if (found < 0 && pub_count >= 16) fn_EvtClose(meta);
                    }
                }
                /* Clean tabs/newlines from message so row stays single-line TSV */
                if (msg) {
                    for (int k = 0; msg[k]; k++) {
                        if (msg[k] == L'\t' || msg[k] == L'\r' || msg[k] == L'\n') msg[k] = L' ';
                    }
                    if (wcslen(msg) > 300) msg[300] = 0;
                }

                wchar_t rowbuf[512];
                int rn = swprintf(rowbuf, 512, L"%d\t%d\t%ls\t%ls\t%ls\n",
                                  lvl, eid, tm_loc, src[0] ? src : L"System", (msg && msg[0]) ? msg : L"");
                if (rn > 0 && pos + rn + 1 < cap_w) {
                    memcpy(out_w + pos, rowbuf, (size_t)rn * sizeof(wchar_t));
                    pos += rn;
                    total++;
                }
            }
            fn_EvtClose(evs[i]);
        }
    }

    for (int p = 0; p < pub_count; p++) {
        if (pub_handles[p]) fn_EvtClose(pub_handles[p]);
    }
    if (xml) HeapFree(GetProcessHeap(), 0, xml);
    if (msg) HeapFree(GetProcessHeap(), 0, msg);
    fn_EvtClose(q);
    out_w[pos] = 0;
    return pos;
}

/* ============================================================================
   2. DEVICES (SetupDi + Driver registry key + CM_Get_DevNode_Status)
   ============================================================================ */

typedef DWORD (WINAPI *pfn_CM_Get_DevNode_Status)(PULONG, PULONG, DWORD, ULONG);

static void reg_get_wstr(HKEY root, const wchar_t *sub, const wchar_t *val, wchar_t *out, int cap) {
    out[0] = 0;
    HKEY k = NULL;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &k) != ERROR_SUCCESS) return;
    DWORD cb = (DWORD)(cap * sizeof(wchar_t));
    DWORD ty = 0;
    if (RegQueryValueExW(k, val, NULL, &ty, (LPBYTE)out, &cb) != ERROR_SUCCESS || (ty != REG_SZ && ty != REG_EXPAND_SZ)) {
        out[0] = 0;
    } else {
        out[cap - 1] = 0;
    }
    RegCloseKey(k);
}

static void iso_driver_date(const wchar_t *in, wchar_t *out, int cap) {
    unsigned mo = 0, d = 0, y = 0;
    if (swscanf(in, L"%u-%u-%u", &mo, &d, &y) == 3) {
        swprintf(out, (size_t)cap, L"%04u-%02u-%02u", y, mo, d);
    } else {
        wcsncpy(out, in, (size_t)(cap - 1));
        out[cap - 1] = 0;
    }
}

/* Enumerates present PnP devices as TSV lines: "CLASS\tNAME\tMFG\tSTATUS\tDRIVER\tINSTANCE_ID\n" */
int32_t chir_dev_enum(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 128) return 0;
    HDEVINFO set = SetupDiGetClassDevsW(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) return 0;

    HMODULE cfg = LoadLibraryExW(L"cfgmgr32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    pfn_CM_Get_DevNode_Status fn_status = cfg ? (pfn_CM_Get_DevNode_Status)GetProcAddress(cfg, "CM_Get_DevNode_Status") : NULL;

    SP_DEVINFO_DATA info;
    int32_t pos = 0;
    for (DWORD idx = 0; idx < 400; idx++) {
        memset(&info, 0, sizeof(info));
        info.cbSize = sizeof(info);
        if (!SetupDiEnumDeviceInfo(set, idx, &info)) break;

        wchar_t name[160] = {0}, cls[64] = {0}, mfg[96] = {0}, drv_key[128] = {0}, inst[160] = {0};
        DWORD ty = 0;
        if (!SetupDiGetDeviceRegistryPropertyW(set, &info, SPDRP_FRIENDLYNAME, &ty, (PBYTE)name, sizeof(name) - 2, NULL) || !name[0]) {
            SetupDiGetDeviceRegistryPropertyW(set, &info, SPDRP_DEVICEDESC, &ty, (PBYTE)name, sizeof(name) - 2, NULL);
        }
        if (!name[0]) continue;
        SetupDiGetDeviceRegistryPropertyW(set, &info, SPDRP_CLASS, &ty, (PBYTE)cls, sizeof(cls) - 2, NULL);
        SetupDiGetDeviceRegistryPropertyW(set, &info, SPDRP_MFG, &ty, (PBYTE)mfg, sizeof(mfg) - 2, NULL);
        SetupDiGetDeviceRegistryPropertyW(set, &info, SPDRP_DRIVER, &ty, (PBYTE)drv_key, sizeof(drv_key) - 2, NULL);
        SetupDiGetDeviceInstanceIdW(set, &info, inst, 159, NULL);

        wchar_t status[32] = L"OK";
        if (fn_status) {
            ULONG st = 0, prob = 0;
            if (fn_status(&st, &prob, info.DevInst, 0) == 0 && prob != 0) {
                swprintf(status, 32, prob == 22 ? L"Disabled" : L"Problem %lu", (unsigned long)prob);
            }
        }

        wchar_t driver[192] = {0};
        if (drv_key[0]) {
            wchar_t full[256], prov[64], ver[48], dt[32], dt_iso[32];
            swprintf(full, 256, L"SYSTEM\\CurrentControlSet\\Control\\Class\\%ls", drv_key);
            reg_get_wstr(HKEY_LOCAL_MACHINE, full, L"ProviderName", prov, 64);
            reg_get_wstr(HKEY_LOCAL_MACHINE, full, L"DriverVersion", ver, 48);
            reg_get_wstr(HKEY_LOCAL_MACHINE, full, L"DriverDate", dt, 32);
            if (dt[0]) iso_driver_date(dt, dt_iso, 32); else dt_iso[0] = 0;
            if (prov[0] && ver[0] && dt_iso[0]) swprintf(driver, 192, L"%ls %ls (%ls)", prov, ver, dt_iso);
            else if (prov[0] && ver[0]) swprintf(driver, 192, L"%ls %ls", prov, ver);
            else if (ver[0]) wcsncpy(driver, ver, 191);
        }

        wchar_t row[640];
        int rn = swprintf(row, 640, L"%ls\t%ls\t%ls\t%ls\t%ls\t%ls\n",
                          cls[0] ? cls : L"Other", name, mfg[0] ? mfg : L"-", status, driver[0] ? driver : L"-", inst);
        if (rn > 0 && pos + rn + 1 < cap_w) {
            memcpy(out_w + pos, row, (size_t)rn * sizeof(wchar_t));
            pos += rn;
        }
    }
    if (cfg) FreeLibrary(cfg);
    SetupDiDestroyDeviceInfoList(set);
    out_w[pos] = 0;
    return pos;
}

/* ============================================================================
   3. REGISTRY (All value types, Permissions DACL, Search, .reg Backup before Delete)
   ============================================================================ */

static HKEY hive_from_id(uint32_t id) {
    switch (id) {
        case 0: return HKEY_CURRENT_USER;
        case 1: return HKEY_LOCAL_MACHINE;
        case 2: return HKEY_CLASSES_ROOT;
        case 3: return HKEY_USERS;
        default: return HKEY_CURRENT_USER;
    }
}

static const wchar_t *hive_full_name(uint32_t id) {
    switch (id) {
        case 0: return L"HKEY_CURRENT_USER";
        case 1: return L"HKEY_LOCAL_MACHINE";
        case 2: return L"HKEY_CLASSES_ROOT";
        case 3: return L"HKEY_USERS";
        default: return L"HKEY_CURRENT_USER";
    }
}

static const wchar_t *hive_sec_name(uint32_t id) {
    switch (id) {
        case 0: return L"CURRENT_USER";
        case 1: return L"MACHINE";
        case 2: return L"CLASSES_ROOT";
        case 3: return L"USERS";
        default: return L"CURRENT_USER";
    }
}

/* Lists subkeys ("K\tNAME\t\t\n") and values ("V\tNAME\tTYPE\tDATA\n") for all types (SZ, EXPAND_SZ, MULTI_SZ, DWORD, QWORD, BINARY). */
int32_t chir_reg_list(uint32_t hive_id, const uint16_t *sub, uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 128) return -1;
    HKEY k = NULL;
    const wchar_t *subw = (sub && sub[0]) ? (const wchar_t *)sub : NULL;
    if (RegOpenKeyExW(hive_from_id(hive_id), subw, 0, KEY_READ, &k) != ERROR_SUCCESS) return -1;

    int32_t pos = 0;
    wchar_t name[260];
    for (DWORD i = 0; i < 400; i++) {
        DWORD nlen = 256;
        if (RegEnumKeyExW(k, i, name, &nlen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        wchar_t row[300];
        int rn = swprintf(row, 300, L"K\t%ls\tKEY\t\n", name);
        if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, row, (size_t)rn * sizeof(wchar_t)); pos += rn; }
    }

    uint8_t data[1024];
    for (DWORD i = 0; i < 400; i++) {
        DWORD nlen = 256, ty = 0, dlen = sizeof(data) - 4;
        if (RegEnumValueW(k, i, name, &nlen, NULL, &ty, data, &dlen) != ERROR_SUCCESS) break;
        const wchar_t *tname = L"REG_NONE";
        wchar_t val[320] = {0};
        if (ty == REG_SZ || ty == REG_EXPAND_SZ) {
            tname = (ty == REG_SZ) ? L"REG_SZ" : L"REG_EXPAND_SZ";
            data[dlen] = 0; data[dlen + 1] = 0;
            wcsncpy(val, (const wchar_t *)data, 310);
        } else if (ty == REG_MULTI_SZ) {
            tname = L"REG_MULTI_SZ";
            const wchar_t *p = (const wchar_t *)data;
            const wchar_t *end = (const wchar_t *)(data + (dlen & ~1u));
            int vp = 0;
            while (p < end && *p && vp < 290) {
                if (vp > 0 && vp + 3 < 300) { val[vp++] = L' '; val[vp++] = L'|'; val[vp++] = L' '; }
                while (p < end && *p && vp < 300) val[vp++] = *p++;
                if (p < end) p++;
            }
            val[vp] = 0;
        } else if (ty == REG_DWORD && dlen >= 4) {
            tname = L"REG_DWORD";
            uint32_t v = 0; memcpy(&v, data, 4);
            swprintf(val, 320, L"0x%08x (%u)", v, v);
        } else if (ty == REG_QWORD && dlen >= 8) {
            tname = L"REG_QWORD";
            uint64_t v = 0; memcpy(&v, data, 8);
            swprintf(val, 320, L"0x%016llx (%llu)", (unsigned long long)v, (unsigned long long)v);
        } else {
            tname = (ty == REG_BINARY) ? L"REG_BINARY" : L"REG_OTHER";
            int vp = 0;
            DWORD show = dlen < 32 ? dlen : 32;
            for (DWORD b = 0; b < show && vp + 4 < 310; b++) {
                vp += swprintf(val + vp, (size_t)(310 - vp), b ? L" %02X" : L"%02X", data[b]);
            }
            if (dlen > 32) wcscat(val, L" ...");
        }
        for (int c = 0; val[c]; c++) if (val[c] == L'\t' || val[c] == L'\r' || val[c] == L'\n') val[c] = L' ';
        wchar_t row[640];
        int rn = swprintf(row, 640, L"V\t%ls\t%ls\t%ls\n", nlen ? name : L"(Default)", tname, val);
        if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, row, (size_t)rn * sizeof(wchar_t)); pos += rn; }
    }

    RegCloseKey(k);
    out_w[pos] = 0;
    return pos;
}

/* Reads real Windows DACL permissions for a registry key via GetNamedSecurityInfoW + LookupAccountSidW. */
int32_t chir_reg_perms(uint32_t hive_id, const uint16_t *sub, uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 64) return -1;
    wchar_t obj[512];
    if (sub && sub[0]) swprintf(obj, 512, L"%ls\\%ls", hive_sec_name(hive_id), (const wchar_t *)sub);
    else wcsncpy(obj, hive_sec_name(hive_id), 511);
    obj[511] = 0;

    PACL acl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    if (GetNamedSecurityInfoW(obj, SE_REGISTRY_KEY, DACL_SECURITY_INFORMATION, NULL, NULL, &acl, NULL, &sd) != ERROR_SUCCESS) {
        return -1;
    }
    int32_t pos = 0;
    if (acl) {
        for (WORD i = 0; i < acl->AceCount; i++) {
            LPVOID ace = NULL;
            if (!GetAce(acl, i, &ace)) continue;
            ACE_HEADER *hdr = (ACE_HEADER *)ace;
            if (hdr->AceType > 1) continue;
            ACCESS_ALLOWED_ACE *a = (ACCESS_ALLOWED_ACE *)ace;
            wchar_t acc[128] = L"?", dom[128] = L"";
            DWORD an = 128, dn = 128;
            SID_NAME_USE use = 0;
            LookupAccountSidW(NULL, (PSID)&a->SidStart, acc, &an, dom, &dn, &use);
            const wchar_t *rights = L"special rights";
            if ((a->Mask & KEY_ALL_ACCESS) == KEY_ALL_ACCESS || (a->Mask & GENERIC_ALL)) rights = L"full control";
            else if ((a->Mask & KEY_READ) == KEY_READ || (a->Mask & GENERIC_READ)) rights = L"read";
            const wchar_t *deny = (hdr->AceType == 1) ? L"DENY: " : L"";
            const wchar_t *inh = (hdr->AceFlags & INHERITED_ACE) ? L" (inherited)" : L"";
            wchar_t line[320];
            int rn = dom[0]
                ? swprintf(line, 320, L"%ls\\%ls: %ls%ls%ls\n", dom, acc, deny, rights, inh)
                : swprintf(line, 320, L"%ls: %ls%ls%ls\n", acc, deny, rights, inh);
            if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, line, (size_t)rn * sizeof(wchar_t)); pos += rn; }
        }
    }
    if (sd) LocalFree(sd);
    out_w[pos] = 0;
    return pos;
}

/* Writes a valid Windows Registry Editor Version 5.00 (.reg) backup of a key and its values BEFORE deletion. */
int32_t chir_reg_backup(uint32_t hive_id, const uint16_t *sub, const uint16_t *backup_path) {
    if (!sub || !sub[0] || !backup_path || !backup_path[0]) return 0;
    HKEY k = NULL;
    if (RegOpenKeyExW(hive_from_id(hive_id), (const wchar_t *)sub, 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;

    HANDLE hf = CreateFileW((const wchar_t *)backup_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) { RegCloseKey(k); return 0; }

    /* UTF-16 LE BOM + header + [HIVE\Sub] */
    uint16_t bom = 0xFEFF;
    DWORD nw = 0;
    WriteFile(hf, &bom, 2, &nw, NULL);
    wchar_t hdr[600];
    int hn = swprintf(hdr, 600, L"Windows Registry Editor Version 5.00\r\n\r\n[%ls\\%ls]\r\n", hive_full_name(hive_id), (const wchar_t *)sub);
    if (hn > 0) WriteFile(hf, hdr, (DWORD)(hn * sizeof(wchar_t)), &nw, NULL);

    wchar_t name[260];
    uint8_t data[2048];
    for (DWORD i = 0; i < 500; i++) {
        DWORD nlen = 256, ty = 0, dlen = sizeof(data) - 4;
        if (RegEnumValueW(k, i, name, &nlen, NULL, &ty, data, &dlen) != ERROR_SUCCESS) break;
        wchar_t line[1024];
        int ln = 0;
        if (nlen == 0) ln = swprintf(line, 1024, L"@=");
        else ln = swprintf(line, 1024, L"\"%ls\"=", name);
        if (ty == REG_SZ) {
            data[dlen] = 0; data[dlen + 1] = 0;
            ln += swprintf(line + ln, (size_t)(1024 - ln), L"\"%ls\"\r\n", (const wchar_t *)data);
        } else if (ty == REG_DWORD && dlen >= 4) {
            uint32_t v = 0; memcpy(&v, data, 4);
            ln += swprintf(line + ln, (size_t)(1024 - ln), L"dword:%08x\r\n", v);
        } else {
            ln += swprintf(line + ln, (size_t)(1024 - ln), L"hex(%x):", ty);
            DWORD lim = dlen < 200 ? dlen : 200;
            for (DWORD b = 0; b < lim && ln + 5 < 1018; b++) {
                ln += swprintf(line + ln, (size_t)(1024 - ln), b ? L",%02x" : L"%02x", data[b]);
            }
            ln += swprintf(line + ln, (size_t)(1024 - ln), L"\r\n");
        }
        if (ln > 0) WriteFile(hf, line, (DWORD)(ln * sizeof(wchar_t)), &nw, NULL);
    }
    FlushFileBuffers(hf);
    CloseHandle(hf);
    RegCloseKey(k);
    return 1;
}

int32_t chir_reg_set_val(uint32_t hive_id, const uint16_t *sub, const uint16_t *val_name, uint32_t ty, const uint8_t *data, uint32_t dlen) {
    if (!sub || !sub[0]) return 0;
    HKEY k = NULL;
    if (RegCreateKeyExW(hive_from_id(hive_id), (const wchar_t *)sub, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) != ERROR_SUCCESS) return 0;
    LONG r = RegSetValueExW(k, val_name ? (const wchar_t *)val_name : L"", 0, ty, data, dlen);
    RegCloseKey(k);
    return r == ERROR_SUCCESS ? 1 : 0;
}

int32_t chir_reg_delete_key_with_backup(uint32_t hive_id, const uint16_t *sub, const uint16_t *backup_path) {
    if (!chir_reg_backup(hive_id, sub, backup_path)) return 0;
    return RegDeleteTreeW(hive_from_id(hive_id), (const wchar_t *)sub) == ERROR_SUCCESS ? 1 : 0;
}

int32_t chir_reg_delete_val_with_backup(uint32_t hive_id, const uint16_t *sub, const uint16_t *val_name, const uint16_t *backup_path) {
    if (!sub || !sub[0] || !val_name || !chir_reg_backup(hive_id, sub, backup_path)) return 0;
    HKEY k = NULL;
    if (RegOpenKeyExW(hive_from_id(hive_id), (const wchar_t *)sub, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return 0;
    LONG r = RegDeleteValueW(k, (const wchar_t *)val_name);
    RegCloseKey(k);
    return r == ERROR_SUCCESS ? 1 : 0;
}

/* Guarded device enable/disable via SetupDiCallClassInstaller (caller enforces 12-class protection). */
int32_t chir_dev_set_state(const uint16_t *inst_id, int32_t enable) {
    if (!inst_id || !inst_id[0]) return 0;
    HDEVINFO dis = SetupDiCreateDeviceInfoList(NULL, NULL);
    if (dis == INVALID_HANDLE_VALUE) return 0;
    SP_DEVINFO_DATA did;
    ZeroMemory(&did, sizeof(did));
    did.cbSize = sizeof(did);
    int32_t ok = 0;
    if (SetupDiOpenDeviceInfoW(dis, (const wchar_t *)inst_id, NULL, 0, &did)) {
        SP_PROPCHANGE_PARAMS pcp;
        ZeroMemory(&pcp, sizeof(pcp));
        pcp.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
        pcp.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
        pcp.StateChange = enable ? DICS_ENABLE : DICS_DISABLE;
        pcp.Scope = DICS_FLAG_GLOBAL;
        if (SetupDiSetClassInstallParamsW(dis, &did, &pcp.ClassInstallHeader, sizeof(pcp)) &&
            SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, dis, &did)) {
            ok = 1;
        }
    }
    SetupDiDestroyDeviceInfoList(dis);
    return ok;
}

static WINDOWPLACEMENT g_fs_prev = { sizeof(WINDOWPLACEMENT) };
static LONG_PTR g_fs_style = 0;

/* Toggles borderless monitor fullscreen for Player mode. */
int32_t chir_toggle_fullscreen(uint64_t hwnd, int32_t *is_fs) {
    HWND h = (HWND)(uintptr_t)hwnd;
    if (!h || !is_fs) return 0;
    if (!*is_fs) {
        g_fs_style = GetWindowLongPtrW(h, GWL_STYLE);
        g_fs_prev.length = sizeof(g_fs_prev);
        GetWindowPlacement(h, &g_fs_prev);
        MONITORINFO mi;
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongPtrW(h, GWL_STYLE, g_fs_style & ~(WS_OVERLAPPEDWINDOW));
            SetWindowPos(h, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            *is_fs = 1;
            return 1;
        }
    } else {
        SetWindowLongPtrW(h, GWL_STYLE, g_fs_style ? g_fs_style : WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(h, &g_fs_prev);
        SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        *is_fs = 0;
        return 1;
    }
    return 0;
}

/* Recursive case-insensitive substring search (bounded to 400 keys / 64 hits) */
static void reg_search_rec(HKEY root, uint32_t hive_id, const wchar_t *sub, const wchar_t *needle_lo, int depth, int *visited, int *hits, uint16_t *out_w, int32_t cap_w, int32_t *pos) {
    if (depth > 4 || *visited >= 300 || *hits >= 50) return;
    HKEY k = NULL;
    if (RegOpenKeyExW(root, sub[0] ? sub : NULL, 0, KEY_READ, &k) != ERROR_SUCCESS) return;
    (*visited)++;

    wchar_t name[260], lo[260];
    for (DWORD i = 0; i < 200 && *hits < 50; i++) {
        DWORD nlen = 256;
        if (RegEnumValueW(k, i, name, &nlen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        wcsncpy(lo, name, 259); lo[259] = 0; _wcslwr(lo);
        if (wcsstr(lo, needle_lo)) {
            wchar_t row[420];
            int rn = swprintf(row, 420, L"%ls\\%ls -> %ls\n", hive_full_name(hive_id), sub, name);
            if (rn > 0 && *pos + rn + 1 < cap_w) { memcpy(out_w + *pos, row, (size_t)rn * sizeof(wchar_t)); *pos += rn; (*hits)++; }
        }
    }
    for (DWORD i = 0; i < 200 && *visited < 300 && *hits < 50; i++) {
        DWORD nlen = 256;
        if (RegEnumKeyExW(k, i, name, &nlen, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        wchar_t next_sub[512];
        if (sub[0]) swprintf(next_sub, 512, L"%ls\\%ls", sub, name);
        else wcsncpy(next_sub, name, 511);
        next_sub[511] = 0;
        wcsncpy(lo, name, 259); lo[259] = 0; _wcslwr(lo);
        if (wcsstr(lo, needle_lo)) {
            wchar_t row[540];
            int rn = swprintf(row, 540, L"[KEY] %ls\\%ls\n", hive_full_name(hive_id), next_sub);
            if (rn > 0 && *pos + rn + 1 < cap_w) { memcpy(out_w + *pos, row, (size_t)rn * sizeof(wchar_t)); *pos += rn; (*hits)++; }
        }
        reg_search_rec(root, hive_id, next_sub, needle_lo, depth + 1, visited, hits, out_w, cap_w, pos);
    }
    RegCloseKey(k);
}

int32_t chir_reg_search(uint32_t hive_id, const uint16_t *sub, const uint16_t *needle, uint16_t *out_w, int32_t cap_w) {
    if (!needle || !needle[0] || !out_w || cap_w < 64) return 0;
    wchar_t nlo[128];
    wcsncpy(nlo, (const wchar_t *)needle, 127); nlo[127] = 0; _wcslwr(nlo);
    int visited = 0, hits = 0;
    int32_t pos = 0;
    reg_search_rec(hive_from_id(hive_id), hive_id, sub ? (const wchar_t *)sub : L"", nlo, 0, &visited, &hits, out_w, cap_w, &pos);
    out_w[pos] = 0;
    return pos;
}

/* ============================================================================
   4. PLAYER (Media Foundation mfplay.dll loaded dynamically: zero static import!)
   ============================================================================ */

/* Minimal COM vtable for IMFPMediaPlayer (mfplay.h standard layout on Windows x64) */
typedef struct IMFPMediaPlayerVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *This, const GUID *riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *This);
    ULONG   (STDMETHODCALLTYPE *Release)(void *This);
    HRESULT (STDMETHODCALLTYPE *Play)(void *This);
    HRESULT (STDMETHODCALLTYPE *Pause)(void *This);
    HRESULT (STDMETHODCALLTYPE *Stop)(void *This);
    HRESULT (STDMETHODCALLTYPE *FrameStep)(void *This);
    HRESULT (STDMETHODCALLTYPE *SetPosition)(void *This, const GUID *guidPositionType, const PROPVARIANT *pvPositionValue);
    HRESULT (STDMETHODCALLTYPE *GetPosition)(void *This, const GUID *guidPositionType, PROPVARIANT *pvPositionValue);
    HRESULT (STDMETHODCALLTYPE *GetDuration)(void *This, const GUID *guidPositionType, PROPVARIANT *pvDurationValue);
    HRESULT (STDMETHODCALLTYPE *SetRate)(void *This, float flRate);
    HRESULT (STDMETHODCALLTYPE *GetRate)(void *This, float *pflRate);
    HRESULT (STDMETHODCALLTYPE *GetSupportedRates)(void *This, BOOL fForwardDirection, float *pflSlowestRate, float *pflFastestRate);
    HRESULT (STDMETHODCALLTYPE *GetState)(void *This, int32_t *peState);
    HRESULT (STDMETHODCALLTYPE *CreateMediaItemFromURL)(void *This, LPCWSTR pwszURL, BOOL fSync, DWORD_PTR dwUserData, void **ppMediaItem);
    HRESULT (STDMETHODCALLTYPE *CreateMediaItemFromObject)(void *This, IUnknown *pIUnknownObj, BOOL fSync, DWORD_PTR dwUserData, void **ppMediaItem);
    HRESULT (STDMETHODCALLTYPE *SetMediaItem)(void *This, void *pIMFPMediaItem);
    HRESULT (STDMETHODCALLTYPE *ClearMediaItem)(void *This);
    HRESULT (STDMETHODCALLTYPE *GetMediaItem)(void *This, void **ppIMFPMediaItem);
    HRESULT (STDMETHODCALLTYPE *GetVolume)(void *This, float *pflVolume);
    HRESULT (STDMETHODCALLTYPE *SetVolume)(void *This, float flVolume);
    HRESULT (STDMETHODCALLTYPE *GetBalance)(void *This, float *pflBalance);
    HRESULT (STDMETHODCALLTYPE *SetBalance)(void *This, float flBalance);
    HRESULT (STDMETHODCALLTYPE *GetMute)(void *This, BOOL *pfMute);
    HRESULT (STDMETHODCALLTYPE *SetMute)(void *This, BOOL fMute);
    HRESULT (STDMETHODCALLTYPE *GetNativeVideoSize)(void *This, SIZE *pszVideo, SIZE *pszARVideo);
    HRESULT (STDMETHODCALLTYPE *GetIdealVideoSize)(void *This, SIZE *pszMin, SIZE *pszMax);
    HRESULT (STDMETHODCALLTYPE *SetVideoSourceRect)(void *This, const void *pnrcSource);
    HRESULT (STDMETHODCALLTYPE *GetVideoSourceRect)(void *This, void *pnrcSource);
    HRESULT (STDMETHODCALLTYPE *SetAspectRatioMode)(void *This, DWORD dwAspectRatioMode);
    HRESULT (STDMETHODCALLTYPE *GetAspectRatioMode)(void *This, DWORD *pdwAspectRatioMode);
    HRESULT (STDMETHODCALLTYPE *GetVideoWindow)(void *This, HWND *phwndVideo);
    HRESULT (STDMETHODCALLTYPE *UpdateVideo)(void *This);
    HRESULT (STDMETHODCALLTYPE *SetBorderColor)(void *This, COLORREF Clr);
    HRESULT (STDMETHODCALLTYPE *GetBorderColor)(void *This, COLORREF *pClr);
    HRESULT (STDMETHODCALLTYPE *InsertEffect)(void *This, IUnknown *pEffect, BOOL fOptional);
    HRESULT (STDMETHODCALLTYPE *RemoveEffect)(void *This, IUnknown *pEffect);
    HRESULT (STDMETHODCALLTYPE *RemoveAllEffects)(void *This);
    HRESULT (STDMETHODCALLTYPE *Shutdown)(void *This);
} IMFPMediaPlayerVtbl;

typedef struct { IMFPMediaPlayerVtbl *lpVtbl; } ChirMFPlayer;

typedef HRESULT (WINAPI *pfn_MFPCreateMediaPlayer)(LPCWSTR, BOOL, UINT32, void *, HWND, void **);

static const GUID CHIR_MFP_POSITIONTYPE_100NS = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };
static HMODULE g_mfplay = NULL;
static pfn_MFPCreateMediaPlayer fn_MFPCreate = NULL;
static ChirMFPlayer *g_player = NULL;

int32_t chir_mf_available(void) {
    if (fn_MFPCreate) return 1;
    g_mfplay = LoadLibraryExW(L"mfplay.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!g_mfplay) return 0;
    fn_MFPCreate = (pfn_MFPCreateMediaPlayer)GetProcAddress(g_mfplay, "MFPCreateMediaPlayer");
    return fn_MFPCreate != NULL ? 1 : 0;
}

void chir_mf_close(void) {
    if (g_player) {
        g_player->lpVtbl->Shutdown(g_player);
        g_player->lpVtbl->Release(g_player);
        g_player = NULL;
    }
}

int32_t chir_mf_open(uint64_t video_hwnd, const uint16_t *url, float vol, int32_t autoplay) {
    if (!url || !url[0] || !chir_mf_available()) return 0;
    chir_mf_close();
    void *raw = NULL;
    HRESULT hr = fn_MFPCreate((LPCWSTR)url, autoplay ? TRUE : FALSE, 0, NULL, (HWND)(uintptr_t)video_hwnd, &raw);
    if (FAILED(hr) || !raw) return 0;
    g_player = (ChirMFPlayer *)raw;
    g_player->lpVtbl->SetVolume(g_player, vol);
    return 1;
}

int32_t chir_mf_cmd(int32_t op) {
    if (!g_player) return 0;
    if (op == 0) return SUCCEEDED(g_player->lpVtbl->Play(g_player)) ? 1 : 0;
    if (op == 1) return SUCCEEDED(g_player->lpVtbl->Pause(g_player)) ? 1 : 0;
    if (op == 2) return SUCCEEDED(g_player->lpVtbl->Stop(g_player)) ? 1 : 0;
    if (op == 3) { g_player->lpVtbl->UpdateVideo(g_player); return 1; }
    if (op == 4) { int32_t st = 0; g_player->lpVtbl->GetState(g_player, &st); return st; }
    return 0;
}

void chir_mf_set_volume(float vol, int32_t mute) {
    if (!g_player) return;
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    g_player->lpVtbl->SetVolume(g_player, vol);
    g_player->lpVtbl->SetMute(g_player, mute ? TRUE : FALSE);
}

int32_t chir_mf_get_time(int64_t *pos_ms, int64_t *dur_ms) {
    if (pos_ms) *pos_ms = 0;
    if (dur_ms) *dur_ms = 0;
    if (!g_player) return 0;
    PROPVARIANT pv;
    memset(&pv, 0, sizeof(pv));
    if (SUCCEEDED(g_player->lpVtbl->GetPosition(g_player, &CHIR_MFP_POSITIONTYPE_100NS, &pv)) && pv.vt == VT_I8) {
        if (pos_ms) *pos_ms = pv.hVal.QuadPart / 10000;
    }
    memset(&pv, 0, sizeof(pv));
    if (SUCCEEDED(g_player->lpVtbl->GetDuration(g_player, &CHIR_MFP_POSITIONTYPE_100NS, &pv)) && pv.vt == VT_I8) {
        if (dur_ms) *dur_ms = pv.hVal.QuadPart / 10000;
    }
    return 1;
}

int32_t chir_mf_seek(int64_t pos_ms) {
    if (!g_player) return 0;
    PROPVARIANT pv;
    memset(&pv, 0, sizeof(pv));
    pv.vt = VT_I8;
    pv.hVal.QuadPart = pos_ms * 10000;
    return SUCCEEDED(g_player->lpVtbl->SetPosition(g_player, &CHIR_MFP_POSITIONTYPE_100NS, &pv)) ? 1 : 0;
}

/* ============================================================================
   5. DISKS (Visual Partition Map & Read-Only Facts — NO Format/Delete!)
   ============================================================================ */

typedef struct {
    wchar_t mount[32];
    wchar_t label[64];
    wchar_t fs[32];
    uint64_t free_bytes;
    int32_t has_disk;
    uint32_t disk_no;
    int64_t start_off;
} ChirVol;

static const wchar_t *gpt_kind_name(uint32_t data1) {
    switch (data1) {
        case 0xC12A7328u: return L"EFI System";
        case 0xE3C9E316u: return L"Windows Reserved";
        case 0xDE94BBA4u: return L"Recovery";
        case 0xEBD0A0A2u: return L"Basic Data";
        default: return L"Partition";
    }
}

/* Probes physical disks + partitions + volumes (read-only, access=0 so no admin needed).
   Outputs TSV lines:
   - "D\t<disk_no>\t<model>\t<style:GPT|MBR|RAW>\t<size_mb>\t<state>\n"
   - "P\t<disk_no>\t<part_no>\t<start_mb>\t<size_mb>\t<mount>\t<label>\t<fs>\t<free_mb>\t<kind>\n" */
int32_t chir_disks_probe(uint16_t *out_w, int32_t cap_w) {
    if (!out_w || cap_w < 256) return 0;

    /* 1. Enumerate volumes */
    ChirVol vols[64];
    int vcnt = 0;
    wchar_t vname[64];
    HANDLE vf = FindFirstVolumeW(vname, 64);
    if (vf != INVALID_HANDLE_VALUE) {
        do {
            if (vcnt >= 64) break;
            ChirVol *v = &vols[vcnt];
            memset(v, 0, sizeof(*v));
            wchar_t paths[256] = {0};
            DWORD pn = 0;
            if (GetVolumePathNamesForVolumeNameW(vname, paths, 256, &pn)) {
                wcsncpy(v->mount, paths, 31);
            }
            GetVolumeInformationW(vname, v->label, 63, NULL, NULL, NULL, v->fs, 31);
            ULARGE_INTEGER avail = {0};
            if (GetDiskFreeSpaceExW(vname, &avail, NULL, NULL)) v->free_bytes = avail.QuadPart;

            wchar_t vdev[64];
            wcsncpy(vdev, vname, 63); vdev[63] = 0;
            size_t vl = wcslen(vdev);
            if (vl > 0 && vdev[vl - 1] == L'\\') vdev[vl - 1] = 0;
            HANDLE vh = CreateFileW(vdev, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            if (vh != INVALID_HANDLE_VALUE) {
                uint8_t eb[1024];
                DWORD got = 0;
                if (DeviceIoControl(vh, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL, 0, eb, sizeof(eb), &got, NULL)) {
                    VOLUME_DISK_EXTENTS *ex = (VOLUME_DISK_EXTENTS *)eb;
                    if (ex->NumberOfDiskExtents > 0) {
                        v->has_disk = 1;
                        v->disk_no = ex->Extents[0].DiskNumber;
                        v->start_off = ex->Extents[0].StartingOffset.QuadPart;
                    }
                }
                CloseHandle(vh);
            }
            vcnt++;
        } while (FindNextVolumeW(vf, vname, 64));
        FindVolumeClose(vf);
    }

    int32_t pos = 0;
    uint8_t *io = (uint8_t *)HeapAlloc(GetProcessHeap(), 0, 32768);
    if (!io) return 0;

    for (uint32_t n = 0; n < 16; n++) {
        wchar_t dpath[64];
        swprintf(dpath, 64, L"\\\\.\\PhysicalDrive%u", n);
        HANDLE dh = CreateFileW(dpath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (dh == INVALID_HANDLE_VALUE) continue;

        uint64_t dsize = 0;
        DWORD got = 0;
        if (DeviceIoControl(dh, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, NULL, 0, io, 1024, &got, NULL)) {
            dsize = (uint64_t)((DISK_GEOMETRY_EX *)io)->DiskSize.QuadPart;
        }
        wchar_t model[96] = L"Disk";
        STORAGE_PROPERTY_QUERY sq;
        memset(&sq, 0, sizeof(sq));
        sq.PropertyId = StorageDeviceProperty;
        sq.QueryType = PropertyStandardQuery;
        if (DeviceIoControl(dh, IOCTL_STORAGE_QUERY_PROPERTY, &sq, sizeof(sq), io, 4096, &got, NULL)) {
            STORAGE_DEVICE_DESCRIPTOR *desc = (STORAGE_DEVICE_DESCRIPTOR *)io;
            if (desc->ProductIdOffset > 0 && desc->ProductIdOffset < got) {
                const char *ms = (const char *)(io + desc->ProductIdOffset);
                int mp = 0;
                while (*ms == ' ') ms++;
                while (*ms && mp < 90) { model[mp++] = (wchar_t)(unsigned char)*ms++; }
                while (mp > 0 && model[mp - 1] == L' ') mp--;
                model[mp] = 0;
            }
        }
        const wchar_t *state = L"Online";
        if (dsize == 0) state = L"No media";
        else if (DeviceIoControl(dh, IOCTL_DISK_GET_DISK_ATTRIBUTES, NULL, 0, io, 256, &got, NULL)) {
            if (((GET_DISK_ATTRIBUTES *)io)->Attributes & DISK_ATTRIBUTE_OFFLINE) state = L"Offline";
        }

        const wchar_t *style_s = L"RAW";
        int have_layout = DeviceIoControl(dh, IOCTL_DISK_GET_DRIVE_LAYOUT_EX, NULL, 0, io, 32768, &got, NULL) != 0;
        if (have_layout) {
            DRIVE_LAYOUT_INFORMATION_EX *lay = (DRIVE_LAYOUT_INFORMATION_EX *)io;
            if (lay->PartitionStyle == PARTITION_STYLE_GPT) style_s = L"GPT";
            else if (lay->PartitionStyle == PARTITION_STYLE_MBR) style_s = L"MBR";
        }

        wchar_t line[512];
        int rn = swprintf(line, 512, L"D\t%u\t%ls\t%ls\t%llu\t%ls\n",
                          n, model[0] ? model : L"Disk", style_s, (unsigned long long)(dsize >> 20), state);
        if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, line, (size_t)rn * sizeof(wchar_t)); pos += rn; }

        if (have_layout) {
            DRIVE_LAYOUT_INFORMATION_EX *lay = (DRIVE_LAYOUT_INFORMATION_EX *)io;
            DWORD pcnt = lay->PartitionCount < 64 ? lay->PartitionCount : 64;
            for (DWORD i = 0; i < pcnt; i++) {
                PARTITION_INFORMATION_EX *p = &lay->PartitionEntry[i];
                if (p->PartitionLength.QuadPart <= 0 || p->PartitionNumber == 0) continue;
                ChirVol *mv = NULL;
                for (int vi = 0; vi < vcnt; vi++) {
                    if (vols[vi].has_disk && vols[vi].disk_no == n && vols[vi].start_off == p->StartingOffset.QuadPart) {
                        mv = &vols[vi];
                        break;
                    }
                }
                const wchar_t *kind = (p->PartitionStyle == PARTITION_STYLE_GPT)
                    ? gpt_kind_name(p->Gpt.PartitionType.Data1)
                    : (p->Mbr.BootIndicator ? L"Active" : L"Partition");
                rn = swprintf(line, 512, L"P\t%u\t%u\t%llu\t%llu\t%ls\t%ls\t%ls\t%llu\t%ls\n",
                              n, (unsigned)p->PartitionNumber,
                              (unsigned long long)((uint64_t)p->StartingOffset.QuadPart >> 20),
                              (unsigned long long)((uint64_t)p->PartitionLength.QuadPart >> 20),
                              mv ? mv->mount : L"", mv ? mv->label : L"", mv ? mv->fs : L"",
                              mv ? (unsigned long long)(mv->free_bytes >> 20) : 0ULL, kind);
                if (rn > 0 && pos + rn + 1 < cap_w) { memcpy(out_w + pos, line, (size_t)rn * sizeof(wchar_t)); pos += rn; }
            }
        }
        CloseHandle(dh);
    }

    HeapFree(GetProcessHeap(), 0, io);
    out_w[pos] = 0;
    return pos;
}

/* ============================================================================
   6. NOTIFICATIONS (timestamps + ShellExecuteW for --open)
   ============================================================================ */

int32_t chir_notify_timestamps(uint16_t *now_out, uint16_t *yest_out) {
    if (!now_out || !yest_out) return 0;
    SYSTEMTIME loc = {0}, yest = {0};
    GetLocalTime(&loc);
    swprintf((wchar_t *)now_out, 32, L"%04u-%02u-%02u %02u:%02u", loc.wYear, loc.wMonth, loc.wDay, loc.wHour, loc.wMinute);
    FILETIME ft = {0};
    SystemTimeToFileTime(&loc, &ft);
    uint64_t t = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    if (t > 864000000000ULL) t -= 864000000000ULL;
    ft.dwLowDateTime = (DWORD)t;
    ft.dwHighDateTime = (DWORD)(t >> 32);
    FileTimeToSystemTime(&ft, &yest);
    swprintf((wchar_t *)yest_out, 32, L"%04u-%02u-%02u", yest.wYear, yest.wMonth, yest.wDay);
    return 1;
}
