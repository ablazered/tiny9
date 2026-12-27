/* Grid renderer (gridview, gridspr) and gameplay calls on the same cells. float32 without fused multiply-add: the same picture on every target. */
#ifndef TC_GRID_H
#define TC_GRID_H
#include <string.h>
#include "cols.h"

enum { GRID_E, GRID_N, GRID_W, GRID_S, GRID_FLOOR, GRID_CEIL };          /* faces: E is +x, N is +z */
enum { GRID_PORTAL_FIELDS = 18, GRID_MAX_RECURSE = 8, GRID_MAX_PORTALS = 32, GRID_SPR_FIELDS = 14, GRID_OUT_FIELDS = 16, GRID_PANEL_FIELDS = 8, GRID_MAX_PANELS = 512, GRID_PANEL_SLOTS = 1024 };

/* cells: f32, w*h*2 values (floor and ceiling in meters, ceiling <= floor: solid). The length is exact: h = cells.len / 8 / w. mats: u8, w*h*6 values (faces E N W S floor ceiling, material ids 1..k). The length is exact. pats: u16, 4 per material. portals: f32 records of GRID_PORTAL_FIELDS values: [0 ax, 1 az, 2 faceA, 3 bx, 4 bz, 5 faceB, 6 rot, 7 format, 8 cell, 9 oval, 10..13 box A (a0 a1 b0 b1), 14..17 box B]. format equals GRID_PORTAL_FIELDS. A record with another format value is refused. For a wall face, the record gives the solid cell and the face toward the open cell. Faces 4 and 5 are the floor and ceiling of an open cell. The opening of an end is a box in face coordinates. a: across the face in cells, 0 = middle, along r = u x n. b: up a wall in absolute meters, or along u on a floor or ceiling in cells from the cell middle. Mixed pair (wall and floor or ceiling): u of the floor or ceiling end is the azimuth of `rot` quarter turns. Pair of floor or ceiling ends: u is east at end A and the image of east at end B. oval = 1: the opening is the ellipse inscribed in the box. a0 = a1 (or b0 = b1): no limit on that axis, so the opening spans the whole face. The whole face is a0..a1 = -0.5..0.5. The whole b range is the full height for a wall-wall end, the open cell's floor up to one cell for the wall end of a mixed pair, and the whole cell for a floor or ceiling end. Outside the opening the face keeps its normal surface. The two opening centers (box centers, on a wall the middle of b) map onto each other. Wall-wall pair: if both ends have a height range (b0 < b1), the height centers map onto each other. Otherwise floor maps to floor. cell: meters per cell. A mixed pair (a 3D rotation) needs this value, equal to CAM_CELL. */
static inline int tc_grid_dx(int f) { return (f & 1) ? 0 : 1 - (f & 2); }
static inline int tc_grid_dz(int f) { return (f & 1) ? 1 - (f & 2) : 0; }
static inline int tc_grid_face_in(int dir) { return (dir + 2) & 3; }
/* Wall bitmaps, panels and visited cells (used by gridview, grid_ray reads only the panels). tex: u8 bitmaps of cam texw x texh texels, stored one after another. A bitmap is texw columns of ceil(texh / 8) bytes. The top row is the most significant bit of the first byte of a column, 1 = ink. A wall with material id m >= cam texmat (0: no bitmaps) draws bitmap m - texmat, or the last bitmap if the index is too large. The texel is column floor(u / texs), row floor(h / texs). Bitmaps repeat and are anchored at the world origin. Faces N and W are mirrored so that a picture reads the same from every side. texs: meters per texel (cam texs or cell / texw). The pats of a bitmap material are not read. panels: f32 records of GRID_PANEL_FIELDS values [0 cx, 1 cz, 2 axis, 3 offset, 4 slide, 5 mat_lo, 6 mat_hi, 7 flags]. flags is 0. Any other value is refused. A panel is a thin wall in the open cell (cx, cz), from floor to ceiling. axis is the axis of the plane's normal. axis 0: plane x = cx + offset (faces east and west). axis 1: plane z = cz + offset (faces north and south). offset: 0..1 across the cell. The panel covers the cell width from `slide` to 1 + slide (slide -1..1). The part outside the cell is cut off. A change of slide moves the panel like a sliding door, together with its picture: u = (position along the cell - slide) * cell. mat_lo: material of the face hit by rays traveling toward higher x (axis 0) or z (axis 1). mat_hi: material of the other face. At most one panel per cell and GRID_MAX_PANELS panels in total. gridview and grid_ray both use the panels. A ray that hits a panel returns the face, the panel's cell and u (cells from the panel start), before anything farther in the cell. seen: u8, one per cell. The call sets nonzero each cell that a column ray enters: the camera cell, every cell passed and the cell of the wall or panel hit. The call never clears seen. With seen, the column width is 1 (cam cw 0 means 1), so that the cells are exact. */
typedef struct { uint16_t slot[GRID_PANEL_SLOTS]; int32_t cell[GRID_MAX_PANELS]; } tc_ptab;
typedef struct { tc_bytes cells, mats, pats, portals; int w, h; tc_bytes tex, panels; uint8_t *seen; size_t nseen; const tc_ptab *ptab; } tc_grid;
/* Reads float i of an f32 view. WASM memory can be unaligned, and the S3 has no unaligned loads. */
static inline float tc_grid_ldf(const tc_bytes *b, size_t i) {
    if (((uintptr_t)b->p & 3) == 0) return ((const float *)(const void *)b->p)[i];
    float f;
    memcpy(&f, b->p + 4 * i, 4);
    return f;
}
int tc_grid_check(const tc_grid *g, const char **why);
/* Checks the panel records, builds *t and points g->ptab to t. Without panels g->ptab is NULL. */
int tc_grid_panels(tc_grid *g, tc_ptab *t, const char **why);
int tc_grid_ray_panels(tc_grid *g, const char **why);
int tc_grid_panel_at(const tc_grid *g, size_t ci);
/* Ray (px, pz) + s (dx, dz) in cells, s in [t, tb). Returns the panel face hit or -1. Sets *tp and *across (cells from panel start). */
int tc_grid_panel_hit(const tc_grid *g, int panel, float px, float pz, float dx, float dz, float t, float tb, float *tp, float *across);

