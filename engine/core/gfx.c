#include "tc.h"
#include "tc_state.h"
#include "gfx_cost.h"
#include "blit.h"
#include "algo_cost.h"
#include "arena.h"
#include "gray.h"

tc_state_t tc;
tc_chip_work tc_chip_acc;
uint32_t *const tc_lua_ccalls_p = &tc_chip_acc.ccalls;   /* The Lua core (third_party/lua/ldo.c) counts its calls into C here. */

/* The Lua library reports costly conversions (number to string, string.format) here. The cost is in pixel units. */
void tc_lua_charge_tostr(int is_float, int len) {
    tc_chip_acc.pixels += is_float ? (uint32_t)(TC_LIB_FLT2STR_BASE + TC_LIB_FLT2STR_CHAR * len) : (uint32_t)(TC_LIB_INT2STR_CHAR * len);
}
void tc_lua_charge_lib(int what) {
    tc_chip_acc.pixels += what == 'a' ? TC_LIB_ATAN : what == 't' ? TC_LIB_ATAN2 : what == 'l' ? TC_LIB_LOG : what == 'g' ? TC_LIB_GMATCH_STEP : 0;
}
void tc_lua_charge_format(int conv) {
    switch (conv) {
        case 0: tc_chip_acc.pixels += TC_LIB_FORMAT_CALL; break;
        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': case 'c': tc_chip_acc.pixels += TC_LIB_FORMAT_INT; break;
        case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A': tc_chip_acc.pixels += TC_LIB_FORMAT_FLOAT; break;
        default: break;
    }
}
TC_STATE const tc_board *tc_board_cur = TC_BOARD_FIRST;
TC_STATE uint32_t tc_lua_mem_cap = TC_BOARD_FIRST->heap;

static const uint8_t std_pat[9][8] = {
    {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55},
    {0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22},
    {0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD},
    {0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00},
    {0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA},
    {0x88, 0x44, 0x22, 0x11, 0x88, 0x44, 0x22, 0x11},
    {0x88, 0x00, 0x00, 0x00, 0x88, 0x00, 0x00, 0x00},
};

__attribute__((weak)) int tc_hints_zone(void) { return 0; }   /* Weak defaults for a build of this file alone. sys.c (core/hints.inc) has the real definitions. */
__attribute__((weak)) int tc_hints_zone_logical(void) { return 0; }
int tc_game_h(void) { return tc_phys_h() - tc_hints_zone(); }

static int set_screen_in(int w, int h, int z) {
    int k = tc_fit_scale(tc_phys_w(), tc_phys_h(), w, h + z);
    if (!k) return -1;
    tc_surface_end();
    tc.gp = NULL;
    tc.fb = tc_arena_blocks()->fb;
    tc.fbp = tc.fb;
    tc.maskp = TC_OVER;
    tc_modes(16, TC_DRAW_INK);
    tc.outline = tc.ring = 0;
    tc.text_step = tc.icons = 0;
    tc.scale = k;
    tc.w = w;
    tc.h = h;
    tc.stride = (w + 7) / 8;
    tc.color = 1;
    tc.cam_x = tc.cam_y = 0;
    memcpy(tc.pat, std_pat[0], 8);
    memset(tc.skip, 0, 8);
    memset(tc.border, 0, 8);
    tc.opaque = 0;
    tc.font = 0;
    tc_clip_reset();
#ifdef TC_TRUE_TONES
    tc_tones_begin();
#endif
    tc_cls(0);
    return 0;
}

int tc_set_screen(int w, int h) { return set_screen_in(w, h, tc_hints_zone_logical()); }
int tc_set_screen_phys(void) { return set_screen_in(tc_phys_w(), tc_phys_h(), 0); }

int tc_set_scale(int s) {
    if (s < 1 || s > 4) return -1;
    return tc_set_screen(tc_phys_w() / s, tc_phys_h() / s - tc_hints_zone_logical());
}

#include "blocks.inc"

static void ensure_init(void) {
    if (!tc.scale) tc_set_screen(tc_phys_w(), tc_phys_h() - tc_hints_zone_logical());
}

void tc_set_border(const uint8_t pat[8]) { ensure_init(); memcpy(tc.border, pat, 8); }
int tc_scale(void) { ensure_init(); return tc.scale; }
int tc_width(void) { ensure_init(); return tc.w; }
int tc_height(void) { ensure_init(); return tc.h; }
const uint8_t *tc_framebuffer(void) { ensure_init(); return tc.fb; }
int tc_fb_stride(void) { ensure_init(); return tc.stride; }

