/* blit_pal draws a picture of palette indices with an RGB palette in 1 bit. Luminance 0 is black (ink, set bit) and 255 is white (paper). */
#include "gray.h"
#include "run.h"
#include "tones.h"

enum { PIC_COLS = 512, PIC_BAND_BYTES = 2048, PIC_PAL_MAX = 256, PIC_BACKDROP_WHITE = 64, PIC_PAR_JOINS = 4 };

static uint8_t pal_code[PIC_PAL_MAX];                              /* Per entry of the last palette: a 7-bit gray for tc_dots_row, or the luminance for error diffusion. */
static uint64_t pal_hash;                                          /* FNV-1a hash of the last palette, mode and backdrop. A hash saves internal RAM, which is scarce without PSRAM. */
static int pal_n;
static unsigned pal_builds;
static int pic_stored_p1, pic_pref_p1, pic_used;

static int pic_mode_ok(int m) { return m >= 0 && m < TC_PIC_MODES; }

int tc_pic_used(void) { return pic_used; }
unsigned tc_pic_palette_builds(void) { return pal_builds; }

int tc_pic_mode(void) {
    if (pic_stored_p1) return pic_stored_p1 - 1;
    return pic_pref_p1 ? pic_pref_p1 - 1 : TC_PIC_TONES;
}

int tc_pic_use(int prefer) {
    pic_used = 1;
    pic_pref_p1 = pic_mode_ok(prefer) ? prefer + 1 : 0;
    return tc_pic_mode();
}

void tc_pic_mode_set(int mode) {
    if (!pic_mode_ok(mode)) return;
    pic_stored_p1 = mode + 1;
    const char *key = tc_setting_key("pic:");
    if (key) tc_host_setting_store(key, mode);
}

void tc_pic_mode_step(int dir) {
    if (dir) tc_pic_mode_set((tc_pic_mode() + (dir < 0 ? TC_PIC_MODES - 1 : 1)) % TC_PIC_MODES);
}

void tc_pic_run_start(void) {
    pic_used = pic_pref_p1 = 0;
    pal_n = 0;
    pal_builds = 0;
    const char *key = tc_setting_key("pic:");
    const int v = key ? tc_host_setting_load(key, TC_PIC_MODES - 1) : -1;
    pic_stored_p1 = pic_mode_ok(v) ? v + 1 : 0;
}

static __attribute__((noinline)) void pal_prepare(const uint8_t *pal, int n, int mode, int backdrop) {
    uint64_t h = 1469598103934665603u ^ (uint64_t)(mode << 1 | !!backdrop) << 32;
    for (int i = 0; i < n * 4; i++) h = (h ^ pal[i]) * 1099511628211u;
    if (n == pal_n && h == pal_hash) return;
    pal_hash = h;
    for (int i = 0; i < n; i++) {
        const uint8_t *e = pal + 4 * i;                           /* 0x00RRGGBB, little-endian: B, G, R, 0 */
        int v = (54 * e[2] + 183 * e[1] + 19 * e[0]) >> 8;
        if (mode == TC_PIC_CONTRAST) v = v <= TC_CONTRAST_LO ? 0 : v >= TC_CONTRAST_HI ? 255 : (v - TC_CONTRAST_LO) * 255 / (TC_CONTRAST_HI - TC_CONTRAST_LO);
        if (backdrop && !i) v = v >= PIC_BACKDROP_WHITE ? 255 : 0;
        pal_code[i] = (uint8_t)(mode == TC_PIC_ATKINSON ? v : mode == TC_PIC_TONES ? (v * 5 >> 8) * 26 : mode == TC_PIC_BAYER || mode == TC_PIC_CONTRAST ? imax(0, ((v + 7) >> 4) * 8 - 1) : v >> 1);
    }
    pal_n = n;
    pal_builds++;
}

