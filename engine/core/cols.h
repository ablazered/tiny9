/* Column renderers for terrain and planet. They use float32 only and no fused multiply-add, so pictures are the same on every target. */
#ifndef TC_COLS_H
#define TC_COLS_H
#include <stddef.h>
#include <stdint.h>

/* Camera record: array(CAM_FIELDS, "f32"). Grid frame: x east, z north, in cell units. Other lengths are in meters. Yaw and tilt are sines and cosines. */
enum {
    CAM_EX, CAM_EZ,
    CAM_CELL, CAM_H,                /* meters per cell, camera height above the datum */
    CAM_YAW_S, CAM_YAW_C,           /* forward direction on the grid: (east, north) = (yaw_s, yaw_c) */
    CAM_TILT_S, CAM_TILT_C,         /* downward tilt of the optical axis */
    CAM_FOCAL, CAM_CX, CAM_CY,      /* pinhole: focal length and center, pixels */
    CAM_R,                          /* body radius for the curvature drop d*d/(2R), 0 = flat */
    CAM_T0, CAM_STEP, CAM_REL,      /* march: first distance, shortest step (m), longest step as a share of the distance (with CAM_YSTEP 0: step is max(STEP, t * REL)) */
    CAM_SUN_E, CAM_SUN_N, CAM_SUN_U,
    CAM_TMAX,                       /* maximum distance (m). 0 in terrain: the horizon (R > 0) or 1.5 grid widths. 0 in gridview: 10 000 m. */
    CAM_CW,                         /* terrain, gridview: column width in pixels, at least 1. In terrain, 0: tc_col_auto chooses from a budget of samples, with hysteresis. */
    CAM_DTEX, CAM_DAMP,             /* detail texture: meters per texel, amplitude in shades */
    CAM_NIGHT,                      /* 4x4 pattern for ground the sun does not light. Negative: none (the darkest shade). */
    CAM_FLAGS,
    CAM_HAZE0, CAM_HAZEN,           /* haze: start distance (m) and the length over which the ink thins out */
    CAM_LAT, CAM_LON, CAM_AZ,       /* planet: latitude and longitude of the point below the camera, azimuth of grid north from true north (radians, clockwise) */
    CAM_BLOCK,                      /* planet: pixels per ray, at least 1. 0: chosen by the call from a budget of rays. */
    CAM_HSCALE, CAM_HOFF,           /* planet: meters = hoff + hscale * height level */
    CAM_GW, CAM_GH,                 /* planet: columns and rows of the global grids */
    CAM_YSTEP,                      /* terrain: screen rows between consecutive march samples (1 = a sample per row, exact). 0 = steps of CAM_STEP and CAM_REL only. */
    CAM_RECURSE,                    /* gridview: how many portals a ray may pass in a row, at most GRID_MAX_RECURSE (0: a portal is drawn as the fill pattern CAM_NIGHT) */
    CAM_TEXMAT, CAM_TEXW, CAM_TEXH, /* gridview: first material id that is a bitmap from the tex array (0: none), bitmap columns and rows (1..256) */
    CAM_TEXS,                       /* gridview: meters per texel of the bitmaps (0: one cell across, cell / texw) */
    CAM_FIELDS = 41
};
enum { COL_RIDGE = 1, COL_HAZE = 2, COL_NEAREST = 4, COL_REFINE = 8, COL_EDGES = 16, COL_FLAT = 32, COL_SOLID = 64 };   /* RIDGE: crest lines. NEAREST: cell heights. REFINE (planet): 2nd ray-sphere hit. EDGES (gridview): outlines. FLAT: screen-fixed floors and ceilings. */

typedef struct { float v[CAM_FIELDS]; float sun[3]; } tc_cam;
typedef struct { const uint8_t *p; size_t len; } tc_bytes;                  /* a view of memory that may be unaligned (WASM) */

