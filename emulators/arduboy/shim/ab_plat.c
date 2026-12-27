#include "ab_plat.h"
#include "tc_api.h"

enum { PAGES = 8, COLS = 128, TICK_FPS = 60 };

void ab_init(void) {
  screen(128, 64, 0);
  set_fps(TICK_FPS);
}

/* Each page is an 8x128 sprite (1 byte per column, bit 0 = page top) rotated into a 128x8 strip. */
void ab_present(const uint8_t *sbuf) {
  for (int p = 0; p < PAGES; p++) blit(sbuf + p * COLS, 8, COLS, 0, p * 8, BLIT_ROT_270 | BLIT_OPAQUE);
}

uint8_t ab_buttons(void) {
  return (uint8_t)((btn(BTN_LEFT) ? 0x20 : 0) | (btn(BTN_RIGHT) ? 0x40 : 0) | (btn(BTN_UP) ? 0x80 : 0) | (btn(BTN_DOWN) ? 0x10 : 0)
                   | (btn(BTN_A) ? 0x08 : 0) | (btn(BTN_B) ? 0x04 : 0));
}

void ab_tone_at(uint32_t delay_ms, uint16_t freq, uint32_t dur_ms, uint8_t vol) {
  if (!freq) return;
  tone_at((int)(delay_ms * TICK_FPS / 1000), freq, (int)dur_ms, WAVE_SQ50, vol);
}
void ab_snd_clear(void) { snd_clear(); }

void ab_save_get(uint32_t off, uint8_t *dst, uint32_t len) { save_get((int)off, dst, (int)len); }
void ab_save_put(uint32_t off, const uint8_t *src, uint32_t len) { save_put((int)off, src, (int)len); }
uint32_t ab_random_seed(void) { return ((uint32_t)rndi(65536) << 16) | (uint32_t)rndi(65536); }

TC_IMPORT("flip") void flip(void);
void ab_yield(void) { flip(); }