static void unpack_row(const uint8_t *row, int bpp, int c0, int cw, uint8_t *idx, const uint8_t *lut) {
    if (bpp == 8) { if (!lut) memcpy(idx, row + c0, (size_t)cw); else for (int i = 0; i < cw; i++) idx[i] = lut[row[c0 + i]]; return; }
    int i = 0, n = c0;
    if (bpp == 2 && lut) {
        for (; i < cw && n & 3; i++, n++) idx[i] = lut[row[n >> 2] >> (6 - 2 * (n & 3)) & 3];
        const uint8_t *p = row + (n >> 2);
        for (; i + 4 <= cw; i += 4, n += 4) { const unsigned b = *p++; idx[i] = lut[b >> 6]; idx[i + 1] = lut[b >> 4 & 3]; idx[i + 2] = lut[b >> 2 & 3]; idx[i + 3] = lut[b & 3]; }
    }
    const int per = bpp == 4 ? 1 : 2, mask = (1 << bpp) - 1;
    for (; i < cw; i++, n++) { const int v = row[n >> per] >> (8 - bpp - bpp * (n & ((1 << per) - 1))) & mask; idx[i] = lut ? lut[v] : (uint8_t)v; }
}

static __attribute__((noinline)) void pal_diffuse(uint8_t *q, int w, const uint8_t *idx, tc_diffusion *d, int backdrop) {
    if (backdrop) diffuse(q, w, idx, d, 1, 255, 1, 256, 0); else diffuse(q, w, idx, d, 1, 255, 0, 256, 0);
}

/* The parts write separate framebuffer rows, so two cores can run them. Error diffusion uses one part and processes the rows in order. */
typedef struct { const uint8_t *pix; const tc_dots *dots; int64_t x0, y0; int stride, bpp, mode, backdrop, cx0, cx1, blit_flags, ry[TC_PAR_MAX + 1]; uint32_t units[TC_PAR_MAX]; } pal_job;

static void pal_rows(void *ctx, int part) {
    pal_job *const j = ctx;
    const int mode = j->mode, cx0 = j->cx0, cx1 = j->cx1, cy0 = j->ry[part], cy1 = j->ry[part + 1];
    /* The work buffers are on the stack, so their size depends on the area of the part. The task stack is 16 KB on boards without PSRAM. */
    const int cols = cx1 - cx0 < PIC_COLS ? cx1 - cx0 : PIC_COLS, band_bytes = PIC_BAND_BYTES < ((cols + 7) >> 3) * (cy1 - cy0) ? PIC_BAND_BYTES : ((cols + 7) >> 3) * (cy1 - cy0);
    uint32_t gray[(cols + 7) / 8 * 2]; uint8_t *const idx = (uint8_t *)gray, band[band_bytes];
    int16_t atk_buf[mode == TC_PIC_ATKINSON ? 3 : 1][mode == TC_PIC_ATKINSON ? cols + 4 : 1];
    memset(gray, 0, sizeof gray);
    uint32_t units = TC_PAL_UNITS(mode, (uint32_t)(cx1 - cx0) * (uint32_t)(cy1 - cy0));
    for (int cs = cx0; cs < cx1; cs += PIC_COLS) {
        const int cw = cx1 - cs < PIC_COLS ? cx1 - cs : PIC_COLS, bstride = (cw + 7) >> 3, rows = band_bytes / bstride;
        tc_diffusion e = { pal_code, 255, j->backdrop ? 1 : 0, 256, { atk_buf[0], NULL, NULL } };
        if (mode == TC_PIC_ATKINSON) { memset(atk_buf, 0, sizeof atk_buf); e.e[1] = atk_buf[1]; e.e[2] = atk_buf[2]; }
        for (int ry = cy0; ry < cy1; ry += rows) {
            const int n = cy1 - ry < rows ? cy1 - ry : rows;
            for (int k = 0; k < n; k++) {
                uint8_t *const out = band + (size_t)k * (size_t)bstride;
                unpack_row(j->pix + (size_t)(ry + k - j->y0) * (size_t)j->stride, j->bpp, (int)(cs - j->x0), cw, idx, j->dots ? pal_code : NULL);
                if (j->dots) tc_dots_row(out, bstride, gray, j->dots, ry + k, 0, 0); else pal_diffuse(out, cw, idx, &e, j->backdrop);
            }
            units += blit_rows_units(band, NULL, bstride, 0, 0, cw, n, cs, ry, j->blit_flags, tc.color);
        }
    }
    j->units[part] = units;
}