uint32_t tc_cls_epoch;

void tc_gray_cls(int v) { memset(tc.gp, v | tc.mark, (size_t)tc.gstride * (size_t)tc.h); tc_chip_acc.pixels += (uint32_t)tc.gstride * (uint32_t)tc.h * TC_COST_CLS_BYTE_64THS / 64; }
void tc_gray_bits(int x, int y, unsigned ink, unsigned paper) {
    const int under = tc_gray_paper();
    uint8_t *d = tc.gp + (size_t)y * (size_t)tc.gstride + x;
    for (unsigned all = ink | paper, m = 0x80; m && all & (2 * m - 1); m >>= 1, d++) if (all & m) tc_gray_put(d, ink & m ? tc.tone : under);
}

void tc_cls(int c) {
    ensure_init();
    tc_cls_epoch++;
    if (tc_on_gray()) { tc_gray_cls(c ? 127 : 0); return; }
    tc_chip_acc.pixels += (uint32_t)tc.stride * (uint32_t)tc.h * TC_COST_CLS_BYTE_64THS / 64;
    memset(tc.fbp, c ? 0xFF : 0x00, (size_t)tc.stride * tc.h);
    if (tc.maskp) memset(tc.maskp, c || tc.maskp == TC_OVER ? 0xFF : 0x00, (size_t)tc.stride * tc.h);   /* On a target sheet, cls(0) leaves every pixel transparent. */
}

void tc_color(int c) { ensure_init(); tc.color = c ? 1 : 0; tc.tone = 127; }
int tc_get_color(void) { ensure_init(); return tc.color; }
void tc_camera(int x, int y) { ensure_init(); tc.cam_x = x; tc.cam_y = y; }

void tc_clip(int x, int y, int w, int h) {
    ensure_init();
    int x1 = x + w, y1 = y + h;
    tc.clip_x0 = x < 0 ? 0 : x;
    tc.clip_y0 = y < 0 ? 0 : y;
    tc.clip_x1 = x1 > tc.w ? tc.w : x1;
    tc.clip_y1 = y1 > tc.h ? tc.h : y1;
}

void tc_clip_reset(void) {
    tc.clip_x0 = tc.clip_y0 = 0;
    tc.clip_x1 = tc.w;
    tc.clip_y1 = tc.h;
}

/* Masks of 8 pixels: a takes ink, b takes paper. Pattern and dither periods divide 8, so one mask pair serves a whole row. */
typedef struct { unsigned a, b; } span_masks;

static span_masks span_row(int y) {
    unsigned P = tc.pat[y & 7], live = ~(unsigned)tc.skip[y & 7] & 0xFF, lit = P & live, dark = ~P & live & (tc.opaque ? 0xFFu : 0);
    span_masks m = { tc.color ? lit : dark, tc.color ? dark : lit };
    if (tc.dither < 16) { const unsigned d = tc_dither_byte(y); m.a &= d; m.b &= d; }
    return m;
}

static inline void span_byte(uint8_t *d, uint8_t *msk, unsigned a, unsigned b) {
    unsigned v = *d;
    if (tc.drawmode == TC_DRAW_XOR) { *d = (uint8_t)(v ^ a); b = 0; }
    else if (tc.drawmode == TC_DRAW_PAPER) { *d = (uint8_t)(v & ~(a | b)); }
    else *d = (uint8_t)((v | a) & ~b);
    if (msk) *msk |= (uint8_t)(a | b);
}

