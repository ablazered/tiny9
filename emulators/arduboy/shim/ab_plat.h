#ifndef AB_PLAT_H
#define AB_PLAT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void ab_init(void);
/* One frame: 1024 bytes in SSD1306 page format (8 pages x 128 columns, bit 0 = top row of the page, 1 = lit). */
void ab_present(const uint8_t *sbuf);
/* Arduboy button bits: LEFT 0x20, RIGHT 0x40, UP 0x80, DOWN 0x10, A 0x08, B 0x04 (as buttonsState()). */
uint8_t ab_buttons(void);
/* The note starts delay_ms after the call. freq is in Hz (0 = rest), vol is 0..255. */
void ab_tone_at(uint32_t delay_ms, uint16_t freq, uint32_t dur_ms, uint8_t vol);
void ab_snd_clear(void);
/* EEPROM image (1024 bytes): read once at start, then every changed byte range is written back. */
void ab_save_get(uint32_t off, uint8_t *dst, uint32_t len);
void ab_save_put(uint32_t off, const uint8_t *src, uint32_t len);
uint32_t ab_random_seed(void);
/* Returns at the next 1/60 s tick. Any call depth is allowed because asyncify unwinds the stack. */
void ab_yield(void);
#ifdef __cplusplus
}
#endif
#endif
