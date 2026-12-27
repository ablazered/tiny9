/* Converts the --cover picture to the cover record (TLV 0x0C, docs/cart.md "Cover"). Scaled to fit, with a paper-color margin. */
#include <string.h>
#include "cart.h"
#include "i2s.h"
#include "imgio.h"
#include "cli.h"

static int cover_record(const char *path, const char *size, const char *method, Buf *rec, char *err, size_t errn) {
    static const char *const methods[] = { "fs", "bayer", "thresh", "outline" };
    int w = 200, h = 120, m = 0;
    if (size && (sscanf(size, "%dx%d", &w, &h) != 2 || w < 1 || h < 1 || w > TC_COVER_W_MAX || h > TC_COVER_H_MAX)) { snprintf(err, errn, "--cover-size is WxH, at most %dx%d: %s", TC_COVER_W_MAX, TC_COVER_H_MAX, size); return -1; }
    if (method) {
        for (m = 0; m < 4 && strcmp(method, methods[m]); m++) {}
        if (m == 4) { snprintf(err, errn, "--cover-method is fs, bayer, thresh or outline: %s", method); return -1; }
    }
    I2sOpts o;
    i2s_defaults(&o);
    o.out_w = w; o.out_h = h; o.fit = I2S_FIT_CONTAIN; o.method = m; o.transparent = I2S_T_NONE;
    Pic pic = {0};
    I2sOut r;
    if (pic_load(path, &pic, err, errn)) return -1;
    int bad = i2s_convert(pic.gray, pic.alpha, pic.w, pic.h, &o, &r, err, errn);
    pic_free(&pic);
    if (bad) return -1;
    size_t bits = (size_t)((r.w + 7) / 8) * (size_t)r.h;
    uint8_t head[7] = { TC_CART_TLV_COVER, (uint8_t)(4 + bits), (uint8_t)((4 + bits) >> 8), (uint8_t)r.w, (uint8_t)(r.w >> 8), (uint8_t)r.h, (uint8_t)(r.h >> 8) };
    rec->n = 0;
    buf_put(rec, head, sizeof head); buf_put(rec, r.data, bits);
    i2s_free(&r);
    return 0;
}

int cover_from_opts(const Opts *o, Buf *rec, char *err, size_t errn) {
    return o->cover ? (cover_record(o->cover, o->cover_size, o->cover_method, rec, err, errn) ? -1 : 1) : 0;
}
