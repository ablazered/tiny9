/* Pen drawing for WASM imports and Lua functions. Colors are 0..15, 7 is ink. */
#ifndef TC_P8_C_H
#define TC_P8_C_H
#include <stdint.h>
#include "cols.h"
#include "scene3.h"
#include "gray.h"

void p8_c_pset(int x, int y, int c);
void p8_c_psetc(int x, int y, int c);
int p8_c_pget(int x, int y);
void p8_c_hline(int x0, int x1, int y);
void p8_c_line(int x0, int y0, int x1, int y1, int w);
void p8_c_rect(int x0, int y0, int x1, int y1);
int p8_screen(int w, int h, int border);   /* Sets screen size and margin. border: color 0..15 or fillp pattern 16..65535. Returns -1 with no change if the size or border is invalid. */
void p8_c_rectfill(int x0, int y0, int x1, int y1);
void p8_c_rect_wh(int x, int y, int w, int h);
void p8_c_rectfill_wh(int x, int y, int w, int h);
void p8_c_circ(int x, int y, int r);
void p8_c_circfill(int x, int y, int r);
int p8_c_print(const char *s, int x, int y, int align);          /* Returns the right x. */
int p8_c_text_scaled(const char *s, int x, int y, int sx, int sy);
void p8_c_blit(const uint8_t *bits, int w, int h, int x, int y, int flags);
int p8_c_realcolors(void);                                        /* Returns whether the colors of the program are visible. */
int p8_c_blit_pal(const uint8_t *pix, int pix_len, int w, int h, int stride, int x, int y, const uint8_t *pal, int pal_len, int flags);   /* Draws a picture of palette indices as 1 bit in the picture mode of the player. Returns 0 or -1. */
int p8_c_gray(uint8_t *g, int len, const uint8_t *view, int vl, int mode, int lo, int hi);
int p8_c_shade(int v);
void p8_c_mark(int on);
void p8_c_glow(int x, int y, int rx, int ry, int amount);
void p8_c_light(int ambient, const uint8_t *lamps, int len);
int p8_c_reflect(int row, int wet, const uint8_t *map, int ml, const uint8_t *args, int al);
int p8_c_smear(uint8_t *tmp, int len, const uint8_t *args, int al);
void p8_c_tri(int x0, int y0, int x1, int y1, int x2, int y2);
void p8_c_trifill(int x0, int y0, int x1, int y1, int x2, int y2);
void p8_c_poly(const uint8_t *pts, int len, int closed);             /* pts: len bytes of little-endian int32 x, y pairs (at most TC_POLY_MAX = 512 vertices) */
void p8_c_polyfill(const uint8_t *pts, int len);
void p8_c_rspr(const uint8_t *bits, int w, int h, int x, int y, int angle, int scale_x, int scale_y, int flags);   /* angle is in 1/65536 turns, scale in 1/256. flags: BLIT_OPAQUE. */
int p8_c_textbox(const uint8_t *s, int len, int x, int y, int w, int align);       /* Returns the number of lines, or -1 when a chip without PSRAM has no free memory for the text buffer. */
int p8_c_textbox_size(const uint8_t *s, int len, int w);                           /* Returns the height of the text box in pixels (lines * font height) without drawing. */
int p8_c_text_outline(const char *s, int x, int y, int sx, int sy);
int p8_c_button_icon(int b, int x, int y);                           /* Returns the x after the icon. */
int p8_c_terrain(const uint8_t *h, int hl, const uint8_t *p, int pl, int n, const uint8_t *pats, int patl, const uint8_t *cam, int caml, const uint8_t *det, int detl, int m);
int p8_c_planet(const uint8_t *h, int hl, const uint8_t *s, int sl, const uint8_t *pats, int patl, const uint8_t *cam, int caml);
int p8_c_terrain_dist(int x);            /* Depth in meters of the ground at the top of screen column x, or -1 when terrain draws no ground there. */
/* The grid functions return 0 or -1. The ray and projection functions return their result and fill the out buffer. */
int p8_c_gridview(const uint8_t *cells, int cl, const uint8_t *mats, int ml, int w, const uint8_t *pats, int patl, const uint8_t *portals, int pl, const uint8_t *cam, int caml,
                  const uint8_t *tex, int texl, const uint8_t *panels, int panl, const uint8_t *seen, int seenl);
int p8_c_grid_ray(const uint8_t *cells, int cl, const uint8_t *mats, int ml, int w, const uint8_t *portals, int pl, const uint8_t *panels, int panl, const uint8_t *a, int al, const uint8_t *out, int ol);
int p8_c_portal_transform(const uint8_t *cells, int cl, const uint8_t *mats, int ml, int w, const uint8_t *portals, int pl, const uint8_t *chain, int chl, const uint8_t *a, int al, const uint8_t *out, int ol);
int p8_c_grid_project(const uint8_t *cells, int cl, const uint8_t *mats, int ml, int w, const uint8_t *portals, int pl, const uint8_t *cam, int caml, const uint8_t *chain, int chl,
                      const uint8_t *a, int al, const uint8_t *out, int ol);