/* a rigid motion of the world: (x, z) -> (a x + b z + ox, c x + d z + oz), h -> hs h + hoff (hs = -1: upside down) */
typedef struct { float a, b, c, d, ox, oz, hs, hoff; } tc_xf;
/* side = 2 * portal: A to B (a ray that hits face A). side = 2 * portal + 1: B to A. Returns 0 if side is out of range. */
int tc_grid_xf(const tc_grid *g, int side, tc_xf *xf);
int tc_grid_portals(const tc_grid *g);
int tc_grid_portal_at(const tc_grid *g, int cx, int cz, int face);            /* the side that a ray hitting this face of this cell takes, or -1 */
int tc_grid_exit(const tc_grid *g, int side, int *cx, int *cz, int *face);     /* Open cell where a ray continues after passing side, and the exit face (floor or ceiling of that cell for a plane portal). */
void tc_xf_inverse(const tc_xf *m, tc_xf *out);
/* One portal side: 2D motion xf. Mixed pair: 3D rotation r (row major, on x*cell, z*cell, h in meters) and offset t (meters). */
typedef struct { tc_xf xf; float r[9], t[3], k, ik; int mixed; } tc_side;
int tc_grid_side(const tc_grid *g, int side, tc_side *s);
void tc_side_apply(const tc_side *s, int kind, float *x, float *z, float *h);  /* kind 0 point, 1 vector (x, z in cells per unit, h meters per unit) */
typedef struct { float a0, a1, b0, b1, cx, cz, rx, rz, ux, uz; int oval, plane, cut, hrange; } tc_open;      /* hrange: a wall end whose height range is known (given, or the window of a mixed pair) */
void tc_grid_rec(const tc_grid *g, int i, int *r);                           /* Reads the seven integers of pair i: ax az faceA bx bz faceB rot. */
int tc_grid_opening(const tc_grid *g, int side, tc_open *o);
void tc_open_center(const tc_open *o, float *x, float *z);
int tc_open_span(const tc_open *o, float a, float *lo, float *hi);           /* A wall end: the open heights at across position a (cells). Returns 0 when there are none. */
int tc_open_line(const tc_open *o, float a, float b, float da, float db, float *t0, float *t1);   /* A floor or ceiling end: the range of t where the line (a + t da, b + t db) is inside the opening. Returns 0 when there is none. */
int tc_open_has(const tc_open *o, float a, float b);
int tc_grid_open_at(const tc_grid *g, int side, float x, float z, float h);  /* True when a ray that meets the face of this side at grid point (x, z in cells, h in meters) goes through. */
void tc_xf_point(const tc_xf *m, float *x, float *z, float *h);
void tc_xf_vector(const tc_xf *m, float *x, float *z, float *h);
uint32_t tc_grid_key(uint32_t parent, int side);                             /* Key 0 is the camera's frame. */

