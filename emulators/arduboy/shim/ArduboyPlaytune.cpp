/* Plays a Playtune score: 0x9c note on, 0x8c off, 0xE0 restart, 0xF0 stop, 0x00..0x7F + byte = wait ms. Only channel 0 is heard. */
#include "ArduboyPlaytune.h"
#include "ArduboyTonesSeq.h"
#include "ab_plat.h"
#include "ab_rt.h"

enum { LOOKAHEAD_MS = 120, NOTE_ON_MAX_MS = 60000 };
static bool (*s_enabled)();
static const byte *s_start, *s_cur;
static bool s_active;
static uint64_t s_cursor_us;
static int s_note = -1;
static uint64_t s_note_us;

ArduboyPlaytune::ArduboyPlaytune(boolean (*outEn)()) { s_enabled = outEn; }
void ArduboyPlaytune::initChannel(byte) {}
void ArduboyPlaytune::toneMutesScore(boolean) {}
void ArduboyPlaytune::closeChannels() { stopScore(); }
void ArduboyPlaytune::playNote(byte, byte) {}
void ArduboyPlaytune::stopNote(byte) {}
boolean ArduboyPlaytune::playing() { return s_active; }
void ArduboyPlaytune::stopScore() { s_active = false; s_note = -1; ab_snd_clear(); }
void ArduboyPlaytune::tone(unsigned int frequency, unsigned long duration) {
  if (!s_enabled || s_enabled()) ab_tone_at(0, (uint16_t)frequency, duration ? (uint32_t)duration : NOTE_ON_MAX_MS, 200);
}
void ArduboyPlaytune::playScore(const byte *score) {
  ab_snd_clear();
  s_start = s_cur = score;
  s_active = score != nullptr;
  s_note = -1;
  s_cursor_us = ab_now_us();
  ab_playtune_advance(s_cursor_us);
}

static uint32_t midi_hz(uint8_t n) {
  static const uint16_t x100[12] = { 1635, 1732, 1835, 1945, 2060, 2183, 2312, 2450, 2596, 2750, 2914, 3087 };
  uint32_t f = x100[n % 12];
  for (int o = n / 12 - 1; o > 0; o--) f *= 2;
  return (f + 50) / 100;
}

static void emit(uint64_t end_us) {
  if (s_note < 0) return;
  uint32_t dur_ms = (uint32_t)((end_us - s_note_us) / 1000);
  if (dur_ms && (!s_enabled || s_enabled())) ab_tone_at(ab_tick_offset_ms(s_note_us), (uint16_t)midi_hz((uint8_t)s_note), dur_ms, 200);
  s_note = -1;
}

extern "C" void ab_playtune_advance(uint64_t now_us) {
  if (!s_active) return;
  if (s_cursor_us < now_us) s_cursor_us = now_us;
  uint64_t horizon = now_us + (uint64_t)LOOKAHEAD_MS * 1000;
  while (s_active && s_cursor_us < horizon) {
    byte cmd = pgm_read_byte(s_cur++);
    byte op = cmd & 0xF0;
    if (cmd < 0x80) {
      s_cursor_us += (uint64_t)(((unsigned)cmd << 8) | pgm_read_byte(s_cur++)) * 1000;
    } else if (op == TUNE_OP_PLAYNOTE) {
      byte note = pgm_read_byte(s_cur++);
      if ((cmd & 0x0F) == 0) { emit(s_cursor_us); s_note = note; s_note_us = s_cursor_us; }
    } else if (op == TUNE_OP_STOPNOTE) {
      if ((cmd & 0x0F) == 0) emit(s_cursor_us);
    } else if (op == TUNE_OP_RESTART) {
      emit(s_cursor_us);
      s_cur = s_start;
    } else if (op == TUNE_OP_STOP) {
      emit(s_cursor_us);
      s_active = false;
    }
  }
}
