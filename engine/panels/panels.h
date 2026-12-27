/* Panel encoders on byte buffers. `phys` is tc_screen(): 1 bit per pixel, MSB first, (w+7)/8 bytes per row, ink = 1. */
#ifndef T9_PANELS_H
#define T9_PANELS_H
#include <stddef.h>
#include <stdint.h>

/* LS027B7DH01 memory LCD: only changed rows are sent. `shown` (T9_LS027B7DH01_SHOWN_BYTES), `out` (T9_LS027B7DH01_MAX) and `phys` must be 4-byte aligned. */
#define T9_LS027B7DH01_MAX(w, h) ((size_t)1 + (size_t)(h) * (1 + (((w) + 7) / 8) + 1) + 1)
#define T9_LS027B7DH01_SHOWN_BYTES(w, h) ((size_t)(h) * ((((w) + 7) / 8 + 6) & ~3) + 4)
typedef struct { uint8_t *shown; int w, h, stride, valid, rows; } t9_ls027b7dh01;
int t9_ls027b7dh01_init(t9_ls027b7dh01 *s, uint8_t *shown, int w, int h);        /* Returns 0, or -1 when `shown` is not 4-byte aligned, h > 255, w < 1 or h < 1. */
void t9_ls027b7dh01_reset(t9_ls027b7dh01 *s);                                   /* Call when the panel content is unknown (power-up, a lost transaction). The next build sends every row. */
long t9_ls027b7dh01_build(t9_ls027b7dh01 *s, const uint8_t *phys, uint8_t *out, size_t cap, int vcom);   /* Returns bytes written, 0 when no row changed, or -1 for a wrong argument (short `cap`, `phys` or `out` not 4-byte aligned). */
static inline int t9_ls027b7dh01_rows(const t9_ls027b7dh01 *s) { return s->rows; }

/* ST7305/6: w is a multiple of 8, h of 12. `shown` mirrors panel RAM. `ink_set`: ink is a 1 bit in RAM. col0/row0: first CASET column/RASET row. */
#define T9_ST7305_BYTES(w, h) ((size_t)((w) / 2) * (size_t)((h) / 4))
typedef struct { uint32_t *shown; int w, h, col0, row0, flip, valid; } t9_st7305;
typedef struct { uint8_t caset[2], raset[2]; } t9_st7305_window;
int t9_st7305_init(t9_st7305 *s, uint32_t *shown, int w, int h, int col0, int row0, int ink_set);   /* Returns 0, or -1 when w is not a multiple of 8, h is not a multiple of 12 or an address exceeds the 6-bit CASET or 8-bit RASET. */
void t9_st7305_reset(t9_st7305 *s);                                  /* Call when the panel RAM is unknown (power-up, a lost transfer). The next build sends everything. */
long t9_st7305_build(t9_st7305 *s, const uint8_t *phys, int stride, uint8_t *out, size_t cap, t9_st7305_window *win);   /* Returns data bytes written, 0 when nothing changed, or -1 for a wrong argument (short `cap`, `stride` < (w+7)/8). */

/* SSD1306 page layout: bit 0 = top row, ink = lit. `out` takes w*((h+7)/8) bytes. Returns the byte count, or 0 for a bad size (w, h in 1..256). */
size_t t9_ssd1306_pages(const uint8_t *phys, int w, int h, int stride, uint8_t *out, size_t cap);

/* RGB565 in host byte order (swap for a big-endian bus). y0+rows <= h. `out` takes w*rows pixels. Returns the pixel count, or 0 for a bad argument. */
size_t t9_rgb565_strip(const uint8_t *phys, int w, int h, int stride, int y0, int rows, uint16_t ink, uint16_t paper, uint16_t *out, size_t cap_px);
static inline uint16_t t9_rgb565(uint32_t rgb888) { return (uint16_t)(((rgb888 >> 8) & 0xF800) | ((rgb888 >> 5) & 0x07E0) | ((rgb888 >> 3) & 0x001F)); }

/* AXS15231B: rotates the picture into native portrait rows. `rot`: 1 = clockwise, 3 = counterclockwise. Pixels are high byte first. Returns the byte count, or 0 on error. */
#define T9_AXS15231B_BAND_ROWS 16
size_t t9_axs15231b_band(const uint8_t *phys, int w, int h, int stride, int rot, int y0, int rows, uint16_t ink, uint16_t paper, uint8_t *out, size_t cap);
#endif
