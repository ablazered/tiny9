/* The libc functions that compiled code calls. Each cart contains them, so the loader needs no symbol table. */
#include <stddef.h>
#include <stdint.h>
void *memcpy(void *d, const void *s, size_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }
void *memmove(void *d, const void *s, size_t n) {
    uint8_t *a = d; const uint8_t *b = s;
    if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
void *memset(void *d, int c, size_t n) { uint8_t *a = d; while (n--) *a++ = (uint8_t)c; return d; }
int memcmp(const void *x, const void *y, size_t n) {
    const uint8_t *a = x, *b = y;
    for (; n; n--, a++, b++) if (*a != *b) return *a - *b;
    return 0;
}

/* Double functions that wasm2c output calls and the soft-float library lacks (the S3's FPU is single precision). */
typedef union { double d; uint64_t u; } dbl;
static double chop(double x, int up, int down, int nearest) {
    dbl v = { x };
    int e = (int)(v.u >> 52 & 0x7FF) - 1023;
    if (e >= 52 || x != x) return x;
    if (e < 0) {
        if (x == 0) return x;
        double s = x < 0 ? -1.0 : 1.0, zero = x < 0 ? -0.0 : 0.0;
        if (nearest) return (x > 0.5 || x < -0.5) ? s : zero;
        return (up && x > 0) ? 1.0 : (down && x < 0) ? -1.0 : zero;
    }
    uint64_t mask = ((uint64_t)1 << (52 - e)) - 1;
    if (!(v.u & mask)) return x;
    uint64_t t = v.u & ~mask;
    dbl r = { 0 }; r.u = t;
    double lo = r.d;
    double hi = lo + (x < 0 ? -1.0 : 1.0);
    double frac = (x < 0 ? lo - x : x - lo);
    if (nearest) return frac > 0.5 || (frac == 0.5 && ((uint64_t)(lo < 0 ? -lo : lo) & 1)) ? hi : lo;
    if (up && x > 0) return hi;
    if (down && x < 0) return hi;
    return lo;
}
double trunc(double x) { return chop(x, 0, 0, 0); }
double floor(double x) { return chop(x, 0, 1, 0); }
double ceil(double x) { return chop(x, 1, 0, 0); }
double nearbyint(double x) { return chop(x, 0, 0, 1); }
double sqrt(double x) {
    if (!(x > 0) || x == x + x) return x < 0 ? (x - x) / (x - x) : x;
    if (x < 2.2250738585072014e-308) return sqrt(x * 0x1p108) * 0x1p-54;     /* Subnormal: scaled up first, because the initial guess below needs the exponent. */
    dbl v = { x };
    v.u = (v.u >> 1) + 0x1FF8000000000000ull;
    double y = v.d;
    for (int i = 0; i < 7; i++) y = 0.5 * (y + x / y);
    return y;
}
