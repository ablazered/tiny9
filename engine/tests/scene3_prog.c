/* WASM version of the scene in tests/scene3_prog.lua. Both programs must draw the same picture (checked by cli/tests/test_kit.py). */
#include "../include/tc_api.h"

static unsigned char pix[64 * 32];
static const float V[] = {-3, 2, 6, 3, 2, 6, 3, -1, 6, -3, -1, 6, -1, 1, 3, 1, 1, 4, 0, -1, 3};
static const short F[] = {0, 1, 2, 3, 0, 0, 0, 0, 0, 0, 128, 0, 128, 64, 0, 64, 4, 5, 6, -1, -1, FACE_BOTH, 180, 0, 0, 0, 0, 0, 0, 0, 0, 0};
TC_EXPORT("init") void init(void) { for (int i = 0; i < 64 * 32; i++) pix[i] = (unsigned char)(i * 7 ^ i >> 6); if (tex3(0, 64, 32, pix, sizeof pix)) exit(); }
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) {
    const float cam[6] = {0.25f, 0.5f, 0, (float)frame() / 256, 0.02f, 200}, at[4] = {0.5f, 0, 0, 0.0625f};
    cls(0);
    cam3((const unsigned char *)cam, sizeof cam);
    mesh3((const unsigned char *)V, sizeof V, (const unsigned char *)F, sizeof F, 0, 2, (const unsigned char *)at, sizeof at);
    draw3(-1, 1 + (frame() >> 2 & 1));
}
