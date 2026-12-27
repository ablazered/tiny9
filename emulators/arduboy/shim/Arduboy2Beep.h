/* BeepPin1 and BeepPin2 use the host tone queue instead of timer 3. Games call timer() once per frame. */
#ifndef ARDUBOY2_BEEP_H
#define ARDUBOY2_BEEP_H
#include <Arduino.h>
class BeepPin1 {
 public:
  static void begin() {}
  static void tone(uint16_t count);
  static void tone(uint16_t count, uint8_t dur);
  static void timer();
  static void noTone();
  static constexpr uint16_t freq(const float hz) { return (uint16_t)(hz + 0.5f); }  // The tone count on this platform is the frequency in Hz.
};
class BeepPin2 : public BeepPin1 {};
#endif