static void paint_rows(int x0, int x1, int y0, int y1, const span_masks *rowm) {
    const int b0 = x0 >> 3, b1 = (x1 - 1) >> 3, nmid = b1 - b0 - 1, stride = tc.stride;
    const unsigned e0 = tc_edge_mask(x0, x1, b0), e1 = tc_edge_mask(x0, x1, b1);
    uint8_t *const fbp = tc.fbp, *const maskp = tc.maskp;
    const int common = !maskp && tc.drawmode == TC_DRAW_INK;
    if (tc_on_gray()) {
        for (int y = y0; y < y1; y++) {
            const span_masks m = rowm ? *rowm : span_row(y);
            if (m.a == 0xFF && tc.dither >= 16 && tc.drawmode == TC_DRAW_INK) { memset(tc.gp + (size_t)y * (size_t)tc.gstride + x0, tc.tone | tc.mark, (size_t)(x1 - x0)); continue; }
            for (int b = b0; b <= b1; b++) { const unsigned e = tc_edge_mask(x0, x1, b); tc_gray_bits(b * 8, y, m.a & e, m.b & e); }
        }
        return;
    }
    span_masks m8[8];
    unsigned have = 0;
    for (int y = y0; y < y1; y++) {
        const span_masks *m = rowm;
        if (!m) {
            int r = y & 7;
            if (!(have >> r & 1)) { m8[r] = span_row(y); have |= 1u << r; }
            m = &m8[r];
        }
        uint8_t *d = fbp + (size_t)y * (size_t)stride + b0;
        if (common) {
            unsigned a = m->a, b = m->b;
            d[0] = (uint8_t)((d[0] | (a & e0)) & ~(b & e0));
            if (b1 == b0) continue;
            if (nmid > 6 && !b && a == 0xFF) memset(d + 1, 0xFF, (size_t)nmid);
            else if (nmid > 6 && !a && b == 0xFF) memset(d + 1, 0x00, (size_t)nmid);
            else for (int i = 1; i <= nmid; i++) d[i] = (uint8_t)((d[i] | a) & ~b);
            d[nmid + 1] = (uint8_t)((d[nmid + 1] | (a & e1)) & ~(b & e1));
        } else {
            uint8_t *md = maskp ? maskp + (size_t)y * (size_t)stride + b0 : NULL;
            span_byte(d, md, m->a & e0, m->b & e0);
            if (b1 == b0) continue;
            for (int i = 1; i <= nmid; i++) span_byte(d + i, md ? md + i : NULL, m->a, m->b);
            span_byte(d + nmid + 1, md ? md + nmid + 1 : NULL, m->a & e1, m->b & e1);
        }
    }
}

static int fill_uniform(void) {
    if (tc.dither < 16) return 0;
    for (int i = 1; i < 8; i++) if (tc.pat[i] != tc.pat[0] || tc.skip[i] != tc.skip[0]) return 0;
    return 1;
}

void tc_span_rows(int x0, int x1, int y0, int y1) {
    if (y1 - y0 == 1 || fill_uniform()) { span_masks m = span_row(y0); paint_rows(x0, x1, y0, y1, &m); }
    else paint_rows(x0, x1, y0, y1, NULL);
}

/* Draws x0 <= x < x1 of row y in ink c without a pattern, in world coordinates. The cost includes clipped pixels. */
void tc_put_run(int x0, int x1, int y, int c) {
    tc_chip_acc.pixels += TC_COST_HSPAN + TC_FILL_UNITS(x1 - x0);
    x0 -= tc.cam_x; x1 -= tc.cam_x; y -= tc.cam_y;
    if (x0 < tc.clip_x0) x0 = tc.clip_x0;
    if (x1 > tc.clip_x1) x1 = tc.clip_x1;
    if (x0 >= x1 || y < tc.clip_y0 || y >= tc.clip_y1) return;
    unsigned d = tc.dither < 16 ? tc_dither_byte(y) : 0xFF;
    span_masks m = { c ? d : 0, c ? 0 : d };
    paint_rows(x0, x1, y, y + 1, &m);
}

/* Draws the set bits of `bits` (bit 7 = pixel x) in ink c on row y, in screen coordinates with clipping. The caller counts the pixels. */
void tc_put_bits(int x, int y, unsigned bits, int c) {
    if (y < tc.clip_y0 || y >= tc.clip_y1) return;
    int lo = tc.clip_x0 - x > 0 ? tc.clip_x0 - x : 0, hi = tc.clip_x1 - x < 8 ? tc.clip_x1 - x : 8;
    if (hi <= lo) return;
    unsigned v = (bits & (0xFFu >> lo) & (0xFFu << (8 - hi)) & 0xFF) << 8 >> (x & 7), d = tc.dither < 16 ? tc_dither_byte(y) : 0xFF;
    if (tc_on_gray()) { v = v >> (8 - (x & 7)); tc_gray_bits(x, y, c ? v : 0, c ? 0 : v); return; }
    size_t k = (size_t)y * (size_t)tc.stride + (size_t)(x >> 3);
    uint8_t *mk = tc.maskp ? tc.maskp + k : NULL;
    unsigned a = (v >> 8) & d;
    if (a) span_byte(tc.fbp + k, mk, c ? a : 0, c ? 0 : a);
    a = v & 0xFF & d;
    if (a) span_byte(tc.fbp + k + 1, mk ? mk + 1 : NULL, c ? a : 0, c ? 0 : a);
}

