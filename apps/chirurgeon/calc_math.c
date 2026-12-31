#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* Unary math operations for chirurgeon calculator */
double chir_math1(int32_t op, double x) {
    switch (op) {
        case 0: return sqrt(x);
        case 1: return sin(x);
        case 2: return cos(x);
        case 3: return tan(x);
        case 4: return asin(x);
        case 5: return acos(x);
        case 6: return atan(x);
        case 7: return log10(x);
        case 8: return log(x);
        case 9: return exp(x);
        case 10: return floor(x);
        case 11: return trunc(x);
        case 12: return round(x);
        case 13: return fabs(x);
        default: return NAN;
    }
}

double chir_math2(int32_t op, double a, double b) {
    switch (op) {
        case 0: return pow(a, b);
        case 1: return fmod(a, b);
        default: return NAN;
    }
}

int32_t chir_f64_class(double x) {
    if (!isfinite(x)) return 0; /* non-finite (NaN or Inf) */
    if (fpclassify(x) == FP_SUBNORMAL) return 2; /* finite subnormal */
    return 1; /* finite normal or zero */
}

int32_t chir_parse_f64(const uint8_t *s, int32_t len, double *out) {
    if (!s || len <= 0 || len >= 120 || !out) return 0;
    char tmp[128];
    memcpy(tmp, s, (size_t)len);
    tmp[len] = '\0';
    char *end = NULL;
    double v = strtod(tmp, &end);
    if (end != tmp + len) return 0;
    if (!isfinite(v)) return 0;
    *out = v;
    return 1;
}

static void strip_trailing_zeros(char *s) {
    char *dot = strchr(s, '.');
    if (!dot) return;
    char *end = s + strlen(s) - 1;
    while (end > dot && *end == '0') {
        *end = '\0';
        end--;
    }
    if (end == dot) {
        *end = '\0';
    }
}

/* Exact parity with wintools/src/calc/num.rs::show */
int32_t chir_fmt_f64(double v, uint8_t *buf, int32_t cap) {
    if (!buf || cap <= 1) return 0;
    if (!isfinite(v)) return 0;
    if (v == 0.0) {
        buf[0] = '0';
        return 1;
    }

    double av = fabs(v);
    /* Whole numbers below 9e15 keep every exact digit */
    if (trunc(v) == v && av < 9e15) {
        int64_t n = (int64_t)v;
        int k = snprintf((char *)buf, (size_t)cap, "%lld", (long long)n);
        return (k > 0 && k < cap) ? k : 0;
    }

    /* Round to 15 significant digits via %.14e */
    char ebuf[64];
    int elen = snprintf(ebuf, sizeof(ebuf), "%.14e", v);
    double r = v;
    if (elen > 0 && elen < (int)sizeof(ebuf)) {
        char *end = NULL;
        double parsed = strtod(ebuf, &end);
        if (isfinite(parsed)) {
            r = parsed;
        }
    }
    if (r == 0.0) {
        buf[0] = '0';
        return 1;
    }

    double ar = fabs(r);
    if (ar < 1e-9 || ar >= 1e15) {
        /* Format as (mantissa*10^exp), splitting subnormals so re-eval never underflows */
        char sbuf[64];
        int slen = snprintf(sbuf, sizeof(sbuf), "%.16e", r);
        /* Prefer %.14e when r came from rounding unless r == v at extreme edge (f64::MAX) */
        if (r != v || (ar < 1.79769313486231e308 && ar > 2.22507385850721e-308)) {
            slen = snprintf(sbuf, sizeof(sbuf), "%.14e", r);
        }
        if (slen <= 0 || slen >= (int)sizeof(sbuf)) return 0;
        char *ep = strchr(sbuf, 'e');
        if (!ep) ep = strchr(sbuf, 'E');
        if (!ep) return 0;
        *ep = '\0';
        int exp_val = atoi(ep + 1);
        strip_trailing_zeros(sbuf);
        int k;
        if (fpclassify(r) == FP_SUBNORMAL) {
            k = snprintf((char *)buf, (size_t)cap, "(%s*10^-300*10^%d)", sbuf, exp_val + 300);
        } else {
            k = snprintf((char *)buf, (size_t)cap, "(%s*10^%d)", sbuf, exp_val);
        }
        return (k > 0 && k < cap) ? k : 0;
    }

    /* Fixed decimal in [1e-9, 1e15) with 15 significant digits */
    int digits_before = (ar >= 1.0) ? ((int)floor(log10(ar)) + 1) : 1;
    int prec = 15 - digits_before;
    if (ar < 1.0) {
        int leading_zeros = (int)floor(-log10(ar));
        prec = leading_zeros + 15;
    }
    if (prec < 0) prec = 0;
    if (prec > 24) prec = 24;
    char fbuf[80];
    int flen = snprintf(fbuf, sizeof(fbuf), "%.*f", prec, r + 0.0);
    if (flen <= 0 || flen >= (int)sizeof(fbuf)) return 0;
    strip_trailing_zeros(fbuf);
    if (strcmp(fbuf, "-0") == 0) {
        strcpy(fbuf, "0");
    }
    int out_len = (int)strlen(fbuf);
    if (out_len >= cap) return 0;
    memcpy(buf, fbuf, (size_t)out_len);
    return out_len;
}

int32_t chir_copy_wtext(uint64_t hwnd, const uint16_t *wstr, int32_t wlen) {
    if (!wstr || wlen <= 0) return 0;
    if (!OpenClipboard((HWND)(uintptr_t)hwnd)) return 0;
    EmptyClipboard();
    size_t bytes = ((size_t)wlen + 1) * sizeof(uint16_t);
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hg) {
        CloseClipboard();
        return 0;
    }
    uint16_t *dst = (uint16_t *)GlobalLock(hg);
    if (dst) {
        memcpy(dst, wstr, (size_t)wlen * sizeof(uint16_t));
        dst[wlen] = 0;
        GlobalUnlock(hg);
        if (!SetClipboardData(CF_UNICODETEXT, hg)) {
            GlobalFree(hg);
            CloseClipboard();
            return 0;
        }
    } else {
        GlobalFree(hg);
        CloseClipboard();
        return 0;
    }
    CloseClipboard();
    return 1;
}