typedef struct { float px, pz, fx, fz, rx, rz, h, hs; uint32_t key; } tc_vcam;
void tc_vcam_make(const tc_cam *c, tc_vcam *v);
void tc_vcam_through(tc_vcam *v, const tc_xf *m, int side);
/* x and z are in cells, h is in meters. The pitch is sheared. Returns 0 when the point is behind the camera. */
int tc_vcam_project(const tc_cam *c, const tc_vcam *v, float x, float z, float h, float *sx, float *sy, float *depth);

int tc_gridview(const tc_grid *g, const tc_cam *c, const char **why);
/* Like tc_grid_ray, but from cell (cx, cz), without face skip, across at most maxcross portals. The key in o[8] continues from key0. */
int tc_grid_ray_from(const tc_grid *g, float x, float z, float h, float dx, float dz, float dh, float maxs, int cx, int cz, int skip, int maxcross, uint32_t key0, float *o);
/* Gameplay ray. When g->ptab is set, the ray also meets its panels (the face, the panel's cell, u = cells from the panel's start). o = out[GRID_OUT_FIELDS]: 0 face + 1 of the hit (0: none), 1 distance parameter, 2 cx, 3 cz, 4 hit x, 5 hit z, 6 hit h, 7 portals crossed, 8 key, 9 u along the face (cells), 10..15 position and direction after the last crossing (x, z, h, dx, dz, dh). With no hit, 1 is maxs and 4..6 are the end point of the ray, in the frame after the last crossing, unless the ray left the grid. */
int tc_grid_ray(const tc_grid *g, float x, float z, float h, float dx, float dz, float dh, float maxs, float *o);
/* chain: sides in the order passed. inverse: apply the inverse motion. kind: 0 point, 1 vector. o = x, z, h, key, hs. */
int tc_grid_transform(const tc_grid *g, const float *chain, int n, int inverse, int kind, float x, float z, float h, float *o);
int tc_grid_project(const tc_grid *g, const tc_cam *c, const float *chain, int n, float x, float z, float h, float *o);   /* o = sx, sy, depth, key */

/* Column record: the open rows [yt, yb) of screen block x behind everything nearer than depth t in frame key. */
void tc_gd_begin(const tc_grid *g, int x0, int cw);       /* tc_gridspr reads the views of g until the next frame. The caller must keep the arrays alive until then. */
void tc_gd_add(int x, uint32_t key, float t, int yt, int yb);
int tc_gd_rows(int x, uint32_t key, float t, int *yt, int *yb);               /* Returns 0 when frame key is not in this column before depth t. */
int tc_gridspr(const float *rec, int n, const tc_cam *c);
#endif
