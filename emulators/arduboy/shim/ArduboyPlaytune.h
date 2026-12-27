/* Public API of ArduboyPlaytune (MIT, Chris J. Martinez, Kevin Bates, Josh Goebel, Scott Allen). Based on Len Shustek's Playtune. */
#ifndef ARDUBOY_PLAYTUNE_H
#define ARDUBOY_PLAYTUNE_H
#include <Arduino.h>
#define AVAILABLE_TIMERS 2
#define TUNE_OP_PLAYNOTE 0x90
#define TUNE_OP_STOPNOTE 0x80
#define TUNE_OP_RESTART 0xE0
#define TUNE_OP_STOP 0xF0
class ArduboyPlaytune {
 public:
  ArduboyPlaytune(boolean (*outEn)());
  void initChannel(byte pin);
  void playScore(const byte *score);
  void stopScore();
  boolean playing();
  void tone(unsigned int frequency, unsigned long duration);
  void toneMutesScore(boolean mute);
  void closeChannels();
  void playNote(byte chan, byte note);
  void stopNote(byte chan);
};
#endif
