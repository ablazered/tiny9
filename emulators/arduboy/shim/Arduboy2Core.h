/* Arduboy2 hardware layer for the shim: same names and button bits as the AVR library (Arduboy 1.0 wiring), without registers. */
#ifndef ARDUBOY2_CORE_H
#define ARDUBOY2_CORE_H
#include <Arduino.h>
#include <avr/power.h>
#include <avr/sleep.h>

#define ARDUBOY_10
#define RGB_ON LOW
#define RGB_OFF HIGH
#define RED_LED 10
#define GREEN_LED 11
#define BLUE_LED 9
#define LEFT_BUTTON _BV(5)
#define RIGHT_BUTTON _BV(6)
#define UP_BUTTON _BV(7)
#define DOWN_BUTTON _BV(4)
#define A_BUTTON _BV(3)
#define B_BUTTON _BV(2)
#define PIN_SPEAKER_1 5
#define PIN_SPEAKER_2 13
#define OLED_PIXELS_INVERTED 0xA7
#define OLED_PIXELS_NORMAL 0xA6
#define OLED_ALL_PIXELS_ON 0xA5
#define OLED_PIXELS_FROM_RAM 0xA4
#define OLED_VERTICAL_FLIPPED 0xC0
#define OLED_VERTICAL_NORMAL 0xC8
#define OLED_HORIZ_FLIPPED 0xA0
#define OLED_HORIZ_NORMAL 0xA1
#define WIDTH 128
#define HEIGHT 64
#define ARDUBOY_NO_USB

class Arduboy2Core {
 public:
  Arduboy2Core() {}
  static void boot() {}
  static void safeMode() {}
  static void idle();
  static void displayOff() {}
  static void displayOn() {}
  static constexpr uint8_t width() { return WIDTH; }
  static constexpr uint8_t height() { return HEIGHT; }
  static uint8_t buttonsState();
  static void paintScreen(const uint8_t *image);
  static void paintScreen(uint8_t image[], bool clear = false);
  static void blank() {}
  static void invert(bool inverse);
  static void allPixelsOn(bool on);
  static void flipVertical(bool flipped) { (void)flipped; }
  static void flipHorizontal(bool flipped) { (void)flipped; }
  static void sendLCDCommand(uint8_t command) { (void)command; }
  static void setRGBled(uint8_t, uint8_t, uint8_t) {}
  static void setRGBled(uint8_t, uint8_t) {}
  static void freeRGBled() {}
  static void digitalWriteRGB(uint8_t, uint8_t, uint8_t) {}
  static void digitalWriteRGB(uint8_t, uint8_t) {}
  static unsigned long generateRandomSeed();
  static void delayShort(uint16_t ms) { delay(ms); }
  static void exitToBootloader() {}
  static void LCDDataMode() {}
  static void LCDCommandMode() {}
  static void SPItransfer(uint8_t) {}
  static uint8_t SPItransferAndRead(uint8_t) { return 0; }
  static void paint8Pixels(uint8_t) {}
  static bool invertState();
  static bool allOnState();
};
#endif
