/* Checks compiled machine code against the WASM definition: loads and stores, float-to-int edge cases and float rounding per operation. */
#include "../include/tc_api.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef unsigned long long u64;
#define PK __attribute__((packed))
typedef struct PK { u16 v; } p16; typedef struct PK { u32 v; } p32; typedef struct PK { u64 v; } p64; typedef struct PK { float v; } pf; typedef struct PK { double v; } pd;
#define N 200000
static u8 buf[N] __attribute__((aligned(64)));
static u32 bad, tests, sum; static char txt[64];
static void put(const char *s, u32 a, u32 b, u32 c) { char *p = txt; u32 v[3] = {a, b, c}; while (*s) *p++ = *s++; for (int i = 0; i < 3; i++) { *p++ = ' '; for (int k = 28; k >= 0; k -= 4) *p++ = "0123456789abcdef"[v[i] >> k & 15]; } *p = 0; printh(txt); }
static void chk(const char *s, u32 where, u32 got, u32 want) { tests++; sum = (sum ^ got) * 16777619u; if (got != want && bad++ < 12) put(s, where, got, want); }
#define NI __attribute__((noinline))
NI static u32 l16(u8 *p) { return ((volatile p16 *)p)->v; } NI static u32 l32(u8 *p) { return ((volatile p32 *)p)->v; } NI static u64 l64(u8 *p) { return ((volatile p64 *)p)->v; } NI static float lf(u8 *p) { return ((volatile pf *)p)->v; } NI static double ld(u8 *p) { return ((volatile pd *)p)->v; }
NI static void s16(u8 *p, u32 v) { ((volatile p16 *)p)->v = (u16)v; } NI static void s32_(u8 *p, u32 v) { ((volatile p32 *)p)->v = v; } NI static void s64_(u8 *p, u64 v) { ((volatile p64 *)p)->v = v; } NI static void sf(u8 *p, float v) { ((volatile pf *)p)->v = v; }
static u32 b32(const volatile u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u32 rnd_s = 1; static u32 rn(void) { rnd_s = rnd_s * 1664525u + 1013904223u; return rnd_s ^ rnd_s >> 13; }
static void at(u32 o) {
    u8 *p = buf + o; union { float f; u32 u; } a; union { double f; u64 u; } d;
    for (int i = -8; i < 24; i++) p[i] = (u8)rn();
    p[3] = p[3] & 0x3f; 
    chk("l16", o, l16(p), b32(p) & 0xffff); chk("l32", o, l32(p), b32(p)); { u64 v = l64(p); chk("l64", o, (u32)v, b32(p)); chk("l64h", o, (u32)(v >> 32), b32(p + 4)); }
    a.f = lf(p); chk("lf", o, a.u, b32(p)); d.f = ld(p); chk("ld", o, (u32)d.u, b32(p));
    u32 g0 = b32(p - 4), v = rn(), w = rn(), g1;
    g1 = b32(p + 2); s16(p, v); chk("s16", o, b32(p) & 0xffff, v & 0xffff); chk("s16>", o, b32(p + 2), g1);
    g1 = b32(p + 4); s32_(p, v); chk("s32", o, b32(p), v); chk("s32>", o, b32(p + 4), g1);
    g1 = b32(p + 8); s64_(p, (u64)w << 32 | v); chk("s64", o, b32(p), v); chk("s64h", o, b32(p + 4), w); chk("s64>", o, b32(p + 8), g1);
    a.u = v & 0x3fffffff; g1 = b32(p + 4); sf(p, a.f); chk("sf", o, b32(p), a.u); chk("sf>", o, b32(p + 4), g1); chk("<", o, b32(p - 4), g0);
    volatile p32 *q = (volatile p32 *)p; q->v = 7; q->v += 5; chk("rmw", o, q->v, 12);
}
NI static int ts(volatile float *x) { return __builtin_wasm_trunc_saturate_s_i32_f32(*x); }
NI static int tt(volatile float *x) { return __builtin_wasm_trunc_s_i32_f32(*x); }
NI static u32 tus(volatile float *x) { return __builtin_wasm_trunc_saturate_u_i32_f32(*x); }
NI static u32 tut(volatile float *x) { return __builtin_wasm_trunc_u_i32_f32(*x); }
static u32 slowu(u32 u) { int e = (int)(u >> 23 & 255) - 127; if ((e == 128 && (u & 0x7fffff)) || u >> 31 || e < 0) return 0; if (e >= 32) return 0xffffffff; u32 m = (u & 0x7fffff) | 0x800000; return e >= 23 ? m << (e - 23) : m >> (23 - e); }
static void unsig(volatile float *x, u32 u) { chk("satu", u, tus(x), slowu(u)); if (u < 0x4f800000 || (u >= 0x80000000 && u < 0xbf800000)) chk("truncu", u, tut(x), slowu(u)); }
static int slow(u32 u) { int e = (int)(u >> 23 & 255) - 127; if (e == 128 && (u & 0x7fffff)) return 0; int neg = u >> 31; if (e < 0) return 0; if (e >= 31) return neg ? (int)0x80000000 : 0x7fffffff; u32 m = (u & 0x7fffff) | 0x800000; u32 r = e >= 23 ? m << (e - 23) : m >> (23 - e); return neg ? -(int)r : (int)r; }
/* WASM rounds every operation. Fused madd.s/msub.s round once. Products are stored in one update and used in the next to prevent fusing. */
#define M 400
static float A[M], B[M], C[M], P[M];
static u32 fb(float f) { union { float f; u32 u; } v = {f}; return v.u; }
static float fr(void) { union { u32 u; float f; } v = {(rn() & 0x807fffff) | (117 + (rn() >> 8 & 15)) << 23}; return v.f; }
static void products(void) { for (int i = 0; i < M; i++) { A[i] = fr(); B[i] = fr(); P[i] = A[i] * B[i]; C[i] = i & 1 ? fr() : -P[i]; } }
static void joined(void) {
    static float R[4][M];
    for (int i = 0; i < M; i++) R[0][i] = A[i] * B[i] + C[i];
    for (int i = 0; i < M; i++) R[1][i] = C[i] - A[i] * B[i];
    for (int i = 0; i < M; i++) R[2][i] = A[i] * B[i] - C[i];
    for (int i = 0; i < M; i++) R[3][i] = A[i] / B[i];
    for (int i = 0; i < M; i++) {
        chk("a*b+c", fb(A[i]), fb(R[0][i]), fb(P[i] + C[i])); chk("c-a*b", fb(A[i]), fb(R[1][i]), fb(C[i] - P[i])); chk("a*b-c", fb(A[i]), fb(R[2][i]), fb(P[i] - C[i]));
        chk("a/b", 0, fb(R[3][i]), fb(R[3][i]));
    }
    static const u32 T[][3] = {{0x0d800000, 0x2b800000, 0x00000200}, {0x00800000, 0x3f000000, 0x00400000}, {0x00000003, 0x40000000, 0x00000006}, {0x00400000, 0x40000000, 0x00800000}};
    for (u32 i = 0; i < sizeof T / sizeof T[0]; i++) { volatile union { u32 u; float f; } a = {T[i][0]}, b = {T[i][1]}; chk("tiny", T[i][0], fb(a.f * b.f), T[i][2]); }
}
static int done, step;
TC_EXPORT("init") void init(void) {}
TC_EXPORT("update") void update(void) {
    if (done) return;
    if (step < 20) for (int i = 0; i < 160; i++) at(16 + (u32)(step * 160 + i));
    else if (step < 170) for (int i = 0; i < 150; i++) { u32 k = (u32)((step - 20) * 150 + i); if (k < 21700) at(64 + k / 7 * 64 - 1 - k % 7); }      /* The last 7 bytes of every 64-byte line. Accesses at these addresses cross line and page boundaries for any base. */
    else if (step == 170) {
        static const u32 E[] = {0, 0x80000000, 0x3f7fffff, 0x3f800000, 0xbf7fffff, 0xbf800000, 0x4effffff, 0x4f000000, 0x4f000001, 0xceffffff, 0xcf000000, 0xcf000001, 0x4f7fffff, 0x4f800000, 0x4f800001, 0xcf800000, 0x7f7fffff, 0xff7fffff, 0x7f800000, 0xff800000, 0x7fc00000, 0xffc00000, 0x7f800001, 0xff800001, 0x7fffffff, 0xffffffff, 1, 0x80000001};
        for (u32 i = 0; i < sizeof E / 4; i++) { volatile union { u32 u; float f; } v = { E[i] }; chk("sat", E[i], (u32)ts(&v.f), (u32)slow(E[i])); unsig(&v.f, E[i]); u32 a = E[i] & 0x7fffffff; if (a < 0x4f000000 || E[i] == 0xcf000000) chk("trunc", E[i], (u32)tt(&v.f), (u32)slow(E[i])); }
    } else if (step < 210) for (int i = 0; i < 400; i++) { volatile union { u32 u; float f; } v = { rn() }; if (i & 1) v.u = (v.u & 0x807fffff) | (118 + (v.u >> 8 & 63)) << 23; chk("sat", v.u, (u32)ts(&v.f), (u32)slow(v.u)); unsig(&v.f, v.u); if ((v.u & 0x7fffffff) < 0x4f000000) chk("trunc", v.u, (u32)tt(&v.f), (u32)slow(v.u)); }
    else if (step < 250) { if (step & 1) joined(); else products(); }
    else { done = 1; put(bad ? "CHECK BAD" : "CHECK OK tests, bad, sum:", tests, bad, sum); }
    step++;
}
static const float BAD[] = {__builtin_nanf(""), 4e9f};
TC_EXPORT("draw") void draw(void) { cls(0); color(7); print(done ? bad ? "BAD" : "OK" : "...", 4, 4); print(txt, 4, 20); if (done && btn(BTN_X)) { volatile float v = BAD[0]; txt[0] = (char)tt(&v); } if (done && btn(BTN_Y)) { volatile float v = BAD[1]; txt[0] = (char)tt(&v); } }
