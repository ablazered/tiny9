#include "Arduboy2Beep.h"
#include "ab_plat.h"
void BeepPin1::tone(uint16_t hz) { ab_tone_at(0, hz, 60000, 200); }
void BeepPin1::tone(uint16_t hz, uint8_t dur) { ab_tone_at(0, hz, (uint32_t)dur * 1000u / 60u, 200); }
void BeepPin1::timer() {}
void BeepPin1::noTone() { ab_snd_clear(); }