#ifdef TC_TRUE_TONES
static void pal_colors(const uint8_t *pix, int bpp, int stride, int x0, int y0, int cx0, int cy0, int cx1, int cy1, const uint8_t *pal, int flags) {
    if (!tc.over || tc.maskp != tc.over) return;
    const int all = flags & (TC_OPAQUE | TC_PAL_COLOR);
    for (int r = cy0; r < cy1; r++) {
        const uint8_t *const row = pix + (size_t)(r - y0) * (size_t)stride;
        for (int c = cx0; c < cx1; c++) {
            uint32_t v;
            if (bpp == 16) { const uint8_t *p = row + 2 * (c - x0); const uint32_t t = p[0] | (uint32_t)p[1] << 8; v = (t >> 11) * 255 / 31 << 16 | (t >> 5 & 63) * 255 / 63 << 8 | (t & 31) * 255 / 31; }
            else {
                uint8_t i;
                unpack_row(row, bpp, c - x0, 1, &i, NULL);
                const uint8_t *const e = pal + 4 * i;
                if (flags & TC_PAL_COLOR && e[3] & 1) continue;
                v = (uint32_t)e[2] << 16 | (uint32_t)e[1] << 8 | e[0];
            }
            if (all || (tc.fb[r * tc.stride + (c >> 3)] >> (7 - (c & 7)) & 1) == (tc.color != 0)) tc_tone_px(c, r, v);
        }
    }
}
#endif

int tc_blit_pal(const uint8_t *pix, int pix_len, int w, int h, int stride, int x, int y, const uint8_t *pal, int pal_len, int flags) {
    const int depth = flags & TC_PAL_DEPTH_MASK, color = flags & TC_PAL_COLOR, rgb = depth == TC_PAL_RGB565, bpp = rgb ? 16 : 8 >> depth;
    if ((rgb && !color) || w < 1 || h < 1 || w > TC_MAX_SPRITE || h > TC_MAX_SPRITE || stride < 0) return -1;
    const int64_t row_bytes = ((int64_t)w * bpp + 7) >> 3;
    if (stride < row_bytes || pix_len < (int64_t)(h - 1) * stride + row_bytes || (!rgb && pal_len < 4 << bpp)) return -1;
    if (color && !tc_tones()) return 0;
    const int backdrop = flags & TC_PAL_BACKDROP;
    int mode = 0;
    if (!color) { mode = tc_pic_use((flags >> TC_PAL_PREFER_SHIFT & TC_PAL_PREFER_MASK) - 1); pal_prepare(pal, 1 << bpp, mode, backdrop); }
    tc_scale();
    const int64_t x0 = (int64_t)x - tc.cam_x, y0 = (int64_t)y - tc.cam_y;
    const int cx0 = (int)(x0 > tc.clip_x0 ? x0 : tc.clip_x0), cx1 = (int)(x0 + w < tc.clip_x1 ? x0 + w : tc.clip_x1);
    const int cy0 = (int)(y0 > tc.clip_y0 ? y0 : tc.clip_y0), cy1 = (int)(y0 + h < tc.clip_y1 ? y0 + h : tc.clip_y1);
    if (cx1 <= cx0 || cy1 <= cy0) return 0;
#ifdef TC_TRUE_TONES
    if (color) { pal_colors(pix, bpp, stride, (int)x0, (int)y0, cx0, cy0, cx1, cy1, pal, flags); return 0; }
#endif
    pal_job job = { pix, mode == TC_PIC_ATKINSON ? NULL : tc_dots_of(mode, 0, 127, cx0, 1), x0, y0, stride, bpp, mode, backdrop, cx0, cx1, TC_BLIT_SKIP_CLEAR | (flags & TC_OPAQUE ? 0 : TC_BLIT_SKIP_PAPER), { cy0, cy1, cy1 }, { 0 } };
    const int parts = mode != TC_PIC_ATKINSON && cy1 - cy0 >= 2 && TC_PAL_UNITS(mode, (uint32_t)(cx1 - cx0) * (uint32_t)(cy1 - cy0)) >= (uint32_t)PIC_PAR_JOINS * TC_COST_PAR_JOIN ? tc_par_parts() : 1;
    if (parts > 1) job.ry[1] = cy0 + (cy1 - cy0) / 2;
    tc_par_run(pal_rows, &job, parts);
    tc_par_charge(job.units, parts);
#ifdef TC_TRUE_TONES
    pal_colors(pix, bpp, stride, (int)x0, (int)y0, cx0, cy0, cx1, cy1, pal, flags);
#endif
    return 0;
}
