/* Build-time packer: compresses a directory of Nosferatile release files using
 * Windows native Cabinet LZMS (COMPRESS_ALGORITHM_LZMS) and embeds the bundle
 * into Nosferatile-Setup.exe as RCDATA resource ID 100 ("NFPK" v1 format).
 *
 * Bundle binary format (before LZMS compression):
 *   u32 magic = 'N','F','P','K' (0x4B50464E)
 *   u32 version = 1
 *   u32 file_count
 *   u32 reserved = 0
 *   Repeated file_count times:
 *     u16 name_len (UTF-8 bytes, no NUL)
 *     u16 flags (0)
 *     u32 data_len
 *     u8  sha256[32]
 *     u8  name[name_len]
 *     u8  data[data_len]
 *
 * Resource ID 100 payload:
 *   u32 magic = 'N','F','L','Z' (0x5A4C464E)
 *   u32 raw_size
 *   u8  lzms_bytes[...]
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <compressapi.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int sha256_bytes(const uint8_t *data, size_t len, uint8_t out32[32]) {
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    int ok = 0;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0) {
        if (BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0) == 0) {
            if (BCryptHashData(hash, (PUCHAR)data, (ULONG)len, 0) == 0 &&
                BCryptFinishHash(hash, out32, 32, 0) == 0) {
                ok = 1;
            }
            BCryptDestroyHash(hash);
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    return ok;
}

typedef struct {
    uint8_t *buf;
    size_t len;
    size_t cap;
} DynBuf;

static int db_push(DynBuf *b, const void *src, size_t n) {
    if (b->len + n > b->cap) {
        size_t ncap = b->cap ? b->cap * 2 : 1048576;
        while (ncap < b->len + n) ncap *= 2;
        uint8_t *nb = (uint8_t *)realloc(b->buf, ncap);
        if (!nb) return 0;
        b->buf = nb;
        b->cap = ncap;
    }
    if (n > 0) memcpy(b->buf + b->len, src, n);
    b->len += n;
    return 1;
}

static uint8_t *read_file_all(const wchar_t *path, size_t *out_len) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 0 || sz.QuadPart > 64 * 1024 * 1024) {
        CloseHandle(h);
        return NULL;
    }
    size_t n = (size_t)sz.QuadPart;
    uint8_t *buf = (uint8_t *)malloc(n ? n : 1);
    if (!buf) { CloseHandle(h); return NULL; }
    size_t got = 0;
    while (got < n) {
        DWORD rd = 0;
        if (!ReadFile(h, buf + got, (DWORD)(n - got), &rd, NULL) || rd == 0) {
            free(buf); CloseHandle(h); return NULL;
        }
        got += rd;
    }
    CloseHandle(h);
    *out_len = n;
    return buf;
}

int wmain(int argc, wchar_t **argv) {
    if (argc < 4) {
        fwprintf(stderr, L"usage: pack.exe <setup.exe> <src_dir> <file1> [file2 ...]\n");
        return 2;
    }
    const wchar_t *setup_exe = argv[1];
    const wchar_t *src_dir = argv[2];
    uint32_t file_count = (uint32_t)(argc - 3);

    DynBuf raw = {0};
    uint32_t hdr[4] = { 0x4B50464Eu, 1u, file_count, 0u };
    if (!db_push(&raw, hdr, sizeof(hdr))) return 1;

    for (uint32_t i = 0; i < file_count; i++) {
        const wchar_t *rel = argv[3 + i];
        wchar_t full[MAX_PATH];
        _snwprintf(full, MAX_PATH, L"%ls\\%ls", src_dir, rel);
        full[MAX_PATH - 1] = 0;

        size_t flen = 0;
        uint8_t *fdata = read_file_all(full, &flen);
        if (!fdata) {
            fwprintf(stderr, L"pack: failed to read %ls\n", full);
            return 1;
        }
        uint8_t dig[32];
        if (!sha256_bytes(fdata, flen, dig)) {
            fwprintf(stderr, L"pack: sha256 failed for %ls\n", full);
            free(fdata);
            return 1;
        }
        char name8[512];
        int nlen = WideCharToMultiByte(CP_UTF8, 0, rel, -1, name8, (int)sizeof(name8), NULL, NULL);
        if (nlen <= 1) { free(fdata); return 1; }
        nlen -= 1; /* drop NUL */

        uint16_t u_nlen = (uint16_t)nlen;
        uint16_t u_flags = 0;
        uint32_t u_dlen = (uint32_t)flen;
        if (!db_push(&raw, &u_nlen, 2) || !db_push(&raw, &u_flags, 2) ||
            !db_push(&raw, &u_dlen, 4) || !db_push(&raw, dig, 32) ||
            !db_push(&raw, name8, (size_t)nlen) || !db_push(&raw, fdata, flen)) {
            free(fdata);
            return 1;
        }
        free(fdata);
    }

    COMPRESSOR_HANDLE comp = NULL;
    if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, NULL, &comp)) {
        fwprintf(stderr, L"pack: CreateCompressor failed (%lu)\n", GetLastError());
        return 1;
    }
    SIZE_T csize = 0;
    Compress(comp, raw.buf, raw.len, NULL, 0, &csize);
    if (csize == 0) {
        fwprintf(stderr, L"pack: Compress size query failed (%lu)\n", GetLastError());
        CloseCompressor(comp);
        return 1;
    }

    size_t res_size = 8 + (size_t)csize;
    uint8_t *res = (uint8_t *)malloc(res_size);
    if (!res) { CloseCompressor(comp); return 1; }
    *(uint32_t *)(res + 0) = 0x5A4C464Eu; /* 'NFLZ' */
    *(uint32_t *)(res + 4) = (uint32_t)raw.len;

    SIZE_T final_csize = 0;
    if (!Compress(comp, raw.buf, raw.len, res + 8, csize, &final_csize)) {
        fwprintf(stderr, L"pack: Compress failed (%lu)\n", GetLastError());
        free(res); CloseCompressor(comp); return 1;
    }
    CloseCompressor(comp);

    HANDLE upd = BeginUpdateResourceW(setup_exe, FALSE);
    if (!upd) {
        fwprintf(stderr, L"pack: BeginUpdateResourceW(%ls) failed (%lu)\n", setup_exe, GetLastError());
        free(res); return 1;
    }
    if (!UpdateResourceW(upd, RT_RCDATA, MAKEINTRESOURCEW(100), MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL), res, (DWORD)(8 + final_csize))) {
        fwprintf(stderr, L"pack: UpdateResourceW failed (%lu)\n", GetLastError());
        EndUpdateResourceW(upd, TRUE); free(res); return 1;
    }
    if (!EndUpdateResourceW(upd, FALSE)) {
        fwprintf(stderr, L"pack: EndUpdateResourceW failed (%lu)\n", GetLastError());
        free(res); return 1;
    }

    wprintf(L"packed %u files: %zu B raw -> %zu B LZMS (%.1f%%)\n",
            file_count, raw.len, (size_t)final_csize, 100.0 * (double)final_csize / (double)raw.len);
    free(res);
    free(raw.buf);
    return 0;
}
