/* The part of the Arduino core that Arduboy sketches use, on a virtual clock (see ab_rt.cpp). */
#ifndef ARDUINO_H
#define ARDUINO_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <avr/pgmspace.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#define ARDUINO 10819
#define F_CPU 16000000UL
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define LSBFIRST 0
#define MSBFIRST 1
#ifndef PI
#define PI 3.1415926535897932384626433832795
#endif
#define HALF_PI 1.5707963267948966192313216916398
#define TWO_PI 6.283185307179586476925286766559
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define A0 18
#define A1 19
#define A2 20
#define A3 21
#define A4 22
#define A5 23
#undef min
#undef max
#undef abs
#undef round
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define abs(x) ((x) > 0 ? (x) : -(x))
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define round(x) ((x) >= 0 ? (long)((x) + 0.5) : (long)((x) - 0.5))
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)
#define sq(x) ((x) * (x))
#define lowByte(w) ((uint8_t)((w) & 0xff))
#define highByte(w) ((uint8_t)((w) >> 8))
#define bitRead(value, bit) (((value) >> (bit)) & 0x01)
#define bitSet(value, bit) ((value) |= (1UL << (bit)))
#define bitClear(value, bit) ((value) &= ~(1UL << (bit)))
#define bitWrite(value, bit, bitvalue) ((bitvalue) ? bitSet(value, bit) : bitClear(value, bit))
#define bit(b) (1UL << (b))
#define _BV(b) (1UL << (b))
#define clockCyclesPerMicrosecond() (F_CPU / 1000000L)
#define interrupts() sei()
#define noInterrupts() cli()

typedef bool boolean;
typedef uint8_t byte;
typedef uint16_t word;

#ifdef __cplusplus
extern "C" {
#endif
unsigned long millis(void);
unsigned long micros(void);
void delay(unsigned long ms);
void delayMicroseconds(unsigned int us);
long ab_random(long max);
long ab_random2(long min, long max);
void randomSeed(unsigned long seed);
long map(long x, long in_min, long in_max, long out_min, long out_max);
#ifdef __cplusplus
}
static inline long random(void) { return ab_random(2147483647L); }
static inline long random(long max) { return ab_random(max); }
static inline long random(long min, long max) { return ab_random2(min, max); }
void tone(uint8_t pin, unsigned int freq, unsigned long duration = 0);
void noTone(uint8_t pin);
static inline void init(void) {}
static inline void pinMode(uint8_t, uint8_t) {}
static inline void digitalWrite(uint8_t, uint8_t) {}
static inline int digitalRead(uint8_t) { return 1; }
static inline int analogRead(uint8_t) { return 0; }
static inline void analogWrite(uint8_t, int) {}
static inline uint16_t makeWord(uint16_t w) { return w; }
static inline uint16_t makeWord(uint8_t h, uint8_t l) { return (uint16_t)((h << 8) | l); }
void setup(void);
void loop(void);

class SerialStub {
 public:
  void begin(unsigned long) {}
  void end() {}
  void flush() {}
  template <typename T> size_t print(T) { return 0; }
  template <typename T> size_t print(T, int) { return 0; }
  template <typename T> size_t println(T) { return 0; }
  template <typename T> size_t println(T, int) { return 0; }
  size_t println() { return 0; }
  explicit operator bool() const { return false; }
  int available() { return 0; }
  int read() { return -1; }
  size_t write(uint8_t) { return 0; }
  size_t write(const uint8_t *, size_t) { return 0; }
};
extern SerialStub Serial;
#include "Print.h"

#endif
#endif
