#ifndef I2S_INT_H
#define I2S_INT_H
#include "i2s.h"

typedef struct { int x, y, w, h; } I2sRect;
typedef struct { int w, h; uint8_t *g, *a; } I2sCanvas;     /* g is gray (composited on white) and a is alpha, w * h bytes each. */

void i2s_render(I2sCanvas *cv, I2sRect dst, const uint8_t *gray, const uint8_t *alpha, int stride, I2sRect src);
void i2s_tone(I2sCanvas *cv, const I2sOpts *o);
void i2s_sharpen(I2sCanvas *cv, I2sRect r, int pct);

void i2s_dither(const I2sCanvas *cv, I2sRect r, const I2sOpts *o, int solid, uint8_t *ink);   /* ink has cv->w * cv->h bytes (1 = ink). The function writes the bytes inside r. */
void i2s_flood_white(const I2sCanvas *cv, uint8_t *mask);   /* Sets mask to 0 for near-white pixels connected to the border, else to 1. */
#endif
