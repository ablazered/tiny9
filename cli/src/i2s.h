/* Converts a picture to a Tiny9 sheet: ink plane (1 = ink), then a mask plane (1 = opaque) if planes == 2. Rows are byte-padded, left pixel in the top bit. */
#ifndef I2S_H
#define I2S_H
#include <stddef.h>
#include <stdint.h>

enum { I2S_FIT_CONTAIN, I2S_FIT_COVER, I2S_FIT_STRETCH };
enum { I2S_FS, I2S_BAYER, I2S_THRESH, I2S_OUTLINE };                     /* OUTLINE: unsharp mask and Floyd-Steinberg, dark pixels stay solid (for sprites and line art) */
enum { I2S_T_AUTO, I2S_T_NONE, I2S_T_ALPHA, I2S_T_WHITE, I2S_T_PAPER };  /* AUTO: ALPHA when the source has transparent pixels, else NONE */
enum { I2S_MAX_SIDE = 4096, I2S_MAX_PIXELS = 1 << 20 };

typedef struct {
    int out_w, out_h;        /* Canvas size in pixels. One side 0: taken from the source aspect. Both 0: the largest size that fits 400 x 240. */
    int fit;
    int crop[4];             /* Source rectangle x, y, w, h. w == 0: the whole source. */
    int method, bayer;       /* Bayer matrix side: 2, 4 or 8. */
    int contrast, gamma;     /* Percent, 100 = unchanged. gamma > 100 brightens the midtones. */
    int bias;                /* -255..255 added to every gray value */
    int autolevel;           /* Histogram stretch to black and white. Cutoff at each end in 0.1 % units, 0 = off. */
    int sharpen, solid;      /* Unsharp amount in percent. Gray below solid stays ink. -1: set by method (OUTLINE: 120 and 70, else 0 and 0). */
    int threshold;
    int invert;
    int transparent;
    int tile_w, tile_h;      /* Tile size, 0 = 8 */
    int grid_c, grid_r;      /* Source grid of grid_c x grid_r equal cells, each fitted into one tile. 0 or 1: no grid. */
} I2sOpts;

typedef struct {
    int w, h, tw, th, planes, tiles;
    uint8_t *data; size_t len;
    uint8_t *pix; int ink, clear;   /* w * h preview: 0 clear, 1 paper, 2 ink. ink and clear: pixel counts. */
} I2sOut;

void i2s_defaults(I2sOpts *o);
/* gray: w * h bytes (0 = black). alpha: w * h bytes, or NULL for opaque. Returns 0, or -1 with a message in err. Free with i2s_free. */
int i2s_convert(const uint8_t *gray, const uint8_t *alpha, int w, int h, const I2sOpts *o, I2sOut *out, char *err, size_t errn);
void i2s_free(I2sOut *out);
#endif
