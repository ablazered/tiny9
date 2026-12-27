/* Compatibility header for older games that include the original Arduboy library (v1.x). */
#ifndef ARDUBOY_H
#define ARDUBOY_H
#include "Arduboy2.h"

class Arduboy : public Arduboy2 {
 public:
  void start() { begin(); }
  void beginNoLogo() { Arduboy2Base::begin(); }
  void clearDisplay() { clear(); }
  uint8_t getInput() { return buttonsState(); }
};
#endif
