#ifndef GRID_SCENE_H
#define GRID_SCENE_H
#include <math.h>
#include <string.h>
#include "grid.h"
#include "test.h"
#include "tc_state.h"

enum { N = 24 };
typedef struct { float cells[N * N * 2]; uint8_t mats[N * N * 6]; float portals[GRID_PORTAL_FIELDS * 4]; int np; } scene;
static const uint16_t G_PATS[16] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x0000, 0x0000, 0x0000, 0x0000, 0x5A5A, 0xA5A5, 0x0F0F, 0xFFF0, 0x3C3C, 0xC3C3, 0x00FF, 0xFF00};
static inline tc_grid grid_of(const scene *s) {
    return (tc_grid){{(const uint8_t *)s->cells, sizeof s->cells}, {s->mats, sizeof s->mats}, {(const uint8_t *)G_PATS, sizeof G_PATS}, {(const uint8_t *)s->portals, (size_t)s->np * GRID_PORTAL_FIELDS * 4}, N, N, {NULL, 0}, {NULL, 0}, NULL, 0, NULL};
}
static inline void cell_set(scene *s, int x, int z, float fl, float ce) { s->cells[(z * N + x) * 2] = fl; s->cells[(z * N + x) * 2 + 1] = ce; }
static inline void room(scene *s, int x0, int z0, int x1, int z1, float fl, float ce) { for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) cell_set(s, x, z, fl, ce); }
static inline void mats_hash(scene *s) { for (int i = 0; i < N * N * 6; i++) s->mats[i] = (uint8_t)(1 + ((i * 7 + i / 6 * 3 + i / 144) % 4)); }
static inline void mats_flat(scene *s, int wall, int floor, int ceil) { for (int i = 0; i < N * N; i++) { for (int f = 0; f < 4; f++) s->mats[i * 6 + f] = (uint8_t)wall; s->mats[i * 6 + 4] = (uint8_t)floor; s->mats[i * 6 + 5] = (uint8_t)ceil; } }
static inline void portal(scene *s, int ax, int az, int fa, int bx, int bz, int fb, int rot) {
    float *p = s->portals + s->np++ * GRID_PORTAL_FIELDS;
    p[0] = (float)ax; p[1] = (float)az; p[2] = (float)fa; p[3] = (float)bx; p[4] = (float)bz; p[5] = (float)fb; p[6] = (float)rot; p[7] = (float)GRID_PORTAL_FIELDS;
}
static inline float *portal_last(scene *s) { return s->portals + (s->np - 1) * GRID_PORTAL_FIELDS; }
static inline void portal_cell(scene *s, float k) { portal_last(s)[8] = k; }
static inline void portal_box(scene *s, int end, float a0, float a1, float b0, float b1) { float *p = portal_last(s) + 10 + 4 * end; p[0] = a0; p[1] = a1; p[2] = b0; p[3] = b1; }
static inline void portal_oval(scene *s, int on) { portal_last(s)[9] = (float)on; }

typedef struct { int ax, az, fa, bx, bz, fb, rot; } pair_spec;
static inline uint8_t mat_ab(int cx, int cz, int f) { return (uint8_t)(1 + ((((uint32_t)cx * 73856093u) ^ ((uint32_t)cz * 19349663u) ^ ((uint32_t)f * 83492791u)) >> 7 & 1)); }

static inline void world(scene *s, int portals_on, const pair_spec *p) {
    memset(s, 0, sizeof *s);
    room(s, 2, 2, 9, 9, 0.0f, 3.0f); room(s, 14, 14, 21, 21, 0.0f, 3.0f);
    for (int z = 14; z <= 21; z++) for (int x = 14; x <= 21; x++)
        if (!((x == 17 && z == 17) || (x == 14 && (z == 17 || z == 18)))) cell_set(s, x, z, (x + z) % 4 == 0 ? 0.4f : 0.0f, 2.0f + (float)((x * 7 + z * 3) % 3) * 0.5f);
    for (int i = 0; i < N * N * 6; i++) s->mats[i] = mat_ab((i / 6) % N, (i / 6) / N, i % 6);
    if (portals_on) { portal(s, p->ax, p->az, p->fa, p->bx, p->bz, p->fb, p->rot); portal_cell(s, 1.0f); }
}


static inline void chamber(scene *s) {
    memset(s, 0, sizeof *s);
    room(s, 2, 2, 15, 15, 0.0f, 3.0f);
    room(s, 6, 6, 8, 8, 1.0f, 3.0f);
    room(s, 10, 4, 12, 6, -1.5f, 3.0f);
    room(s, 4, 10, 5, 10, 0.8f, 3.0f);
    room(s, 11, 11, 12, 12, 0.0f, 1.8f);
    cell_set(s, 9, 9, 1.0f, 2.0f);
    mats_hash(s);
}

typedef struct { float x, z, h, yaw_deg, tilt_deg; } view_pose;
static inline void cam_make(float *v, const view_pose *p, int recurse) {
    memset(v, 0, sizeof(float) * CAM_FIELDS);
    float ya = p->yaw_deg * 0.0174532925f, ta = p->tilt_deg * 0.0174532925f;
    v[CAM_EX] = p->x; v[CAM_EZ] = p->z; v[CAM_CELL] = 1.0f; v[CAM_H] = p->h;
    v[CAM_YAW_S] = sinf(ya); v[CAM_YAW_C] = cosf(ya); v[CAM_TILT_S] = sinf(ta); v[CAM_TILT_C] = cosf(ta);
    v[CAM_FOCAL] = 220.0f; v[CAM_CX] = 200.0f; v[CAM_CY] = 120.0f; v[CAM_SUN_E] = 0.3f; v[CAM_SUN_N] = 0.2f; v[CAM_SUN_U] = 1.0f;
    v[CAM_CW] = 1.0f; v[CAM_NIGHT] = -1.0f; v[CAM_RECURSE] = (float)recurse;
}
static inline int cam_of(const float *v, tc_cam *c) { tc_bytes raw = {(const uint8_t *)v, sizeof(float) * CAM_FIELDS}; const char *why; return tc_cam_parse(&raw, c, &why); }
static inline void screen_fill(int ink) { tc_set_scale(1); tc_color(1); tc_dither(16); tc_drawmode(0); tc_clip_reset(); tc_camera(0, 0); tc_cls(0); if (ink) for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) tc_pset(x, y, 1); }
/* snap is 400 x 240 bytes, 1 = ink. Returns the number of painted pixels (96000 for a closed room). */
static inline uint32_t render(const scene *s, const float *camv, uint8_t *snap, int ink_start) {
    tc_grid g = grid_of(s);
    tc_cam c;
    const char *why = "";
    extern uint32_t tc_gv_painted;
    screen_fill(ink_start);
    tc_gv_painted = 0;
    if (cam_of(camv, &c) || tc_gridview(&g, &c, &why)) { printf("  gridview: %s\n", why); test_failures++; }
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) snap[y * 400 + x] = (uint8_t)tc_pget(x, y);
    return tc_gv_painted;
}
#endif
