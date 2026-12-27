/* A gray has 7 bits: 0 is black (ink), 127 is white (paper). */
#ifndef TC_GRAY_H
#define TC_GRAY_H
#include <stddef.h>
#include <stdint.h>

/* t is added to four grays at once: a sum with the top bit set is white. One word per row of 4 x 4 pixels. x: five-tone mode only, else 0. */
typedef struct { uint32_t t[4], x[2][2]; } tc_dots;
/* Dots for a pic.h mode other than TC_PIC_ATKINSON. Gray <= lo: black, >= hi: white. ax: screen column. flat: contrast is applied. Valid until the next call. */
const tc_dots *tc_dots_of(int mode, int lo, int hi, int ax, int flat);
/* Writes n bytes of ink bits of row y. g is word aligned. 8 grays per byte (4 with half: each pixel twice). sh 1: the grays have 8 bits. */
void tc_dots_row(uint8_t *q, int n, const uint32_t *g, const tc_dots *d, int y, int sh, int half);
/* Atkinson dithering, rows in order. e: 3 rows of w + 4 errors, zeroed first. lut[g & mask] < flat0 or >= flat1: plain black or white, no error. */
typedef struct { const uint8_t *lut; int mask, flat0, flat1; int16_t *e[3]; } tc_diffusion;
void tc_diffuse_row(uint8_t *q, int w, const uint8_t *g, tc_diffusion *d, int half);

enum { TC_LIGHTS = 16 };

/* Canvas byte: gray in bits 0-6, mark() in bit 7. x, w * scale: multiples of 8 unless full screen. g, stride: multiples of 4. Used until tc_gray_show. */
int tc_gray_begin(uint8_t *g, int stride, int x, int y, int w, int h, int scale, int prefer, int lo, int hi);
void tc_gray_show(void);
void tc_gray_cls(int v);
void tc_gray_stop(void);
void tc_gray_moved(uintptr_t from, size_t n, const void *to);      /* Call when n bytes at from move to `to` (memory.grow), so that the canvas moves with them. */
void tc_glow(int x, int y, int rx, int ry, int amount);
void tc_light(int ambient, const int32_t *lamp, int n);
int tc_reflect(int row, int wet, const uint8_t *map, const float v[5]);
int tc_smear(uint8_t *tmp, int len, float x, float y, float amount);
#endif
