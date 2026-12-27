#ifndef CHIP8_PLAT_H
#define CHIP8_PLAT_H
#include <stdint.h>

/* The wasm build has no libc. These plain loops are built with -fno-builtin, so the compiler keeps them as loops. */
static inline void p_zero(void *d, unsigned n) { uint8_t *b = d; while (n--) *b++ = 0; }
static inline void p_copy(void *d, const void *s, unsigned n) { uint8_t *b = d; const uint8_t *c = s; while (n--) *b++ = *c++; }

#ifdef __wasm__
#include "../../engine/include/tc_api.h"
static inline void p_cls(int c) { cls(c ? 7 : 0); }
static inline void p_color(int c) { color(c ? 7 : 0); }
static inline int p_width(void) { return width(); }
static inline int p_height(void) { return height(); }
static inline int p_set_scale(int s) { return set_scale(s); }
static inline int p_set_fps(int f) { return set_fps(f); }
static inline void p_blit(const uint8_t *bits, int w, int h, int x, int y) { blit(bits, w, h, x, y, 16); }
/* Opaque picture: rows of 2-bit indices without padding and a 4-entry 0x00RRGGBB palette. The player's picture mode converts it to 1 bit. */
static inline void p_blit_pal2(const uint8_t *pix, int w, int h, int x, int y, const uint8_t *pal) {
    blit_pal(pix, w / 4 * h, w, h, w / 4, x, y, pal, 16, PAL_BPP2 | BLIT_OPAQUE | PAL_PREFER_THRESHOLD);
}
static inline int p_realcolors(void) { return realcolors(); }
static inline void p_colors(const uint16_t *pix, int w, int h, int x, int y) { blit_pal(pix, w * h * 2, w, h, w * 2, x, y, 0, 0, PAL_RGB565 | PAL_COLOR); }
static inline void p_text(const char *s, int x, int y) { print(s, x, y); }
/* The program passes the button masks of the core, but btn() takes a button index. */
static inline int p_index(int m) { static const unsigned char IDX[10] = { 0, 1, 2, 3, 4, 5, 8, 9, 6, 7 }; int i = 0; while (!(m & 1)) { m >>= 1; i++; } return IDX[i]; }
static inline int p_btn(int m) { return btn(p_index(m)); }
static inline int p_btnp(int m) { return btnp(p_index(m), -1, 0); }
static inline void p_tone(int hz, int ms) { tone(hz, ms, 2, 120); }
static inline int p_rnd(int n) { return rndi(n); }
static inline void p_save_get(int off, void *d, int n) { save_get(off, d, n); }
static inline void p_save_put(int off, const void *s, int n) { save_put(off, s, n); }
#else
#include "tc.h"
#include "pic.h"
#include "tones.h"
static inline void p_cls(int c) { tc_cls(c); }
static inline void p_color(int c) { tc_color(c); }
static inline int p_width(void) { return tc_width(); }
static inline int p_height(void) { return tc_height(); }
static inline int p_set_scale(int s) { return tc_set_scale(s); }
static inline int p_set_fps(int f) { return tc_set_fps(f); }
static inline void p_blit(const uint8_t *bits, int w, int h, int x, int y) {
    tc_sprite s = { (uint16_t)w, (uint16_t)h, bits, 0 };
    tc_blit(&s, x, y, TC_OPAQUE);
}
static inline void p_blit_pal2(const uint8_t *pix, int w, int h, int x, int y, const uint8_t *pal) {
    tc_blit_pal(pix, w / 4 * h, w, h, w / 4, x, y, pal, 16, TC_PAL_BPP2 | TC_OPAQUE | TC_PAL_PREFER(TC_PIC_THRESHOLD));
}
static inline int p_realcolors(void) { return tc_tones_ask(); }
static inline void p_colors(const uint16_t *pix, int w, int h, int x, int y) { tc_blit_pal((const uint8_t *)pix, w * h * 2, w, h, w * 2, x, y, 0, 0, TC_PAL_RGB565 | TC_PAL_COLOR); }
static inline void p_text(const char *s, int x, int y) { tc_text(s, x, y); }
static inline int p_btn(int m) { return tc_btn((uint32_t)m); }
static inline int p_btnp(int m) { return tc_btnp((uint32_t)m); }
static inline void p_tone(int hz, int ms) { tc_tone(hz, ms, TC_WAVE_SQ50, 120); }
static inline int p_rnd(int n) { return (int)tc_rnd((uint32_t)n); }
static inline void p_save_get(int off, void *d, int n) { tc_save_get(off, d, n); }
static inline void p_save_put(int off, const void *s, int n) { tc_save_put(off, s, n); }
#endif
#endif
