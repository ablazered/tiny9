#include "ab_rt.h"
#include "ab_plat.h"
#include "ArduboyTonesSeq.h"
#include <Arduino.h>
#include <EEPROM.h>

enum { AB_TICK_US = 16667, AB_COST_BUTTONS_US = 5, AB_COST_MILLIS_US = 2, AB_COST_PIXEL_US_X2 = 7, AB_SCREEN_BYTES = 128 * 64 / 8 };

static uint64_t g_us;
static uint64_t g_tick_end_us;
static uint64_t g_deadline_us;
static uint32_t g_rng = 1;
SerialStub Serial;
EEPROMClass EEPROM;
uint8_t ab_eeprom_ram[AB_EEPROM_SIZE];
static uint8_t g_screen[AB_SCREEN_BYTES];
static bool g_screen_pending;

extern "C" {
unsigned long millis(void) { ab_charge_us(AB_COST_MILLIS_US); return (unsigned long)(g_us / 1000); }
unsigned long micros(void) { ab_charge_us(AB_COST_MILLIS_US); return (unsigned long)g_us; }
uint32_t ab_pixels;
void ab_charge_us(uint32_t us) {
  g_us += us + (uint64_t)ab_pixels * AB_COST_PIXEL_US_X2 / 2;   /* The pixel cost makes a game that draws in a loop without nextFrame() run at the speed of the AVR. */
  ab_pixels = 0;
  ab_tones_advance(g_us);
  ab_playtune_advance(g_us);
  while (g_us >= g_tick_end_us) {
    if (g_screen_pending) { g_screen_pending = false; ab_present(g_screen); }
    ab_yield();
    g_tick_end_us += AB_TICK_US;
  }
}
void delay(unsigned long ms) { while (ms) { uint32_t n = ms > 1000 ? 1000 : (uint32_t)ms; ab_charge_us(n * 1000); ms -= n; } }
void delayMicroseconds(unsigned int us) { ab_charge_us(us); }
void randomSeed(unsigned long s) { g_rng = s ? (uint32_t)s : 1; }
static uint32_t rng_next(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }
long ab_random(long max) { return max <= 0 ? 0 : (long)(rng_next() % (uint32_t)max); }
long ab_random2(long min, long max) { return min >= max ? min : min + ab_random(max - min); }
long map(long x, long a, long b, long c, long d) { return (x - a) * (d - c) / (b - a) + c; }
uint64_t ab_now_us(void) { return g_us; }
uint8_t *ab_screen_begin(void) { g_screen_pending = true; return g_screen; }
uint32_t ab_tick_offset_ms(uint64_t at_us) { uint64_t start = g_tick_end_us - AB_TICK_US; return at_us > start ? (uint32_t)((at_us - start) / 1000) : 0; }
int ab_frame_due(uint8_t frame_ms) {
  if (g_us < g_deadline_us) return 0;
  uint64_t step = (uint64_t)frame_ms * 1000;
  g_deadline_us = g_deadline_us + step;
  if (g_deadline_us + step < g_us) g_deadline_us = g_us;
  return 1;
}
uint8_t eeprom_read_byte(const uint8_t *p) { return EEPROM.read((int)(uintptr_t)p); }
uint16_t eeprom_read_word(const uint16_t *p) { return EEPROM.read((int)(uintptr_t)p) | (EEPROM.read((int)(uintptr_t)p + 1) << 8); }
void eeprom_read_block(void *d, const void *s, size_t n) { for (size_t i = 0; i < n; i++) ((uint8_t *)d)[i] = EEPROM.read((int)(uintptr_t)s + i); }
void eeprom_write_word(uint16_t *p, uint16_t v) { EEPROM.write((int)(uintptr_t)p, (uint8_t)v); EEPROM.write((int)(uintptr_t)p + 1, (uint8_t)(v >> 8)); }
void eeprom_update_word(uint16_t *p, uint16_t v) { eeprom_write_word(p, v); }
uint32_t eeprom_read_dword(const uint32_t *p) { uint32_t v = 0; for (int i = 3; i >= 0; i--) v = (v << 8) | EEPROM.read((int)(uintptr_t)p + i); return v; }
void eeprom_write_dword(uint32_t *p, uint32_t v) { for (int i = 0; i < 4; i++) EEPROM.write((int)(uintptr_t)p + i, (uint8_t)(v >> (8 * i))); }
void eeprom_update_dword(uint32_t *p, uint32_t v) { eeprom_write_dword(p, v); }
void eeprom_write_byte(uint8_t *p, uint8_t v) { EEPROM.write((int)(uintptr_t)p, v); }
void eeprom_update_byte(uint8_t *p, uint8_t v) { EEPROM.write((int)(uintptr_t)p, v); }
void eeprom_update_block(const void *s, void *d, size_t n) { for (size_t i = 0; i < n; i++) EEPROM.write((int)(uintptr_t)d + i, ((const uint8_t *)s)[i]); }
void eeprom_write_block(const void *s, void *d, size_t n) { eeprom_update_block(s, d, n); }
}

/* A new save area is zero-filled, but erased EEPROM reads 0xFF and Arduboy2 flags depend on that value. Bytes are stored complemented. */
void ab_eeprom_write(unsigned off, const uint8_t *src, unsigned len) {
  uint8_t inv[16];
  while (len) {
    unsigned n = len < sizeof inv ? len : sizeof inv;
    for (unsigned i = 0; i < n; i++) inv[i] = (uint8_t)~src[i];
    memcpy(ab_eeprom_ram + off, src, n);
    ab_save_put(off, inv, n);
    off += n; src += n; len -= n;
  }
}

void tone(uint8_t, unsigned int freq, unsigned long duration) { ab_tone_at(0, (uint16_t)freq, duration ? (uint32_t)duration : 60000, 200); }
void noTone(uint8_t) { ab_snd_clear(); }

/* Asyncify unwinds the game's stack into this struct: { current, end, bytes }. The size limits call depth plus live locals. Overflow traps. */
enum { AB_ASYNC_BYTES = 3072 };
static struct { char *cur, *end; char buf[AB_ASYNC_BYTES]; } g_async = { g_async.buf, g_async.buf + AB_ASYNC_BYTES, {0} };
extern "C" __attribute__((export_name("flip_data"))) void *flip_data(void) { return &g_async; }

extern "C" void __wasm_call_ctors(void);   /* synthesized by wasm-ld: global constructors */
extern "C" __attribute__((export_name("run"))) void run(void) {
  __wasm_call_ctors();
  ab_init();
  ab_save_get(0, ab_eeprom_ram, AB_EEPROM_SIZE);
  for (int i = 0; i < AB_EEPROM_SIZE; i++) ab_eeprom_ram[i] = (uint8_t)~ab_eeprom_ram[i];
  g_rng = ab_random_seed() | 1;
  g_us = 0;
  g_tick_end_us = AB_TICK_US;
  setup();
  for (;;) loop();
}
