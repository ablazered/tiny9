#ifndef COLS_SCENE_H
#define COLS_SCENE_H
#include <math.h>
#include <string.h>
#include "cols.h"
#include "test.h"
#include "tc_state.h"

enum { GN = 256 };
static float g_h[GN * GN];
static uint8_t g_mat[GN * GN];
static uint16_t g_pats[12] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
                                    0x0000, 0x0000, 0x0000, 0x0000,
                                    0x5A5A, 0xA5A5, 0x0F0F, 0xFFF0};
static const tc_bytes PATS = {(const uint8_t *)g_pats, sizeof g_pats};

typedef struct { float ex, ez, cell, camh, yaw_deg, tilt_deg, R; } pose;

static void cam_set(float *v, const pose *p) {
    memset(v, 0, sizeof(float) * CAM_FIELDS);
    float ya = p->yaw_deg * 0.0174532925f, ta = p->tilt_deg * 0.0174532925f;
    v[CAM_EX] = p->ex; v[CAM_EZ] = p->ez; v[CAM_CELL] = p->cell; v[CAM_H] = p->camh;
    v[CAM_YAW_S] = sinf(ya); v[CAM_YAW_C] = cosf(ya); v[CAM_TILT_S] = sinf(ta); v[CAM_TILT_C] = cosf(ta);
    v[CAM_FOCAL] = 220.0f; v[CAM_CX] = 200.0f; v[CAM_CY] = 120.0f; v[CAM_R] = p->R;
    v[CAM_T0] = 4.0f; v[CAM_STEP] = 0.25f; v[CAM_REL] = 0.02f; v[CAM_YSTEP] = 1.0f;
    v[CAM_SUN_U] = 1.0f; v[CAM_CW] = 1.0f; v[CAM_NIGHT] = -1.0f;
}
static int cam_parse(const float *v, tc_cam *c) { tc_bytes raw = {(const uint8_t *)v, sizeof(float) * CAM_FIELDS}; const char *why; return tc_cam_parse(&raw, c, &why); }

static int run_terrain(const float *v, const uint8_t *detail, int m) {
    tc_cam c;
    const char *why = "";
    tc_terrain_in in = {{(const uint8_t *)g_h, sizeof g_h}, {g_mat, sizeof g_mat}, PATS, {detail, (size_t)m * (size_t)m}, GN, m};
    if (cam_parse(v, &c)) return -1;
    int r = tc_terrain(&in, &c, &why);
    if (r) printf("  terrain: %s\n", why);
    return r;
}
static void clear_screen(void) { tc_set_scale(1); tc_color(1); tc_dither(16); tc_drawmode(0); tc_clip_reset(); tc_camera(0, 0); tc_cls(0); }
#endif
