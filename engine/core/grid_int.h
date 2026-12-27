#ifndef TC_GRID_INT_H
#define TC_GRID_INT_H
#include "grid.h"

enum { GV_COST_SPR_SCAN = 8 };      /* gridspr: cost units per texel read in the scan for opaque rows */
extern uint32_t tc_gv_painted;      /* pixels (rows x blocks) painted since the last reset */

enum { GV_MAX_PIECES = 32 };
typedef struct { int r0, r1; uint32_t id; } gv_pc;
typedef struct { uint32_t units, painted; int noted; gv_pc cur[GV_MAX_PIECES], prev[GV_MAX_PIECES]; int ncur, nprev; } gv_part;

typedef struct {
    const uint8_t *tex; int texmat, texw, texh, texcb, ntex; float tex_inv;   /* tex: wall bitmaps or NULL. texcb: bytes per column. tex_inv: texels per meter. */
    int flat;
    uint8_t *seen;
} gv_ext;
typedef struct {
    const tc_grid *g; const tc_cam *c;
    float f, hor, K, invK, dtex_inv, lit[6], tmax;
    int x0, x1, cw, ytop, ybot, fill, maxrec;       /* fill: the 4x4 fill pattern. A negative value selects paper. */
    int edges;
    int shade[6];                                    /* the pattern row (0 lit .. 3 shaded) of each face under the camera's sun */
    gv_part *part;                                   /* the part this copy of the view paints for (NULL outside tc_gridview) */
    int stripes;                                     /* Blocks do not cross framebuffer bytes. The first block of a stripe leaves its edge against the previous stripe to gv_edge_join. */
    gv_ext ext;
} gv;

static inline int gv_row(float y) { if (y < -4096.0f) y = -4096.0f; else if (y > 4096.0f) y = 4096.0f; int i = (int)(y - 0.5f); return i + ((float)i < y - 0.5f); }   /* ceil(y - 0.5): the first row whose center lies at or below y */
static inline float gv_yat(const gv *v, float ec, float t, float e) { return v->hor - v->f * (e - ec) / t; }
typedef struct { int x, r0, r1; } gv_rows;
typedef struct { float t, u; int mat, face, plane; } gv_wall_at;    /* t: depth. u: meters along the face. plane: coordinate of the wall plane in cells. */
typedef struct { float h, dcx, dcz; int mat, face; } gv_plane_at;   /* h: world height. dcx, dcz: the ray in cells per meter of depth. */
void gv_wall(const gv *v, gv_rows r, const tc_vcam *cam, gv_wall_at w);
/* gv_panels_load: -1 and *why for a bad panel record. gv_panel_hit: 1 and *w when the ray meets a panel between depths t and tb. */
int gv_panels_load(tc_grid *g, const char **why);
int gv_panel_hit(const gv *v, const tc_vcam *cam, int panel, float dcx, float dcz, float t, float tb, gv_wall_at *w);
void gv_plane(const gv *v, gv_rows r, const tc_vcam *cam, gv_plane_at p);
void gv_fill(const gv *v, gv_rows r);
void gv_pixel(const gv *v, int x, int y, int ink);
int gv_ink(const gv *v, int mat, int face, int tx, int ty);
int gv_pick_width(float load, float share, int cur);
typedef struct { int width, live; uint32_t frame; float us; } gv_auto;
int gv_auto_step(gv_auto *a, uint32_t frame, float load_us, float period_us);   /* Column width for a call with CAM_CW = 0. The first call of a frame selects the width from load_us, the cost of the last frame. */
void gv_auto_add(gv_auto *a, float us);
int gv_auto_cw(void);
void gv_auto_note(uint32_t units);
/* Returns 1 if rows [*a, *b) go through the portal opening, else 0. The other rows are painted as wall w or plane p. [t, tb]: plane depth. */
typedef struct { float dcx, dcz; } gv_ray;
int gv_open_wall(const gv *v, const tc_vcam *cam, gv_ray r, int side, gv_rows rows, gv_wall_at w, int *a, int *b);
int gv_open_plane(const gv *v, const tc_vcam *cam, gv_ray r, int side, gv_rows rows, float t, float tb, gv_plane_at p, int *a, int *b);
/* Portal pair of a wall and a floor or ceiling. dcx, dcz: cells per meter of depth. wall: face at t, else plane at ph. left: portals left. */
typedef struct { float dcx, dcz, t, ph; int side, wall, left; } gv_cross;
void gv_mixed(const gv *v, const tc_vcam *cam, gv_rows r, gv_cross x);
/* Returns 1 on a hit. o: as in tc_grid_ray, o[8]: key of the frame where the ray ends. td: depth where the ray meets the face of the pair. */
typedef struct { tc_side m; int ex, ez, ef; } gv_mctx;
void gv_mixed_ctx(const gv *v, const gv_cross *x, gv_mctx *c);
int gv_mixed_cast(const gv *v, const tc_vcam *cam, const gv_cross *x, const gv_mctx *c, int y, float *o, float *td);
typedef struct { tc_vcam cam; gv_cross x; int r0, r1; } gv_mix;
enum { GM_CAP = 2, GD_CAP = 12 };
void tc_gm_add(int x, const tc_vcam *cam, const gv_cross *c, int r0, int r1);
int tc_gm_count(int x);
const gv_mix *tc_gm_get(int x, int i);
const tc_grid *tc_gm_grid(void);                                              /* the grid of the last gridview of this frame, or NULL */
void tc_gm_recheck(void);                                                     /* Call before a gridspr. Drops the record if the portals of the recorded grid are not valid. */
typedef struct { int has_head, nhead, ntail; gv_pc head[GV_MAX_PIECES], tail[GV_MAX_PIECES]; } gv_stripe;
/* Edge lines: painters report pieces (rows with a surface id). gv_edge_end draws the boundaries and keeps the block for the next call. */
void gv_edge_reset(gv_part *p);
void gv_piece(const gv *v, int r0, int r1, uint32_t id);
void gv_edge_end(const gv *v, int x);
void gv_edge_join(const gv *v, uint32_t *units);                    /* Call after all parts. Draws the vertical edges between the first block of each stripe and the previous block. */
uint32_t gv_id_wall(uint32_t key, int face, int plane);
uint32_t gv_id_plane(uint32_t key, int face, float h);
#endif
