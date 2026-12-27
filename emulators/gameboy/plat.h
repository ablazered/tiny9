#ifndef GB_PLAT_H
#define GB_PLAT_H
#include <stdint.h>

static inline void p_zero(void *d, unsigned n) { uint8_t *b = d; while (n--) *b++ = 0; }
static inline void p_copy(void *d, const void *s, unsigned n) { uint8_t *b = d; const uint8_t *c = s; while (n--) *b++ = *c++; }

#ifdef __wasm__
#include "../../engine/include/tc_api.h"
static inline void p_cls(int ink) { cls(ink ? 7 : 0); }
/* Clears the whole display, including the margin around a screen smaller than the display and the hint zone. */
static inline void p_cls_all(int ink) { screen(width(), height(), ink ? 7 : 0); p_cls(ink); }
static inline void p_rectfill(int x, int y, int w, int h, int ink) { color(ink ? 7 : 0); rectfill_wh(x, y, w, h); }
static inline void p_blit_shades(const uint8_t *pix, int w, int h, int x, int y, const uint8_t *pal, int threshold_default) {
    blit_pal(pix, w / 4 * h, w, h, w / 4, x, y, pal, 16, PAL_BPP2 | BLIT_OPAQUE | (threshold_default ? PAL_PREFER_THRESHOLD : 0));
}
static inline void p_text(const char *s, int x, int y, int ink) { color(ink ? 7 : 0); print(s, x, y); }
static inline int p_btn(int index) { return btn(index); }
static inline int p_btnp(int index) { return btnp(index, -1, 0); }
static inline int p_sfx(const uint8_t *b) { sfx(b); return -1; }
static inline void p_voice_stop(int v) { voice_stop(v); }
static inline void p_wave_table(int slot, const uint8_t *b) { wave_table(slot, b); }
static inline int p_set_fps(int f) { return set_fps(f); }
static inline int p_save_get(int off, void *o, int n) { return save_get(off, o, n); }
static inline int p_save_put(int off, const void *s, int n) { return save_put(off, s, n); }
static inline int p_cart_read(int off, void *dst, int n) { return data_read("", off, dst, n); }
static inline void p_hints(const char *const *kv, int n) { hints_begin(); for (int i = 0; i + 1 < n; i += 2) hint(kv[i], kv[i + 1]); hints_show(0); }
#else
#include "tc.h"
#include "pic.h"
static inline void p_cls(int ink) { tc_cls(ink ? 7 : 0); }
static inline void p_cls_all(int ink) {
    static const uint8_t PATTERN[2][8] = { { 0 }, { 255, 255, 255, 255, 255, 255, 255, 255 } };
    tc_set_screen(tc_width(), tc_height()); tc_set_border(PATTERN[ink != 0]); p_cls(ink);
}
static inline void p_rectfill(int x, int y, int w, int h, int ink) { tc_color(ink ? 7 : 0); tc_rectfill(x, y, w, h); }
static inline void p_blit_shades(const uint8_t *pix, int w, int h, int x, int y, const uint8_t *pal, int threshold_default) {
    tc_blit_pal(pix, w / 4 * h, w, h, w / 4, x, y, pal, 16, TC_PAL_BPP2 | TC_OPAQUE | (threshold_default ? TC_PAL_PREFER(TC_PIC_THRESHOLD) : 0));
}
static inline void p_text(const char *s, int x, int y, int ink) { tc_color(ink ? 7 : 0); tc_text(s, x, y); }
static inline uint32_t p_mask(int index) { static const uint16_t M[10] = { 1, 2, 4, 8, 16, 32, 256, 512, 64, 128 }; return M[index]; }
static inline int p_btn(int index) { return tc_btn(p_mask(index)); }
static inline int p_btnp(int index) { return tc_btnp(p_mask(index)); }
static inline int p_sfx(const uint8_t *b) { return tc_sfx(b); }
static inline void p_voice_stop(int v) { tc_voice_stop(v); }
static inline void p_wave_table(int slot, const uint8_t *b) { tc_wave_table(slot, b); }
static inline int p_set_fps(int f) { return tc_set_fps(f); }
static inline int p_save_get(int off, void *o, int n) { return tc_save_get(off, o, n); }
static inline int p_save_put(int off, const void *s, int n) { return tc_save_put(off, s, n); }
static inline int p_cart_read(int off, void *dst, int n) { return tc_data_read("", off, dst, n); }
static inline void p_hints(const char *const *kv, int n) { tc_hints_begin(); for (int i = 0; i + 1 < n; i += 2) tc_hints_add(kv[i], kv[i + 1]); tc_hints_show(0); }
#endif
#endif