/* Contact tests take f32 args and write f32 res (hit, then the data). They return 1 or 0, or -1 when a buffer is too short. */
int p8_c_rect_hit(const uint8_t *a, int al, const uint8_t *res, int rl);
int p8_c_circ_hit(const uint8_t *a, int al, const uint8_t *res, int rl);
int p8_c_circ_rect(const uint8_t *a, int al, const uint8_t *res, int rl);
int p8_c_seg_hit(const uint8_t *a, int al, const uint8_t *res, int rl);
int p8_c_in_poly(const uint8_t *pts, int pl, int n, const uint8_t *a, int al);
int p8_c_btn(int i);                     /* Buttons by index 0..9: held, went down (no auto-repeat), went up, repeat. */
int p8_c_btnr(int i);
int p8_c_btnp(int i, int delay, int rate);   /* True on a press. With delay > 0, also every `rate` frames (at least 1) after `delay` frames held. With delay <= 0, only on a press. */
void p8_cls(int c);
void p8_set_pen(int c);
void p8_pattern(int id);                 /* Engine patterns 1..8 apply to every drawing function. 0 restores the dither. */
void p8_fillp_opaque(int on);
void p8_draw_reset(void);                /* Resets the state for a new program: pen 7, no fill pattern, identity palette. */

/* Arrays are f32 (grids are u8), passed as pointer and byte length. Inputs are in f32 args, results in f32 res. Returns 0, a count, or -1. */
int p8_c_boxes_move(const uint8_t *boxes, int bl, int n, int i, const uint8_t *a, int al, int mask, int stride, const uint8_t *out, int ol, const uint8_t *res, int rl);
int p8_c_box_query(const uint8_t *boxes, int bl, int n, const uint8_t *a, int al, int mask, int stride, const uint8_t *out, int ol);
int p8_c_gridmove(const uint8_t *grid, int gl, int w, const uint8_t *a, int al, int cell, int mask, int oneway, int outside, const uint8_t *res, int rl);
int p8_c_gridbox(const uint8_t *grid, int gl, int w, const uint8_t *a, int al, int cell, int mask, int outside, const uint8_t *res, int rl);
int p8_c_vec_collide(const uint8_t *px, int pxl, const uint8_t *py, int pyl, const uint8_t *vx, int vxl, const uint8_t *vy, int vyl, int n, const uint8_t *grid, int gl, int gw, int cell, int mask,
                     const uint8_t *a, int al);

int p8_c_xform(const uint8_t *src, int sl, int n, const uint8_t *a, int al, const uint8_t *out, int ol, int stride);   /* f32 arrays, lengths in bytes. Returns the number of points or -1. */
int p8_c_xform3(const uint8_t *src, int sl, int n, const uint8_t *a, int al, const uint8_t *out, int ol);
int p8_c_xform_project(const uint8_t *src, int sl, int n, const uint8_t *a, int al, const uint8_t *out, int ol);

/* Array: pointer, byte length, kind (0 u8, 1 i8, 2 u16, 3 i16, 4 i32, 5 f32). Floats are in an f32 args buffer. Returns the count or -1. */
int p8_c_array_sort(const uint8_t *a, int al, int kind, int key, int desc, int stride, int n);
int p8_c_array_gather(const uint8_t *a, int al, int kind, const uint8_t *src, int sl, int skind, const uint8_t *idx, int il, int ikind, int w, int mask);
int p8_c_array_scatter(const uint8_t *a, int al, int kind, const uint8_t *idx, int il, int ikind, const uint8_t *src, int sl, int skind, int w, int mask);
int p8_c_array_select(const uint8_t *a, int al, int kind, const uint8_t *out, int ol, const uint8_t *args, int argl, int mask, int i, int n);
int p8_c_cull(const uint8_t *a, int al, int kind, int n, int stride, int field, const uint8_t *old, int ol, const uint8_t *args, int argl);

int p8_c_neighbors(const uint8_t *dst, int dl, int dkind, const uint8_t *src, int sl, int skind, int w, int r, int diag, const uint8_t *a, int al);
int p8_c_array_op(const uint8_t *a, int al, int kind, int op, const uint8_t *b, int bl, int bkind, const uint8_t *args, int argl, int i, int n, int step);
int p8_c_sample(const uint8_t *grid, int gl, int kind, int w, const uint8_t *xs, int xl, const uint8_t *ys, int yl, const uint8_t *out, int ol, int mode, int wrap);
int p8_c_drawlist(int kind, const uint8_t *list, int ll, int n, int stride, int color, int dash);   /* List of f32 records, ll bytes long. Stride 0 means the record width. Color -1 means the pen color. Returns the records drawn or -1. */
void p8_log(const char *fmt, ...);
#endif
