/* The public API of the ArduboyTones library (BSD, Scott Allen) with the same names and constants, built on the host note queue. */
#ifndef ARDUBOY_TONES_H
#define ARDUBOY_TONES_H
#include <Arduino.h>
#define TONES_END 0x8000
#define TONES_REPEAT 0x8001
#define TONE_HIGH_VOLUME 0x8000
#define VOLUME_IN_TONE 0
#define VOLUME_ALWAYS_NORMAL 1
#define VOLUME_ALWAYS_HIGH 2
#define MAX_TONES 3
#include "ArduboyTonesPitches.h"
class ArduboyTones {
 public:
  ArduboyTones(bool (*outEn)());
  static void tone(uint16_t freq, uint16_t dur = 0);
  static void tone(uint16_t freq1, uint16_t dur1, uint16_t freq2, uint16_t dur2);
  static void tone(uint16_t freq1, uint16_t dur1, uint16_t freq2, uint16_t dur2, uint16_t freq3, uint16_t dur3);
  static void tones(const uint16_t *tones);
  static void tonesInRAM(uint16_t *tones);
  static void noTone();
  static void volumeMode(uint8_t mode);
  static bool playing();
};
#endif
