#include "ArduboyTones.h"
#include "ArduboyTonesSeq.h"
#include "ab_plat.h"
#include "ab_rt.h"

enum { LOOKAHEAD_MS = 120, TONES_MAX_NOTES = 3 };
static bool (*s_enabled)();
static const uint16_t *s_start, *s_idx;
static uint16_t s_buf[MAX_TONES * 2 + 1];
static uint8_t s_vol_mode;
static uint64_t s_queued_until_us;
static bool s_active;
static bool s_in_ram;

static uint8_t volume_for(uint16_t f_raw) {
  if (s_vol_mode == VOLUME_ALWAYS_HIGH) return 255;
  if (s_vol_mode == VOLUME_ALWAYS_NORMAL) return 128;
  return (f_raw & TONE_HIGH_VOLUME) ? 255 : 128;
}
static uint16_t rd(const uint16_t *p) { return *p; }

ArduboyTones::ArduboyTones(bool (*outEn)()) { s_enabled = outEn; }
void ArduboyTones::volumeMode(uint8_t m) { s_vol_mode = m; }
bool ArduboyTones::playing() { return s_active; }
void ArduboyTones::noTone() { s_active = false; s_idx = s_start = nullptr; ab_snd_clear(); }

static void start(const uint16_t *seq, bool in_ram) {
  ab_snd_clear();
  s_start = s_idx = seq;
  s_in_ram = in_ram;
  s_active = seq != nullptr;
  s_queued_until_us = ab_now_us();
  ab_tones_advance(ab_now_us());
}
void ArduboyTones::tone(uint16_t f, uint16_t d) { s_buf[0] = f; s_buf[1] = d; s_buf[2] = TONES_END; start(s_buf, true); }
void ArduboyTones::tone(uint16_t f1, uint16_t d1, uint16_t f2, uint16_t d2) {
  s_buf[0] = f1; s_buf[1] = d1; s_buf[2] = f2; s_buf[3] = d2; s_buf[4] = TONES_END; start(s_buf, true);
}
void ArduboyTones::tone(uint16_t f1, uint16_t d1, uint16_t f2, uint16_t d2, uint16_t f3, uint16_t d3) {
  s_buf[0] = f1; s_buf[1] = d1; s_buf[2] = f2; s_buf[3] = d2; s_buf[4] = f3; s_buf[5] = d3; s_buf[6] = TONES_END; start(s_buf, true);
}
void ArduboyTones::tones(const uint16_t *t) { start(t, false); }
void ArduboyTones::tonesInRAM(uint16_t *t) { start(t, true); }

extern "C" void ab_tones_advance(uint64_t now_us) {
  if (!s_active) return;
  if (s_queued_until_us < now_us) s_queued_until_us = now_us;
  uint64_t horizon = now_us + (uint64_t)LOOKAHEAD_MS * 1000;
  while (s_active && s_queued_until_us < horizon) {
    uint16_t f = rd(s_idx++);
    if (f == TONES_END) { s_active = false; break; }
    if (f == TONES_REPEAT) { s_idx = s_start; continue; }
    uint16_t d = rd(s_idx++);
    uint32_t dur_ms = (uint32_t)d * 1000u / 1024u;
    if (d == 0) dur_ms = 60000;                       /* A duration of 0 plays until noTone(). */
    uint32_t delay_ms = ab_tick_offset_ms(s_queued_until_us);
    bool on = !s_enabled || s_enabled();
    uint16_t hz = f & ~TONE_HIGH_VOLUME;
    if (on) ab_tone_at(delay_ms, hz, dur_ms, volume_for(f));
    s_queued_until_us += (uint64_t)dur_ms * 1000;
    if (d == 0) { s_active = false; }
  }
}
