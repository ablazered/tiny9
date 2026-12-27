/* WASM side of the parity test for neighbors, array_op and sample. tests/math_parity.lua is the Lua side and compares hashes of float bits. */
#include "../include/tc_api.h"

enum { ALL = 0x7fffffff };

enum { CASES = 24 };
static unsigned R[CASES];
static unsigned char G[30], D8[30];
static short D16[30], H16[30];
static float F[30], DF[30], X[10], Y[10], A[10], XS[8] = {0.5f, 1, 1.5f, 2.75f, -3, 9.2f, 0.1f, 3.9f}, YS[8] = {0.5f, 1, 0.5f, 1.25f, -1, 3.7f, 2.9f, 2.5f}, OUT[8], SG[12];
static unsigned char SU[6] = {0, 255, 40, 90, 7, 200};
static short SI[6] = {-100, 100, 300, -7, 0, 50};
static const float XV[10] = {-1.5f, 0, 0.25f, 0.5f, 2, 9, -4, 100, 0.125f, 7}, YV[10] = {2, -1, 0.5f, 0.5f, -3, 3, 4, 0.25f, 1, -7};

static unsigned mix(unsigned h, float f) { unsigned b; __builtin_memcpy(&b, &f, 4); return h * 31u + b; }

static void reset_ops(void) { for (int i = 0; i < 10; i++) { X[i] = XV[i]; A[i] = XV[i]; Y[i] = YV[i]; } }

TC_EXPORT("init") void init(void) {
    for (int i = 0; i < 30; i++) { G[i] = (unsigned char)((i * 7 + 3) % 4); H16[i] = (short)((i * 5 % 3) - 1); F[i] = (float)(i * 13 % 7) * 0.5f; }
    for (int i = 0; i < 12; i++) SG[i] = (float)((i * 5) % 11) * 1.5f;
    { unsigned h = 0; neighbors(D8, 30, 0, G, 30, 0, 6, 1, 1, G, 0); for (int i = 0; i < 30; i++) h = mix(h, D8[i]); R[0] = h; }
    { float two = 2; unsigned h = 0; neighbors(D16, 60, 3, G, 30, 0, 6, 2, 0, &two, 4); for (int i = 0; i < 30; i++) h = mix(h, D16[i]); R[1] = h; }
    { float half = 0.5f; unsigned h = 0; neighbors(D8, 30, 0, F, 120, 5, 6, 1, 1, &half, 4); for (int i = 0; i < 30; i++) h = mix(h, D8[i]); R[2] = h; }
    { unsigned h = 0; neighbors(DF, 120, 5, H16, 60, 3, 6, 1, 0, G, 0); for (int i = 0; i < 30; i++) h = mix(h, DF[i]); R[3] = h; }
    for (int op = 0; op < 9; op++) {
        unsigned h = 0;
        reset_ops();
        array_op(A, 40, 5, op, Y, 40, 5, Y, 0, 0, ALL, 1);
        for (int i = 0; i < 10; i++) h = mix(h, A[i]);
        R[4 + op] = h;
    }
    for (int op = 5; op < 9; op++) {
        float k = 2.5f;
        unsigned h = 0;
        reset_ops();
        array_op(A, 40, 5, op, Y, 0, 5, &k, 4, 0, ALL, 1);
        for (int i = 0; i < 10; i++) h = mix(h, A[i]);
        R[13 + op - 5] = h;
    }
    { float k = 3; unsigned h = 0; short v[8] = {10, 20, 30, 40, 50, 60, 70, 80}; array_op(v, 16, 3, 5, v, 0, 3, &k, 4, 1, 3, 2); for (int i = 0; i < 8; i++) h = mix(h, v[i]); R[17] = h; }
    for (int c = 0; c < 6; c++) {
        static const int mode[6] = {0, 1, 0, 1, 0, 1}, wrap[6] = {0, 0, 3, 1, 0, 2};
        unsigned h = 0;
        int n = c == 4 ? sample(SU, 6, 0, 3, XS, 32, YS, 32, OUT, 32, mode[c], wrap[c]) : c == 5 ? sample(SI, 12, 3, 3, XS, 32, YS, 32, OUT, 32, mode[c], wrap[c]) : sample(SG, 48, 5, 4, XS, 32, YS, 32, OUT, 32, mode[c], wrap[c]);
        for (int i = 0; i < 8; i++) h = mix(h, OUT[i]);
        R[18 + c] = h * 31u + (unsigned)n;
    }
    save_put(0, R, (int)sizeof R);
}
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) {}
