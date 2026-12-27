#ifndef TERRAIN_SCENE_H
#define TERRAIN_SCENE_H
#include <math.h>
#include <string.h>
#include "cols.h"

enum { TS_N = 48, TS_M = 64 };
static float ts_h[TS_N * TS_N], ts_cam[CAM_FIELDS];
static uint8_t ts_mat[TS_N * TS_N], ts_det[TS_M * TS_M];
static uint16_t ts_pats[20] = {0xff0f, 0xff0f, 0x0f0f, 0x0f0f, 0xffff, 0xffff, 0xfffb, 0xfbfe, 0xfffe, 0xfefb, 0xfafa, 0xa5a5, 0xfef7, 0x7bde, 0x5a5a, 0x1248, 0xfffe, 0xfbfe, 0xedb7, 0xa5a5};

static void ts_build(float amp, float camh, float ez, float tilt, float cw) {
    uint32_t s = 12345;
    for (int z = 0; z < TS_N; z++) for (int x = 0; x < TS_N; x++) {
        ts_h[z * TS_N + x] = amp * (sinf((float)x * 0.21f) * cosf((float)z * 0.13f) + 0.4f * sinf((float)(x + 2 * z) * 0.5f));
        ts_mat[z * TS_N + x] = (uint8_t)(1 + (x / 6 + z / 5) % 5);
    }
    for (int i = 0; i < TS_M * TS_M; i++) { s = s * 1664525u + 1013904223u; ts_det[i] = (uint8_t)(s >> 24); }
    memset(ts_cam, 0, sizeof ts_cam);
    ts_cam[CAM_EX] = 23.5f; ts_cam[CAM_EZ] = ez; ts_cam[CAM_CELL] = 25.0f; ts_cam[CAM_H] = camh; ts_cam[CAM_YAW_S] = 0.0f; ts_cam[CAM_YAW_C] = 1.0f;
    ts_cam[CAM_TILT_S] = sinf(tilt); ts_cam[CAM_TILT_C] = cosf(tilt); ts_cam[CAM_FOCAL] = 300.0f; ts_cam[CAM_CX] = 200.0f; ts_cam[CAM_CY] = 120.0f; ts_cam[CAM_R] = 600000.0f;
    ts_cam[CAM_T0] = 10.0f; ts_cam[CAM_STEP] = 6.25f; ts_cam[CAM_REL] = 0.25f;
    ts_cam[CAM_SUN_E] = 0.5f; ts_cam[CAM_SUN_N] = 0.3f; ts_cam[CAM_SUN_U] = 0.8f;
    ts_cam[CAM_CW] = cw; ts_cam[CAM_DTEX] = 12.5f; ts_cam[CAM_DAMP] = 0.6f; ts_cam[CAM_NIGHT] = (float)0x5a5a; ts_cam[CAM_FLAGS] = 1 + 2 + 8;
    ts_cam[CAM_HAZE0] = 4050.0f; ts_cam[CAM_HAZEN] = 3600.0f; ts_cam[CAM_YSTEP] = 2.0f;
}
static int ts_draw(void) {
    tc_cam c;
    const char *why = "";
    tc_bytes raw = {(const uint8_t *)ts_cam, sizeof ts_cam};
    tc_terrain_in in = {{(const uint8_t *)ts_h, sizeof ts_h}, {ts_mat, sizeof ts_mat}, {(const uint8_t *)ts_pats, sizeof ts_pats}, {ts_det, sizeof ts_det}, TS_N, TS_M};
    if (tc_cam_parse(&raw, &c, &why)) return -1;
    return tc_terrain(&in, &c, &why);
}
#endif
