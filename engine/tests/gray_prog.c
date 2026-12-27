/* The picture must match the picture of tests/gray_prog.lua. */
#include "../include/tc_api.h"
enum { W = 128, H = 64 };
static unsigned char PIX[512]; static int PAL[256];
static unsigned G[W * H / 4], T[W * H / 4];
TC_EXPORT("init") void init(void) { screen(W, H, 0); for (int i = 0; i < 512; i++) PIX[i] = (unsigned char)(i * 5); for (int i = 0; i < 256; i++) PAL[i] = i * 65793; }
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) {
    const int t = frame();
    gray(G, (int)sizeof G, 0, 0, (t >> 1) % 5, 20, 230);
    cls(1); camera(t, 0);
    for (int i = 0; i < 8; i++) { color(shade(i * 36)); rectfill(i * 20, 4, i * 20 + 13, 30); }
    mark(1); color(5); rectfill(0, 32, 200, 63); mark(0);
    dither(8); color(7); circfill(60, 20, 15); dither(16);
    line(4, 2, 120, 30); color(0); print("GRAY", 40, 34);
    glow(90, 24, 20, 14, 160); glow(20, 40, 12, 12, -90);
    const float v[5] = { 0, 0, 0, 0, (float)t };
    reflect(32, 2, 0, 0, v, (int)sizeof v);
    static const int lamp[4] = { 70, 30, 40, 220 };
    if (t & 1) light(90, lamp, (int)sizeof lamp);
    const float s[3] = { (float)(64 + t), 30, 0.5f };
    if (t & 4) smear(T, (int)sizeof T, s, (int)sizeof s);
    camera(0, 0); pset(3, 3, 7);
    unsigned char *const g = (unsigned char *)G;
    for (int i = 0; i < 10; i++) g[50 * W + 60 + i] = (unsigned char)(128 + 12 * i);
    glow(64, 50, 9, 5, 60);
    int n = pget(20, 40) + pget(3, 3), k = 0;
    for (int i = 0; i < 128; i++) n += g[34 * W + i];
    char b[8], r[8];
    do r[k++] = (char)('0' + n % 10); while (n /= 10);
    for (int i = 0; i < k; i++) b[i] = r[k - 1 - i];
    b[k] = 0;
    gray_show();
    if (!(t & 1)) { color(7); print(b, 90, 54); }
    if (t & 2) blit_pal(PIX, (int)sizeof PIX, 32, 16, 32, 4, 40, PAL, (int)sizeof PAL, BLIT_OPAQUE | PAL_PREFER_BAYER);
}
