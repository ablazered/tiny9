#ifndef ZX_PLAT_H
#define ZX_PLAT_H
#include <stdint.h>

static inline void p_zero(void *d, unsigned n) { uint8_t *b = d; while (n--) *b++ = 0; }
static inline void p_copy(void *d, const void *s, unsigned n) { uint8_t *b = d; const uint8_t *c = s; while (n--) *b++ = *c++; }

#ifdef __wasm__
#include "../../engine/include/tc_api.h"
static inline void p_cls(int ink) { cls(ink ? 7 : 0); }
static inline void p_cls_all(int ink) { screen(width(), height(), ink ? 7 : 0); p_cls(ink); }
static inline void p_color(int ink) { color(ink ? 7 : 0); }
static inline void p_rectfill(int x, int y, int w, int h, int ink) { color(ink ? 7 : 0); rectfill_wh(x, y, w, h); }
/* Opaque 4-bit indexed picture, rows without padding, palette of 16 entries (0x00RRGGBB). */
static inline void p_blit_pal4(const uint8_t *pix, int w, int h, int x, int y, const uint8_t *pal) {
    blit_pal(pix, w / 2 * h, w, h, w / 2, x, y, pal, 64, PAL_BPP4 | BLIT_OPAQUE | PAL_PREFER_THRESHOLD);
}
static inline int p_realcolors(void) { return realcolors(); }
static inline void p_colors4(const uint8_t *pix, int w, int h, int x, int y, const uint8_t *pal) { blit_pal(pix, w / 2 * h, w, h, w / 2, x, y, pal, 64, PAL_BPP4 | PAL_COLOR); }       /* Draws the colors over the pixels on a display that can show colors. */
static inline void p_text(const char *s, int x, int y, int ink) { color(ink ? 7 : 0); print(s, x, y); }
static inline int p_text_w(const char *s) { return text_width(s); }
static inline int p_btn(int index) { return btn(index); }
static inline int p_btnp(int index) { return btnp(index, -1, 0); }
static inline void p_tone(int hz, int ms) { tone(hz, ms, 2, 100); }
static inline int p_set_fps(int f) { return set_fps(f); }
static inline int p_set_scale(int s) { return set_scale(s); }
static inline void p_hints(const char *const *kv, int n) { hints_begin(); for (int i = 0; i + 1 < n; i += 2) hint(kv[i], kv[i + 1]); hints_show(0); }
#else
#include "tc.h"
#include "pic.h"
#include "tones.h"
static inline void p_cls(int ink) { tc_cls(ink ? 7 : 0); }
static inline void p_cls_all(int ink) {
    static const uint8_t PATTERN[2][8] = { { 0 }, { 255, 255, 255, 255, 255, 255, 255, 255 } };
    tc_set_screen(tc_width(), tc_height()); tc_set_border(PATTERN[ink != 0]); p_cls(ink);
}
static inline void p_color(int ink) { tc_color(ink ? 7 : 0); }
static inline void p_rectfill(int x, int y, int w, int h, int ink) { tc_color(ink ? 7 : 0); tc_rectfill(x, y, w, h); }
static inline void p_blit_pal4(const uint8_t *pix, int w, int h, int x, int y, const uint8_t *pal) {
    tc_blit_pal(pix, w / 2 * h, w, h, w / 2, x, y, pal, 64, TC_PAL_BPP4 | TC_OPAQUE | TC_PAL_PREFER(TC_PIC_THRESHOLD));
}
static inline int p_realcolors(void) { return tc_tones_ask(); }
static inline void p_colors4(const uint8_t *pix, int w, int h, int x, int y, const uint8_t *pal) { tc_blit_pal(pix, w / 2 * h, w, h, w / 2, x, y, pal, 64, TC_PAL_BPP4 | TC_PAL_COLOR); }
static inline void p_text(const char *s, int x, int y, int ink) { tc_color(ink ? 7 : 0); tc_text(s, x, y); }
static inline int p_text_w(const char *s) { return tc_text_width(s); }
static inline uint32_t p_mask(int index) { static const uint16_t M[10] = { 1, 2, 4, 8, 16, 32, 256, 512, 64, 128 }; return M[index]; }
static inline int p_btn(int index) { return tc_btn(p_mask(index)); }
static inline int p_btnp(int index) { return tc_btnp(p_mask(index)); }
static inline void p_tone(int hz, int ms) { tc_tone(hz, ms, TC_WAVE_SQ50, 100); }
static inline int p_set_fps(int f) { return tc_set_fps(f); }
static inline int p_set_scale(int s) { return tc_set_scale(s); }
static inline void p_hints(const char *const *kv, int n) { tc_hints_begin(); for (int i = 0; i + 1 < n; i += 2) tc_hints_add(kv[i], kv[i + 1]); tc_hints_show(0); }
#endif
#endif
