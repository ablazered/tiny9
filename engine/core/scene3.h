#ifndef TC_SCENE3_H
#define TC_SCENE3_H
#include <stdint.h>
#include <stddef.h>
#include "board.h"

enum { TC_TEX3 = 64, TC_TEX3_MIN = 8, TC_TEX3_MAX = 256 };                 /* Number of texture slots. Texture sides are powers of two from TC_TEX3_MIN to TC_TEX3_MAX. */
enum { TC_FACE3_FIELDS = 16 };                                             /* int16: a, b, c, d (-1: a triangle), tex (-1: flat gray), flags, light, 0, then u, v of the corners */
enum { TC_FACE3_BOTH = 1, TC_FACE3_KEY = 2, TC_FACE3_ADD = 4 };             /* BOTH: visible from both sides. KEY: texel 0 is not drawn. ADD: the light is added to the pixels already there. */
typedef struct { float x, y, z, yaw, pitch, focal; } tc_view3;              /* focal 0: 0.55 of the window's width */

enum { TC_SCENE3_BYTES_MAX = 420000, TC_GROUND_BYTES_MAX = 480 * 320 * 2 };
enum { S3_ROWS = 16, S3_SPAN = 16, S3_TRI_BYTES = 56, S3_BRIEF_BYTES = 6, S3_LINE_BYTES = 8 };
static inline int tc_scene3_tris(const tc_board *b) { return b->heap > 1024u * 1024u ? 3000 : 256; }
static inline int tc_scene3_cores(const tc_board *b) { return b->col_cores > 1 ? 2 : 1; }
static inline size_t tc_scene3_band(const tc_board *b) { const size_t w = (size_t)(b->w + 2 * S3_SPAN - 1) & ~(size_t)(S3_SPAN - 1); return w * S3_ROWS * 5 + w / S3_SPAN * S3_ROWS * S3_LINE_BYTES; }
static inline size_t tc_scene3_bytes(const tc_board *b) { return (size_t)tc_scene3_tris(b) * (S3_TRI_BYTES + S3_BRIEF_BYTES + 2 + 5 * 2) + (size_t)(b->h / 8 + 2) * 2 + tc_scene3_band(b) * (size_t)tc_scene3_cores(b) + 64; }
int tc_tex3(int id, int w, int h, const uint8_t *pix, size_t len);          /* 0, or -1: a bad argument, -2: no memory */
int tc_cam3(const tc_view3 *c);                                              /* 0, or -2: no memory */
int tc_cam3_like(const float *cam);                                         /* Camera from the gridview or terrain record of this frame (cols.h CAM_*). The drawn gridview or terrain hides faces behind it. 0 or -2. */
int tc_mesh3(const float *verts, int nv, const int16_t *faces, int nf, int first, int n, const float pose[4]);   /* pose: x, y, z, yaw. Returns the number of faces queued, or -1 before cam3 or for a corner index outside the vertices. */
int tc_draw3(int bg, int scale);                                            /* Returns the number of triangles left out because the board's lists are full, or -1 before cam3 or for a bad argument. */
int p8_c_tex3(int id, int w, int h, const uint8_t *pix, int len);            /* the calls of a WASM program (tools/api.def) */
int p8_c_cam3(const uint8_t *args, int len);
int p8_c_mesh3(const uint8_t *verts, int vl, const uint8_t *faces, int fl, int first, int n, const uint8_t *args, int len);
int p8_c_draw3(int bg, int scale);
void tc_scene3_reset(void);                                                 /* Frees the textures of the program. */
#endif
