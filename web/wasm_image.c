/* WebAssembly exports of the `tiny9 image` converter for the "add an image" step in web/image.js. */
#include <stdlib.h>
#include <string.h>
#include "i2s.h"

#define EXPORT(n) __attribute__((export_name(n)))

static I2sOut out;
static char message[300];

EXPORT("img_alloc") uint8_t *wasm_img_alloc(uint32_t n) { return malloc(n); }
EXPORT("img_free") void wasm_img_free(uint8_t *p) { free(p); }
EXPORT("img_convert") int wasm_img_convert(const uint8_t *gray, const uint8_t *alpha, int w, int h, const int32_t *p) {
    I2sOpts o;
    i2s_defaults(&o);
    o.out_w = p[0]; o.out_h = p[1]; o.fit = p[2]; o.method = p[3]; o.bayer = p[4]; o.contrast = p[5]; o.gamma = p[6]; o.bias = p[7]; o.autolevel = p[8]; o.sharpen = p[9];
    o.solid = p[10]; o.threshold = p[11]; o.invert = p[12]; o.transparent = p[13]; o.tile_w = p[14]; o.tile_h = p[15]; o.grid_c = p[16]; o.grid_r = p[17];
    o.crop[0] = p[18]; o.crop[1] = p[19]; o.crop[2] = p[20]; o.crop[3] = p[21];
    i2s_free(&out);
    message[0] = 0;
    return i2s_convert(gray, alpha, w, h, &o, &out, message, sizeof message);
}
EXPORT("img_message") const char *wasm_img_message(void) { return message; }
EXPORT("img_info") int wasm_img_info(int k) {
    const int v[9] = {out.w, out.h, out.tw, out.th, out.planes, out.tiles, (int)out.len, out.ink, out.clear};
    return k >= 0 && k < 9 ? v[k] : -1;
}
EXPORT("img_data") const uint8_t *wasm_img_data(void) { return out.data; }
EXPORT("img_pix") const uint8_t *wasm_img_pix(void) { return out.pix; }