static __attribute__((noinline)) void put_screen_modes(int sx, int sy, int c, size_t k) {
    unsigned m = 0x80u >> (sx & 7);
    if (tc_on_gray()) { tc_gray_put(tc.gp + (size_t)sy * (size_t)tc.gstride + sx, c ? tc.tone : tc_gray_paper()); return; }
    if (tc.dither < 16 && !tc_dither_pass(sx, sy)) return;
    span_byte(tc.fbp + k, tc.maskp ? tc.maskp + k : NULL, c ? m : 0, c ? 0 : m);
}

void tc_put_screen(int sx, int sy, int c) {
    if (sx < tc.clip_x0 || sx >= tc.clip_x1 || sy < tc.clip_y0 || sy >= tc.clip_y1) return;
    size_t k = (size_t)sy * (size_t)tc.stride + (size_t)(sx >> 3);
    if (!tc.plain) { put_screen_modes(sx, sy, c, k); return; }
    unsigned m = 0x80u >> (sx & 7);
    tc.fbp[k] = c ? (uint8_t)(tc.fbp[k] | m) : (uint8_t)(tc.fbp[k] & ~m);
}

void tc_pset(int x, int y, int c) {
    ensure_init();
    tc_chip_acc.pixels += TC_COST_PSET;
    int sx = x - tc.cam_x, sy = y - tc.cam_y;
    if (tc.plain && sx >= tc.clip_x0 && sx < tc.clip_x1 && sy >= tc.clip_y0 && sy < tc.clip_y1) {
        uint8_t *d = tc.fbp + (size_t)sy * (size_t)tc.stride + (size_t)(sx >> 3);
        unsigned m = 0x80u >> (sx & 7);
        *d = c ? (uint8_t)(*d | m) : (uint8_t)(*d & ~m);
        return;
    }
    tc_put_screen(sx, sy, c);
}

int tc_pget(int x, int y) {
    ensure_init();
    int sx = x - tc.cam_x, sy = y - tc.cam_y;
    if (sx < 0 || sx >= tc.w || sy < 0 || sy >= tc.h) return 0;
    if (tc_on_gray()) return tc.gp[(size_t)sy * (size_t)tc.gstride + (size_t)sx] & 127;
    return (tc.fbp[sy * tc.stride + (sx >> 3)] >> (7 - (sx & 7))) & 1;
}

int tc_drawmode(int mode) {
    ensure_init();
    int before = tc.drawmode;
    if (mode >= TC_DRAW_INK && mode <= TC_DRAW_PAPER) tc_modes(tc.dither, mode);
    return before;
}

int tc_sprite_outline(int on) { ensure_init(); int before = tc.outline; tc.outline = on != 0; return before; }

int tc_dither(int level) {
    ensure_init();
    int before = tc.dither;
    tc_modes(level < 0 ? 0 : level > 16 ? 16 : level, tc.drawmode);
    return before;
}

void tc_fillp(int id) {
    ensure_init();
    if (id >= 0 && id <= 8) memcpy(tc.pat, std_pat[id], 8);
}

void tc_fillp_custom(const uint8_t p[8]) { ensure_init(); memcpy(tc.pat, p, 8); }
void tc_fillp_opaque(int on) { ensure_init(); tc.opaque = on ? 1 : 0; }
void tc_fillp_skip(const uint8_t p[8]) { ensure_init(); memcpy(tc.skip, p, 8); }

static inline void pixel_pat_s(int sx, int sy) {
    if (sx < tc.clip_x0 || sx >= tc.clip_x1 || sy < tc.clip_y0 || sy >= tc.clip_y1) return;
    if (tc.plain) {
        unsigned m = 0x80u >> (sx & 7), row = (unsigned)sy & 7;
        if (tc.skip[row] & m) return;
        int c = (tc.pat[row] & m) ? tc.color : tc.opaque ? !tc.color : -1;
        if (c < 0) return;
        uint8_t *d = tc.fbp + (size_t)sy * (size_t)tc.stride + (size_t)(sx >> 3);
        *d = c ? (uint8_t)(*d | m) : (uint8_t)(*d & ~m);
        return;
    }
    tc_chip_acc.pixels += TC_COST_MODE_PIXEL;
    tc_span_rows(sx, sx + 1, sy, sy + 1);
}

void tc_pixel_pat_screen(int sx, int sy) { pixel_pat_s(sx, sy); }

