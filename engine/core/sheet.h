#ifndef TC_SHEET_H
#define TC_SHEET_H
#include <stddef.h>
#include <stdint.h>

enum { TC_SHEETS = 4, TC_MAPS = 4, TC_SHEET_MAX_SIDE = 4096, TC_SHEET_MAX_PIXELS = 1 << 20, TC_MAP_MAX_CELLS = 1 << 19, TC_SHEET_MAX_TILES = 65536 };
enum { SHEET_CLEAR = 0, SHEET_PAPER = 1, SHEET_INK = 7 };
enum { SHEET_OP_AND, SHEET_OP_OR, SHEET_OP_ANDNOT, SHEET_OP_XOR, SHEET_OP_COPY };
enum { SHEET_OK = 0, SHEET_BAD_ARGS = -1, SHEET_NO_MEMORY = -2 };

typedef struct {
    int w, h, tw, th, stride, tiles_per_row, ntiles;
    uint8_t *bits, *mask;   /* h rows of stride bytes, MSB first. Every bit set in bits is also set in mask. */
    uint8_t *flags;
    uint16_t *anim;
    int edge;               /* SHEET_* value that sget returns outside the sheet (default SHEET_CLEAR) */
} tc_sheet;

void tc_sheet_reset(void);                        /* Frees every sheet and map, selects sheet 0 and map 0 and resets palt to the default. */
int tc_sheet_select(int i);                       /* Selects sheet i. An empty sheet is created as 128x128 with 8x8 tiles. */
int tc_sheet_index(void);
int tc_sheet_create(int i, int w, int h, int tw, int th);   /* Also selects sheet i. tw, th: tile size (0 = 8). */
int tc_sheet_load(int i, const uint8_t *src, size_t len, int w, int h, int tw, int th);   /* Bits plane, then an optional mask plane. */
const tc_sheet *tc_sheet_current(void);
int tc_sheet_get(int x, int y);
void tc_sheet_set(int x, int y, int v);           /* v: 0 clear, 1 paper, anything else ink. Writes outside the sheet are ignored. */
void tc_sheet_palt(int cls, int transparent);
void tc_sheet_palt_reset(void);
int tc_sheet_is_clear(int cls);
int tc_sheet_class(int color);

/* Drawing in world coordinates (camera, then clip). Tile numbers refer to the current sheet. wt, ht: size in tiles. */
void tc_sheet_spr(int n, int x, int y, float wt, float ht, int flip_x, int flip_y);
void tc_sheet_sspr(int sx, int sy, int sw, int sh, int x, int y, int dw, int dh, int flip_x, int flip_y);
extern int tc_sheet_sspr_general;                 /* test hook: nonzero sends every sspr through the general path */
/* Record: sheet (<0: current), flags, sx, sy, sw, sh, dx, dy, dw, dh, clip_y. Flags: 1 flip x, 2 flip y, 4 keep above clip_y, 8 keep below. */
enum { TC_SPRLIST_FIELDS = 11 };
void tc_sheet_sprlist(const float *rec, int n);
void tc_sheet_rspr(int n, float wt, float ht, int x, int y, int angle, int scale_x, int scale_y);   /* x, y: world position of the center. palt applies. */
void tc_sheet_map(int cx, int cy, int x, int y, int cw, int ch, int layer);   /* A layer of 0 draws every tile. Other values draw only the tiles whose flags include all bits of layer. */

void tc_sheet_tline(int x0, int y0, int x1, int y1, float mx, float my, float mdx, float mdy, int has_md, int layer);
void tc_sheet_tline_bits(int bits);               /* Coordinate unit of tline: 13 = tiles (default), 16 = pixels. */
void tc_sheet_set_edge(int v);
int tc_sheet_flags(int n);
void tc_sheet_set_flags(int n, int v);
void tc_sheet_animtile(int n, int as);            /* Makes tc_sheet_map draw tile n as tile `as`. as = n restores tile n. n < 0 restores every tile. */

int tc_sheet_font(int i, int first);              /* Makes a font from sheet i (tile cp - first is code point cp, at most 8x32) and selects it. Returns TC_FONT_SHEET or SHEET_BAD_ARGS. */
int tc_sheet_op(int op, int sx, int sy, int w, int h, int dx, int dy, int src);   /* Applies op from a rect of sheet src (-1: current) to the current sheet at dx, dy. Returns the number of pixels touched. */
int tc_sheet_count(int x, int y, int w, int h);
int tc_sheet_fill(int x, int y, int w, int h, int v);     /* v: 0 clear, 1 paper, anything else ink. The rect is cut to the sheet. Returns the number of pixels touched. */
size_t tc_sheet_pack(uint8_t *out, int x, int y, int w, int h);   /* Ink plane then mask plane, as sheet() loads them: 2 * ((w + 7) / 8) * h bytes. Pixels outside the sheet are clear. */
int tc_sheet_grab(int i, int dx, int dy, int sx, int sy, int w, int h);   /* Copies the screen or target rect at sx, sy to sheet i as opaque pixels. Returns the pixel count, or -1 if i is the target or missing. */
int tc_sheet_target(int i);                       /* Draws to sheet i until target(-1), a present or a new screen, with a fresh camera and clip. cls(0) is transparent. SHEET_OK or SHEET_BAD_ARGS. */

/* Maps of 16-bit cells. Map 0 is 128x32. map draws tile (cell & mask). Wrap bits 0 and 1 make x and y wrap around for map, mget, mset and mapmove. */
void tc_map_set_mask(int mask);
int tc_map_mask(void);
void tc_map_set_wrap(int bits);
int tc_map_wrap(void);
void tc_map_move(const float in[6], int bit, int oneway, float out[4]);      /* oneway: a flag number, or -1 */
int tc_map_select(int i);
int tc_map_size(int w, int h);
int tc_map_load(int i, const uint8_t *src, size_t len, int w, int h);   /* Loads map i from w*h little-endian u16 cells and makes map i current. */
int tc_map_get(int x, int y);
void tc_map_set(int x, int y, int n);
void tc_map_dims(int *w, int *h);
const uint16_t *tc_map_cells(void);               /* Cells of the current map, row by row. NULL when out of memory. */
void tc_map_reset(void);
#endif
