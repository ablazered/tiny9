#ifndef WOLF_SCENE_H
#define WOLF_SCENE_H
#include <math.h>
#include <string.h>
#include "grid.h"
#include "test.h"
#include "tc_state.h"

enum { WN = 64, W_TILES = 106, W_TEXW = 64, W_TEXH = 64, W_TEXBYTES = W_TEXW * (W_TEXH / 8), W_MAXPANELS = 128 };
typedef struct {
    float cells[WN * WN * 2], panels[GRID_PANEL_FIELDS * W_MAXPANELS];
    uint8_t mats[WN * WN * 6], tex[W_TILES * W_TEXBYTES], seen[WN * WN];
    uint16_t pats[108 * 4];
    int npanels;
} wolf;

static inline int tex_ink(int tile, int col, int row) {                   /* Row 0 is the top. The asymmetric picture makes a mirrored or rotated bitmap visible. */
    int brick = row % 16 == 0 || (col + (row / 16) * (9 + tile % 5)) % 32 == 0;
    int el = (col >= 6 && col <= 8 && row >= 6 && row <= 30) || (row >= 28 && row <= 30 && col >= 6 && col <= 22);
    int dot = col >= 52 && col <= 58 && row >= 52 && row <= 58 && (col + row + tile) % 2 == 0;
    return brick || el || dot || (col == tile % W_TEXW && row > 40);
}
static inline void wolf_textures(wolf *w) {
    memset(w->tex, 0, sizeof w->tex);
    for (int t = 0; t < W_TILES; t++) for (int c = 0; c < W_TEXW; c++) for (int r = 0; r < W_TEXH; r++)
        if (tex_ink(t, c, r)) w->tex[t * W_TEXBYTES + c * (W_TEXH / 8) + r / 8] |= (uint8_t)(0x80 >> (r & 7));
}
static inline void wolf_cell(wolf *w, int x, int z, int open) { w->cells[(z * WN + x) * 2] = 0.0f; w->cells[(z * WN + x) * 2 + 1] = open ? 1.0f : 0.0f; }
static inline void wolf_panel(wolf *w, int x, int z, int axis, float offset, float slide, int mat_lo, int mat_hi) {
    float *p = w->panels + w->npanels++ * GRID_PANEL_FIELDS;
    p[0] = (float)x; p[1] = (float)z; p[2] = (float)axis; p[3] = offset; p[4] = slide; p[5] = (float)mat_lo; p[6] = (float)mat_hi; p[7] = 0.0f;
}
static inline void wolf_level(wolf *w) {
    memset(w, 0, sizeof *w);
    wolf_textures(w);
    for (int i = 0; i < 4; i++) { w->pats[106 * 4 + i] = 0xA5A5; w->pats[107 * 4 + i] = 0xFFFF; }
    for (int z = 0; z < WN; z++) for (int x = 0; x < WN; x++) {
        int lx = x % 8, lz = z % 8, room = lx >= 1 && lz >= 1 && x < WN - 1 && z < WN - 1;
        int gap = (lx == 0 && lz >= 3 && lz <= 4 && x > 0) || (lz == 0 && lx >= 3 && lx <= 4 && z > 0);
        wolf_cell(w, x, z, (room || gap) && x > 0 && z > 0);
        for (int f = 0; f < 4; f++) w->mats[(z * WN + x) * 6 + f] = (uint8_t)(1 + (x * 7 + z * 13 + f * 29 + (x ^ z)) % W_TILES);
        w->mats[(z * WN + x) * 6 + 4] = 107; w->mats[(z * WN + x) * 6 + 5] = 108;
    }
    for (int by = 0; by < 8; by++) for (int bx = 0; bx < 8; bx++) {
        if (bx >= 1 && (bx + by) % 2 == 0) wolf_panel(w, bx * 8, by * 8 + 3, 0, 0.5f, 0.0f, 100 + bx % 6, 100 + by % 6);
        if (by >= 1 && (bx + by) % 2 == 1) wolf_panel(w, bx * 8 + 3, by * 8, 1, 0.5f, 0.0f, 104, 105);
    }
}
static inline tc_grid wolf_grid(const wolf *w, int with_panels) {
    return (tc_grid){{(const uint8_t *)w->cells, sizeof w->cells}, {w->mats, sizeof w->mats}, {(const uint8_t *)w->pats, sizeof w->pats}, {NULL, 0}, WN, WN,
                     {w->tex, sizeof w->tex}, {(const uint8_t *)w->panels, with_panels ? (size_t)w->npanels * GRID_PANEL_FIELDS * 4 : 0}, (uint8_t *)w->seen, sizeof w->seen, NULL};
}
static inline void wolf_cam(float *v, float x, float z, float yaw_deg, int textured, int flat) {
    memset(v, 0, sizeof(float) * CAM_FIELDS);
    float ya = yaw_deg * 0.0174532925f;
    v[CAM_EX] = x; v[CAM_EZ] = z; v[CAM_CELL] = 1.0f; v[CAM_H] = 0.5f;
    v[CAM_YAW_S] = sinf(ya); v[CAM_YAW_C] = cosf(ya); v[CAM_TILT_C] = 1.0f;
    v[CAM_FOCAL] = 300.0f; v[CAM_CX] = 200.0f; v[CAM_CY] = 120.0f; v[CAM_SUN_U] = 1.0f;
    v[CAM_CW] = 1.0f; v[CAM_NIGHT] = -1.0f; v[CAM_DTEX] = 1.0f / 16.0f;
    if (textured) { v[CAM_TEXMAT] = 1.0f; v[CAM_TEXW] = W_TEXW; v[CAM_TEXH] = W_TEXH; }
    v[CAM_FLAGS] = flat ? (float)COL_FLAT : 0.0f;
}
#endif
