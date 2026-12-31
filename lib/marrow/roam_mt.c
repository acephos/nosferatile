#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Flat serialized record emitted by each worker thread for lock-free merge into Clot:
 *   kind (u8): 1 = dir, 2 = file, 3 = denied
 *   pad  (u8)
 *   name_units (u16): UTF-16 code units following header (no NUL)
 *   parent_slot (u32): parent folder slot (5 = root, or synthetic slot >= 16)
 *   own_slot_or_err (u32): folder slot for kind==1, Win32 error for kind==3, 0 for kind==2
 *   bytes (u64): file size (logical or on-disk) for kind==2, 0 otherwise
 *   followed by name_units * 2 bytes (padded to 4-byte boundary)
 */

typedef struct {
    uint8_t *buf;
    size_t len;
    size_t cap;
} MtBuf;

static int mt_buf_push(MtBuf *b, uint8_t kind, uint32_t parent_slot, uint32_t own_or_err, uint64_t bytes, const wchar_t *name, uint32_t units) {
    if (units > 32767) units = 32767;
    size_t name_bytes = (size_t)units * 2;
    size_t rec_bytes = (20 + name_bytes + 3) & ~(size_t)3;
    if (b->len + rec_bytes > b->cap) {
        size_t ncap = b->cap ? b->cap * 2 : 65536;
        while (ncap < b->len + rec_bytes) ncap *= 2;
        uint8_t *nb = (uint8_t *)VirtualAlloc(NULL, ncap, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!nb) return 0;
        if (b->buf) {
            memcpy(nb, b->buf, b->len);
            VirtualFree(b->buf, 0, MEM_RELEASE);
        }
        b->buf = nb;
        b->cap = ncap;
    }
    uint8_t *p = b->buf + b->len;
    p[0] = kind;
    p[1] = 0;
    *(uint16_t *)(p + 2) = (uint16_t)units;
    *(uint32_t *)(p + 4) = parent_slot;
    *(uint32_t *)(p + 8) = own_or_err;
    *(uint64_t *)(p + 12) = bytes;
    if (name_bytes > 0) memcpy(p + 20, name, name_bytes);
    for (size_t k = 20 + name_bytes; k < rec_bytes; k++) p[k] = 0;
    b->len += rec_bytes;
    return 1;
}

typedef struct {
    const wchar_t *base;
    size_t base_units;
    const uint16_t *sub_off;   /* byte offset in sub_names for each top-level subdir */
    const uint16_t *sub_len;   /* byte length in sub_names for each top-level subdir */
    const wchar_t *sub_names;
    const uint32_t *sub_slots; /* assigned folder slot for each top-level subdir */
    uint32_t sub_count;
    int logical;
    volatile LONG next_idx;
    volatile LONG next_slot;
    MtBuf out[4];
} RoamJob;

typedef struct {
    HANDLE dir;
    uint32_t slot;
    size_t path_len;
} WalkFrame;

