/* The only interface between the program and the engine: "env" imports (wasm) or core/tc.h (native tests and runner). */
#ifndef NES_PLAT_H
#define NES_PLAT_H
#include <stdint.h>

static inline void p_zero(void *d, unsigned n) { uint8_t *b = d; while (n--) *b++ = 0; }
static inline void p_copy(void *d, const void *s, unsigned n) { uint8_t *b = d; const uint8_t *c = s; while (n--) *b++ = *c++; }

#ifdef __wasm__
#include "../../engine/include/tc_api.h"
/* Colors laid over the dots of a picture, only on a display that shows them (see p_realcolors). */
static inline int p_realcolors(void) { return realcolors(); }
static inline void p_colors(const uint16_t *pix, int w, int h, int x, int y) { blit_pal(pix, w * h * 2, w, h, w * 2, x, y, 0, 0, PAL_RGB565 | PAL_COLOR); }
static inline void *p_more_memory(unsigned n) {         /* Returns n bytes of permanently allocated memory, or 0 on failure. */
    const unsigned pages = (n + 65535) >> 16, at = (unsigned)__builtin_wasm_memory_grow(0, pages);
    return at == ~0u ? 0 : (void *)(at << 16);
}
static inline void p_cls(int ink) { cls(ink ? 7 : 0); }
static inline void p_cls_all(int ink) { screen(width(), height(), ink ? 7 : 0); p_cls(ink); }
/* pal holds 256 entries of 0x00RRGGBB. Index 0 is the backdrop and is drawn flat. */
static inline void p_blit_pal8(const uint8_t *pix, int w, int h, int stride, int x, int y, const uint8_t *pal, int threshold_default) {
    blit_pal(pix, stride * h, w, h, stride, x, y, pal, 1024, PAL_BPP8 | BLIT_OPAQUE | PAL_BACKDROP | (threshold_default ? PAL_PREFER_THRESHOLD : 0));
}
static inline void p_text(const char *s, int x, int y, int ink) { color(ink ? 7 : 0); print(s, x, y); }
static inline int p_btn(int index) { return btn(index); }
static inline int p_btnp(int index) { return btnp(index, -1, 0); }
static inline int p_pcm_push(const int16_t *s, int n) { return pcm_push(s, n * 2); }
static inline int p_pcm_free(void) { return pcm_free(); }
static inline int p_late(void) { return late(); }
static inline int p_set_fps(int f) { return set_fps(f); }
static inline int p_save_get(int off, void *o, int n) { return save_get(off, o, n); }
static inline int p_save_put(int off, const void *s, int n) { return save_put(off, s, n); }
static inline int p_cart_read(int off, void *dst, int n) { return data_read("", off, dst, n); }
static inline void p_hints(const char *const *kv, int n) { hints_begin(); for (int i = 0; i + 1 < n; i += 2) hint(kv[i], kv[i + 1]); hints_show(0); }
#else
#include <stdlib.h>
#include "tc.h"
#include "pic.h"
#include "tones.h"
static inline int p_realcolors(void) { return tc_tones_ask(); }
static inline void p_colors(const uint16_t *pix, int w, int h, int x, int y) { tc_blit_pal((const uint8_t *)pix, w * h * 2, w, h, w * 2, x, y, NULL, 0, TC_PAL_RGB565 | TC_PAL_COLOR); }
static inline void *p_more_memory(unsigned n) { return calloc(1, n); }
static inline void p_cls(int ink) { tc_cls(ink ? 7 : 0); }
static inline void p_cls_all(int ink) {
    static const uint8_t PATTERN[2][8] = { { 0 }, { 255, 255, 255, 255, 255, 255, 255, 255 } };
    tc_set_screen(tc_width(), tc_height()); tc_set_border(PATTERN[ink != 0]); p_cls(ink);
}
static inline void p_blit_pal8(const uint8_t *pix, int w, int h, int stride, int x, int y, const uint8_t *pal, int threshold_default) {
    tc_blit_pal(pix, stride * h, w, h, stride, x, y, pal, 1024, TC_PAL_BPP8 | TC_OPAQUE | TC_PAL_BACKDROP | (threshold_default ? TC_PAL_PREFER(TC_PIC_THRESHOLD) : 0));
}
static inline void p_text(const char *s, int x, int y, int ink) { tc_color(ink ? 7 : 0); tc_text(s, x, y); }
static inline uint32_t p_mask(int index) { static const uint16_t M[10] = { 1, 2, 4, 8, 16, 32, 256, 512, 64, 128 }; return M[index]; }
static inline int p_btn(int index) { return tc_btn(p_mask(index)); }
static inline int p_btnp(int index) { return tc_btnp(p_mask(index)); }
static inline int p_pcm_push(const int16_t *s, int n) { return tc_pcm_push((const uint8_t *)s, n * 2); }
static inline int p_pcm_free(void) { return tc_pcm_free(); }
enum { PCM_RING = TC_PCM_RING };
static inline int p_late(void) { return tc_late(); }
static inline int p_set_fps(int f) { return tc_set_fps(f); }
static inline int p_save_get(int off, void *o, int n) { return tc_save_get(off, o, n); }
static inline int p_save_put(int off, const void *s, int n) { return tc_save_put(off, s, n); }
static inline int p_cart_read(int off, void *dst, int n) { return tc_data_read("", off, dst, n); }
static inline void p_hints(const char *const *kv, int n) { tc_hints_begin(); for (int i = 0; i + 1 < n; i += 2) tc_hints_add(kv[i], kv[i + 1]); tc_hints_show(0); }
#endif
#endif
