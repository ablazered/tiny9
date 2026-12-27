/* Gray pictures use 7 bits per pixel. Bit 7 marks wet ground. */
typedef unsigned char u8; typedef signed char s8; typedef unsigned short u16; typedef unsigned int u32;
void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, __SIZE_TYPE__ n) { u8 *a = d; while (n--) *a++ = (u8)c; return d; }
#define INL static inline __attribute__((always_inline))
#define NOINL __attribute__((noinline))
#define U8 _Pragma("clang loop unroll_count(8)")
#define U2 _Pragma("clang loop unroll_count(2)")
#define U4 _Pragma("clang loop unroll_count(4)")
#define LEN(a) ((int)(sizeof(a) / sizeof *(a)))
/* OPT bits, clear a bit to save time: 1 far street end, 2 third smear pass, 4 reflections on own car, 8 car details, 16 instrument strip (high screen) */
enum { OPT = 31 };
static int smeared;
enum { FW = 400, FH = 300, FWW = FW / 4 };
static u32 half_w[FWW * FH / 2], full_w[FWW * FH]; static u32 *Gw = full_w; static u8 *G = (u8 *)full_w;
static int full_at[3];                              /* Used part of full_w (around the player's car): first word, end word, first row */
static void into(u32 *p) { Gw = p; G = (u8 *)p; }
static int W = 400, H = 240; static float FOC = 230, HZN = 122, CXF = 200, IFOC = 1 / 230.0f;
INL float fabs1(float x) { return __builtin_fabsf(x); }
INL int flo(float x) { int i = (int)x; __asm__("" : "+r"(i)); return i - ((float)i > x); }      /* The asm barrier prevents f32.trunc: the machine code has no library function for f32.trunc. */
INL float root(float x) { if (x <= 0) return 0; union { float f; u32 u; } a = {x}; a.u = 0x5f375a86u - (a.u >> 1); a.f *= 1.5f - 0.5f * x * a.f * a.f; a.f *= 1.5f - 0.5f * x * a.f * a.f; return x * a.f; }
/* Approximate 1 / x for x > 0, error about 1 part in 100 000. Division on the chip takes about 70 cycles. */
INL float rcp(float x) { union { float f; u32 u; } a = {x}; a.u = 0x7ef127eau - a.u; float y = a.f; y *= 2.0f - x * y; y *= 2.0f - x * y; return y * (2.0f - x * y); }
INL int imin(int a, int b) { return a < b ? a : b; } INL int imax(int a, int b) { return a > b ? a : b; }
INL float fmin1(float a, float b) { return a < b ? a : b; } INL float fmax1(float a, float b) { return a > b ? a : b; }
INL float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float fsin(float t) {                        /* t in turns */
    t -= (float)flo(t + 0.5f); float y = 8 * t - 16 * t * fabs1(t); return 0.225f * (y * fabs1(y) - y) + y;
}
INL float fcos(float t) { return fsin(t + 0.25f); }
static void fill4(u32 *d, u32 v, int n) { U8 for (; n > 0; n--) *d++ = v; }
static u32 rng = 1; static u32 ru(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
INL float rf(void) { return (float)(ru() >> 8) * (1.0f / 16777216); }
INL u32 hash(u32 a) { a *= 2654435761u; a ^= a >> 15; a *= 2246822519u; return a ^ a >> 13; }

typedef struct { const u8 *m[6]; short w, h; u8 key, n; } Tex;      /* Upright textures are stored by columns because walls read them column by column */
#include "art.h"
#include "car_art.h"
enum { ARENA = 1100 };
enum { CAR_TEX = 13 };                              /* 3 pictures of each car model, 3 of the taxi and a wheel, then two blurred wheels (slight and full blur) */
static Tex tex[NTEX], ctex[CAR_TEX + 2]; static u8 arena[ARENA * 1024]; static int arena_n;
static const u8 *half(const u8 *s, int w, int h, int key) {
    u8 *o = arena + arena_n, *d = o; arena_n += (w / 2) * (h / 2);
    for (int y = 0; y < h / 2; y++) for (int x = 0; x < w / 2; x++) {
        const u8 *p = s + y * 2 * w + x * 2; int a = p[0], b = p[1], c = p[w], e = p[w + 1], n = !!a + !!b + !!c + !!e, v = a + b + c + e;
        if (key) { int m = a > b ? a : b; m = m > c ? m : c; m = m > e ? m : e; v = n < 2 ? 0 : (v / n + m) >> 1; *d++ = (u8)(v || n < 2 ? v : 1); } else *d++ = (u8)((v + 2) >> 2);
    }
    return o;
}
static void unlz(u8 *d, const u8 *s, int n) {
    u8 *const e = d + n; while (d < e) {
        const int t = *s++; int l = t >> 4; if (l == 15) { int q; do { q = *s++; l += q; } while (q == 255); } while (l-- > 0) *d++ = *s++;
        if (d >= e) break; const u8 *c = d - (s[0] | s[1] << 8); s += 2; int m = t & 15; if (m == 15) { int q; do { q = *s++; m += q; } while (q == 255); } for (m += 4; m > 0; m--) *d++ = *c++;
    }
}
static void tex_load(Tex *t, const u8 *packed, int w, int h, int key) {
    u8 *o = arena + arena_n, *b = o + w * h / 2; arena_n += w * h; unlz(b, packed, w * h / 2);      t->m[0] = o; t->w = (short)w; t->h = (short)h; t->key = (u8)key;
    for (int i = 0; i < w * h / 2; i++) { int v = b[i]; *o++ = (u8)(((v >> 4) * 127 + 7) / 15); *o++ = (u8)(((v & 15) * 127 + 7) / 15); }
    int n = 1; for (; n < 6 && w >= 16 && h >= 8 && !(h & 1) && !(w & 1); n++, w /= 2, h /= 2) t->m[n] = half(t->m[n - 1], w, h, key);
    t->n = (u8)n;
}
static void tex_mark(Tex *t) { u8 *p = (u8 *)(__UINTPTR_TYPE__)t->m[0]; for (int i = 0; i < t->n; i++) for (int k = (t->w >> i) * (t->h >> i); k > 0; k--) *p++ |= 128; }
static void tex_turn(Tex *t) {
    static u8 tmp[256 * 128]; for (int i = 0; i < t->n; i++) { const int w = t->w >> i, h = t->h >> i; u8 *p = (u8 *)(__UINTPTR_TYPE__)t->m[i]; for (int x = 0; x < w; x++) for (int y = 0; y < h; y++) tmp[x * h + y] = p[y * w + x]; memcpy(p, tmp, (unsigned)(w * h)); }
}

#define LO7 0x7f7f7f7fu
#define HI1 0x80808080u
INL u32 add4(u32 a, u32 b) { u32 s = a + b, o = s & HI1; return (s | (o - (o >> 7))) & LO7; }     /* Per-byte sum, saturated at white. Bit 7 of each input byte must be clear. */
INL u32 max4(u32 a, u32 b) { u32 m = (((a | HI1) - b) & HI1) >> 7; m *= 127; return (a & m) | (b & ~m & LO7); }
INL void lit(u8 *p, int v) { int a = *p, s = (a & 127) + v; *p = (u8)((a & 128) | (s > 127 ? 127 : s)); }

static int dots_lo, dots_hi, ox_, oy_;
static void dither_new(int lo, int hi) { dots_lo = lo * 2; dots_hi = hi * 2; }
static void onto(u32 *p, int left, int x, int y, int w, int h, int scale) { const int v[6] = {ox_ + x, oy_ + y, w, h, FW, scale}; gray(p, left, v, (int)sizeof v, PIC_BAYER, dots_lo, dots_hi); }
static void onto_city(void) { onto(half_w, (int)sizeof half_w, 0, 0, W >> 1, H >> 1, 2); }
static void to_bits(int x0, int x1, int y0) {
    gray_show(); if (x0 < x1 && y0 < H) { onto(full_w + y0 * FWW + x0, (int)sizeof full_w - (y0 * FWW + x0) * 4, x0 * 4, y0, (x1 - x0) * 4, H - y0, 1); gray_show(); }
}
/* Overlay: a set bit is black in the first layer and white in the second */
static u8 fb[2][FW / 8 * FH] __attribute__((aligned(4))); static int over_y0, over_y1;
static void over_new(void) { memset(fb[0] + over_y0 * (W >> 3), 0, (unsigned)(imax(0, over_y1 - over_y0) * (W >> 3))); memset(fb[1] + over_y0 * (W >> 3), 0, (unsigned)(imax(0, over_y1 - over_y0) * (W >> 3))); over_y0 = H; over_y1 = 0; }
INL void over_row(int y) { if (y < over_y0) over_y0 = y; if (y >= over_y1) over_y1 = y + 1; }
INL void over8(int at, u8 black, u8 white) { fb[0][at] = (u8)((fb[0][at] | black) & ~white); fb[1][at] = (u8)((fb[1][at] & ~black) | white); }
static void black_rows(int y0, int y1) { if (y0 >= y1) return; over_row(y0); over_row(y1 - 1); memset(fb[0] + y0 * (W >> 3), 255, (unsigned)((y1 - y0) * (W >> 3))); memset(fb[1] + y0 * (W >> 3), 0, (unsigned)((y1 - y0) * (W >> 3))); }
static void over_show(void) { for (int k = 0; k < 2 && over_y0 < over_y1; k++) { color(k ? 0 : 7); blit(fb[k] + over_y0 * (W >> 3), W, over_y1 - over_y0, ox_, oy_ + over_y0, 0); } }