static void walk_subtree(RoamJob *job, MtBuf *out, uint32_t start_slot, const wchar_t *sub, size_t sub_units) {
    size_t path_cap = 32768;
    wchar_t *path = (wchar_t *)VirtualAlloc(NULL, path_cap * sizeof(wchar_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    uint8_t *list = (uint8_t *)VirtualAlloc(NULL, 65536, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    WalkFrame *stack = (WalkFrame *)VirtualAlloc(NULL, 4096 * sizeof(WalkFrame), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!path || !list || !stack) {
        if (path) VirtualFree(path, 0, MEM_RELEASE);
        if (list) VirtualFree(list, 0, MEM_RELEASE);
        if (stack) VirtualFree(stack, 0, MEM_RELEASE);
        return;
    }

    size_t plen = 0;
    memcpy(path, job->base, job->base_units * sizeof(wchar_t));
    plen = job->base_units;
    path[plen++] = L'\\';
    memcpy(path + plen, sub, sub_units * sizeof(wchar_t));
    plen += sub_units;
    path[plen++] = L'\\';
    path[plen] = 0;

    HANDLE h0 = CreateFileW(path, 0x100081, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h0 == INVALID_HANDLE_VALUE) {
        mt_buf_push(out, 3, start_slot, GetLastError(), 0, path, (uint32_t)plen);
        VirtualFree(path, 0, MEM_RELEASE);
        VirtualFree(list, 0, MEM_RELEASE);
        VirtualFree(stack, 0, MEM_RELEASE);
        return;
    }

    int sp = 0;
    stack[0].dir = h0;
    stack[0].slot = start_slot;
    stack[0].path_len = plen;

    /* Pending subfolder queue (LIFO per directory) stored in dynamic wchar array: [name...][units u16][slot u32][depth_mark u32] */
    size_t qcap = 65536, qlen = 0;
    uint16_t *q = (uint16_t *)VirtualAlloc(NULL, qcap * sizeof(uint16_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    size_t *qmark = (size_t *)VirtualAlloc(NULL, 4096 * sizeof(size_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    int listing = 1;
    if (q && qmark) {
        qmark[0] = 0;
        while (sp >= 0) {
            if (listing) {
                while (GetFileInformationByHandleEx(stack[sp].dir, FileFullDirectoryInfo, list, 65536)) {
                    size_t at = 0;
                    for (;;) {
                        FILE_FULL_DIR_INFO *e = (FILE_FULL_DIR_INFO *)(list + at);
                        uint32_t nbytes = e->FileNameLength;
                        uint32_t nunits = nbytes / 2;
                        int dots = (nunits == 1 && e->FileName[0] == L'.') ||
                                   (nunits == 2 && e->FileName[0] == L'.' && e->FileName[1] == L'.');
                        if (!dots) {
                            uint32_t attr = e->FileAttributes;
                            int is_elsewhere = ((attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0) && ((e->EaSize & 0x20000000u) != 0);
                            if ((attr & FILE_ATTRIBUTE_DIRECTORY) != 0 && !is_elsewhere) {
                                uint32_t cslot = (uint32_t)InterlockedIncrement(&job->next_slot);
                                mt_buf_push(out, 1, stack[sp].slot, cslot, 0, e->FileName, nunits);
                                if (sp + 1 < 4096) {
                                    size_t need = nunits + 3;
                                    if (qlen + need > qcap) {
                                        size_t nqcap = qcap * 2;
                                        while (nqcap < qlen + need) nqcap *= 2;
                                        uint16_t *nq = (uint16_t *)VirtualAlloc(NULL, nqcap * sizeof(uint16_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
                                        if (nq) {
                                            memcpy(nq, q, qlen * sizeof(uint16_t));
                                            VirtualFree(q, 0, MEM_RELEASE);
                                            q = nq;
                                            qcap = nqcap;
                                        }
                                    }
                                    if (qlen + need <= qcap) {
                                        memcpy(q + qlen, e->FileName, nunits * sizeof(uint16_t));
                                        qlen += nunits;
                                        q[qlen++] = (uint16_t)(cslot & 0xFFFF);
                                        q[qlen++] = (uint16_t)(cslot >> 16);
                                        q[qlen++] = (uint16_t)nunits;
                                    }
                                }
                            } else {
                                uint64_t sz = is_elsewhere ? 0 : (job->logical ? (uint64_t)e->EndOfFile.QuadPart : (uint64_t)e->AllocationSize.QuadPart);
                                mt_buf_push(out, 2, stack[sp].slot, 0, sz, e->FileName, nunits);
                            }
                        }
                        if (e->NextEntryOffset == 0) break;
                        at += e->NextEntryOffset;
                    }
                }
                DWORD err = GetLastError();
                if (err != ERROR_NO_MORE_FILES && err != 0) {
                    mt_buf_push(out, 3, stack[sp].slot, err, 0, path, (uint32_t)stack[sp].path_len);
                }
                listing = 0;
            }
            if (qlen > qmark[sp]) {
                uint16_t nunits = q[--qlen];
                uint32_t cslot = ((uint32_t)q[--qlen] << 16);
                cslot |= (uint32_t)q[--qlen];
                qlen -= nunits;
                size_t prev_len = stack[sp].path_len;
                if (prev_len + nunits + 2 < path_cap) {
                    memcpy(path + prev_len, q + qlen, nunits * sizeof(wchar_t));
                    size_t nlen = prev_len + nunits;
                    path[nlen++] = L'\\';
                    path[nlen] = 0;
                    HANDLE hc = CreateFileW(path, 0x100081, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
                    if (hc != INVALID_HANDLE_VALUE) {
                        sp++;
                        stack[sp].dir = hc;
                        stack[sp].slot = cslot;
                        stack[sp].path_len = nlen;
                        qmark[sp] = qlen;
                        listing = 1;
                    } else {
                        mt_buf_push(out, 3, cslot, GetLastError(), 0, path, (uint32_t)nlen);
                        path[prev_len] = 0;
                    }
                } else {
                    mt_buf_push(out, 3, cslot, 206, 0, path, (uint32_t)prev_len);
                }
            } else {
                CloseHandle(stack[sp].dir);
                sp--;
                if (sp >= 0) path[stack[sp].path_len] = 0;
            }
        }
    } else {
        CloseHandle(h0);
    }

    if (q) VirtualFree(q, 0, MEM_RELEASE);
    if (qmark) VirtualFree(qmark, 0, MEM_RELEASE);
    VirtualFree(path, 0, MEM_RELEASE);
    VirtualFree(list, 0, MEM_RELEASE);
    VirtualFree(stack, 0, MEM_RELEASE);
}

typedef struct {
    RoamJob *job;
    int worker;
} WorkerArg;

static DWORD WINAPI roam_worker(LPVOID p) {
    WorkerArg *wa = (WorkerArg *)p;
    RoamJob *job = wa->job;
    MtBuf *out = &job->out[wa->worker];
    for (;;) {
        LONG idx = InterlockedIncrement(&job->next_idx) - 1;
        if (idx < 0 || (uint32_t)idx >= job->sub_count) break;
        const wchar_t *name = (const wchar_t *)((const uint8_t *)job->sub_names + job->sub_off[idx]);
        size_t units = job->sub_len[idx] / 2;
        walk_subtree(job, out, job->sub_slots[idx], name, units);
    }
    return 0;
}

/* Walks `sub_count` top-level subdirs under `base` across min(4, sub_count) threads.
 * Writes up to 4 (ptr, len) pairs into out_ptrs[4], out_lens[4]. Returns number of worker buffers (<=4).
 * Caller frees each non-null out_ptrs[i] via marrow_roam_free(). */
int32_t marrow_roam_mt(
    const uint16_t *base, uint32_t base_units,
    const uint16_t *sub_names,
    const uint16_t *sub_off, const uint16_t *sub_len, const uint32_t *sub_slots,
    uint32_t sub_count, uint32_t start_slot, int32_t logical,
    uint64_t *out_ptrs, uint64_t *out_lens
) {
    if (!base || sub_count == 0 || !out_ptrs || !out_lens) return 0;
    RoamJob job;
    memset(&job, 0, sizeof(job));
    job.base = (const wchar_t *)base;
    job.base_units = base_units;
    job.sub_names = (const wchar_t *)sub_names;
    job.sub_off = sub_off;
    job.sub_len = sub_len;
    job.sub_slots = sub_slots;
    job.sub_count = sub_count;
    job.logical = logical ? 1 : 0;
    job.next_idx = 0;
    job.next_slot = (LONG)start_slot;

    int nthreads = sub_count < 4 ? (int)sub_count : 4;
    HANDLE th[4] = {0};
    WorkerArg args[4];
    for (int i = 0; i < nthreads; i++) {
        args[i].job = &job;
        args[i].worker = i;
        if (i == nthreads - 1) {
            roam_worker(&args[i]);
        } else {
            th[i] = CreateThread(NULL, 0, roam_worker, &args[i], 0, NULL);
            if (!th[i]) roam_worker(&args[i]);
        }
    }
    for (int i = 0; i < nthreads - 1; i++) {
        if (th[i]) {
            WaitForSingleObject(th[i], INFINITE);
            CloseHandle(th[i]);
        }
    }
    for (int i = 0; i < nthreads; i++) {
        out_ptrs[i] = (uint64_t)(uintptr_t)job.out[i].buf;
        out_lens[i] = (uint64_t)job.out[i].len;
    }
    return nthreads;
}

void marrow_roam_free(uint64_t ptr) {
    if (ptr) VirtualFree((LPVOID)(uintptr_t)ptr, 0, MEM_RELEASE);
}