/* Parses CAM_FIELDS floats (short records leave the rest 0). Returns 0, or -1 with *why set for an unusable record. */
int tc_cam_parse(const tc_bytes *raw, tc_cam *c, const char **why);
/* Screen point and depth zc of the grid point (gx, gz in cells, h in meters above the datum). Returns 0 for a point behind the camera. */
int tc_cam_project(const tc_cam *c, float gx, float gz, float h, float *sx, float *sy, float *zc);

typedef struct { tc_bytes h, mat, pats, detail; int n, m; } tc_terrain_in;   /* h: f32 n*n. mat: u8 n*n (1..k). pats: u16 k*4. detail: u8 m*m or empty. */
typedef struct { tc_bytes h, mat, pats; } tc_planet_in;                      /* h: u8, mat: u8 (1..k), both gw*gh, rows from the south pole, columns from longitude -180. pats: u16 k*4. */
int tc_terrain(const tc_terrain_in *in, const tc_cam *c, const char **why);
int tc_planet(const tc_planet_in *in, const tc_cam *c, const char **why);

#define TC_COL_NONE 32767
/* Top terrain row in column x (large: none) and its depth in meters (negative: none). Valid only in the frame (cls) of the terrain draw. */
int tc_col_top(int x);
float tc_col_depth(int x);

/* var, fixed: the cost of the call in pixel units at width 1, and the part of the cost that does not shrink with the width. */
typedef struct { int width; uint32_t epoch; } tc_auto;
int tc_col_auto(tc_auto *st, float var, float fixed, int budget_us, int pw, int parts);
enum { TC_TERRAIN_BUDGET_US = 36000, TC_PLANET_BUDGET_US = 23000 };

/* Parts write disjoint framebuffer bytes. Part 0 runs on the caller, the others on a worker. All are done on return (weak default: serial). */
enum { TC_PAR_MAX = 2 };
typedef void (*tc_par_fn)(void *ctx, int part);
void tc_host_parallel(tc_par_fn fn, void *ctx, int parts);
int tc_par_parts(void);
void tc_par_set_max(int n);
int tc_par_stripes_ok(int cw, int x0);                                    /* Nonzero when blocks of cw columns from x0 never cross a framebuffer byte (cw 1, 2, 4, 8, aligned to x0). */
static inline int tc_par_mine(int x, int part, int parts) { return ((x >> 3) % parts) == part; }
int tc_par_busy_permille(void);                                           /* Time factor of the longest part in thousandths: 1000 when the second core is free, up to 2000. */
void tc_par_run(tc_par_fn fn, void *ctx, int parts);
void tc_par_charge(const uint32_t *units, int parts);
void tc_col_begin(void);                                                  /* Prepares the depth buffer for the current frame (cleared on the first call of a frame). Call before the parts run. */

void tc_col_load_pats(const tc_bytes *pats);                              /* Copies the patterns into an aligned table for tc_col_pattern (up to 256 materials). */
void tc_col_span(int x, int y0, int y1, uint16_t pat, int haze);          /* Rows [y0, y1) of column x. The caller applies the clip. haze: 16 = none, 0 = all paper. */
void tc_col_run(int x, int y0, int y1, unsigned ink);
void tc_col_set(int x, int top, float depth);
/* Open rows [top, bottom) behind depth t, nearest first (-1: no gridview). Ground depth per row (0: none, NULL: no solid terrain). */
enum { TC_OPENINGS = 16 };
typedef struct { float t; int top, bottom; } tc_opening;
#define TC_NEAR3 0.25f                                                    /* meters: textured 3D draws nothing nearer */
static inline uint16_t tc_depth16(float t) { return t > TC_NEAR3 ? (uint16_t)(1.0f + TC_NEAR3 / t * 65534.0f) : 65535; }
int tc_gd_open(int x, tc_opening *o);
const uint16_t *tc_ground_column(int x);
int tc_col_fresh(void);
#endif