/* The pattern is anchored to the screen, not to the world. */
void tc_pixel_pat(int x, int y) {
    ensure_init();
    pixel_pat_s(x - tc.cam_x, y - tc.cam_y);
}

void tc_present(uint8_t *phys) { tc_present_flip(phys, tc_output_inverted() ? 0xFF : 0x00); }

static int border_set(void) { for (int i = 0; i < 8; i++) if (tc.border[i]) return 1; return 0; }

static void paint_border(uint8_t *phys, uint8_t flip, int ox, int oy, int fw, int fh) {
    const int ps = tc_phys_stride(), gh = tc_game_h();
    for (int y = 0; y < tc_phys_h(); y++) {
        uint8_t *row = phys + (size_t)y * ps;
        const uint8_t pb = y < gh ? (uint8_t)(tc.border[y & 7] ^ flip) : flip;
        const int inrow = y >= oy && y < oy + fh;
        for (int i = 0; i < ps; i++) {
            unsigned m = 0;
            const int lo = i * 8, hi = lo + 8, a = lo > ox ? lo : ox, b = hi < ox + fw ? hi : ox + fw;
            if (inrow && a < b) m = (0xFFu >> (a - lo)) & (0xFFu << (hi - b)) & 0xFFu;
            row[i] = (uint8_t)((pb & ~m) | (flip & m));
        }
    }
}

static void copy_flip(uint8_t *dst, const uint8_t *src, size_t n, uint8_t flip) {
    if (!flip) { memcpy(dst, src, n); return; }
    if ((((uintptr_t)dst ^ (uintptr_t)src) & 3) == 0) {
        for (; n && ((uintptr_t)dst & 3); n--) *dst++ = *src++ ^ flip;
        const uint32_t fw = flip * 0x01010101u;
        uint32_t *d = (uint32_t *)(void *)dst;
        const uint32_t *w = (const uint32_t *)(const void *)src;
        const size_t words = n / 4;
        for (size_t i = 0; i < words; i++) d[i] = w[i] ^ fw;
        dst += words * 4; src += words * 4; n &= 3;
    }
    for (size_t i = 0; i < n; i++) dst[i] = src[i] ^ flip;
}

void tc_present_flip(uint8_t *phys, uint8_t flip) {
    ensure_init();
    tc_surface_end();       /* Ends a target that draw() left on. */
    int s = tc.scale, pw = tc_phys_w(), pstride = tc_phys_stride(), pbytes = tc_phys_bytes();
    int ox = (pw - tc.w * s) / 2, oy = (tc_game_h() - tc.h * s) / 2;
    if (s == 1 && tc.w == pw && tc.h == tc_phys_h() && tc.stride == pstride) {
        tc_chip_acc.present_bytes += (uint32_t)pbytes / TC_PRESENT_COPY_DIV;
        copy_flip(phys, tc.fb, (size_t)pbytes, flip);
        return;
    }
    if (border_set()) {
        paint_border(phys, flip, ox, oy, tc.w * s, tc.h * s);
        tc_chip_acc.present_bytes += (uint32_t)pbytes / TC_PRESENT_COPY_DIV;
    } else memset(phys, flip, (size_t)pbytes);
    if (s == 1 && ox % 8 == 0 && tc.w % 8 == 0) {
        tc_chip_acc.present_bytes += (uint32_t)pbytes / TC_PRESENT_COPY_DIV;
        if (ox == 0 && tc.w / 8 == pstride && tc.stride == pstride) copy_flip(phys + oy * pstride, tc.fb, (size_t)tc.h * (size_t)pstride, flip);
        else for (int y = 0; y < tc.h; y++) copy_flip(phys + (oy + y) * pstride + ox / 8, &tc.fb[y * tc.stride], (size_t)tc.w / 8, flip);
        return;
    }
    tc_chip_acc.present_bytes += (uint32_t)pbytes;
    for (int y = 0; y < tc.h; y++) {
        uint8_t *row = phys + (oy + y * s) * pstride;
        const uint8_t *src = &tc.fb[y * tc.stride];
        for (int x = 0; x < tc.w; x++) {
            if (!((src[x >> 3] >> (7 - (x & 7))) & 1)) continue;
            for (int k = 0; k < s; k++) {
                int px = ox + x * s + k;
                row[px >> 3] ^= (uint8_t)(0x80 >> (px & 7));
            }
        }
        for (int k = 1; k < s; k++) memcpy(row + k * pstride, row, (size_t)pstride);
    }
}
