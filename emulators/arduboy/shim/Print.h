/* Arduino Print (print/println of numbers and strings on top of write(byte)): clean-room, same public API. */
#ifndef PRINT_H
#define PRINT_H
#include <stdint.h>
#include <stddef.h>
#include "WString.h"
#define DEC 10
#define HEX 16
#define OCT 8
#define BIN 2
class __FlashStringHelper;
class Print;
class Printable {
 public:
  virtual size_t printTo(Print &p) const = 0;
};
class Print {
 public:
  virtual ~Print() {}
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t *buf, size_t n);
  size_t write(const char *s);
  size_t write(const char *buf, size_t n) { return write((const uint8_t *)buf, n); }
  size_t print(const __FlashStringHelper *s);
  size_t print(const char *s) { return write(s); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t print(unsigned char v, int base = DEC) { return print((unsigned long)v, base); }
  size_t print(int v, int base = DEC) { return print((long)v, base); }
  size_t print(unsigned int v, int base = DEC) { return print((unsigned long)v, base); }
  size_t print(long v, int base = DEC);
  size_t print(unsigned long v, int base = DEC);
  size_t print(double v, int digits = 2);
  size_t print(const Printable &p) { return p.printTo(*this); }
  size_t print(const String &s) { return write(s.c_str()); }
  size_t println(const String &s) { size_t n = print(s); return n + println(); }
  size_t println(void) { return write("\r\n"); }
  size_t println(const __FlashStringHelper *s) { size_t n = print(s); return n + println(); }
  size_t println(const char *s) { size_t n = print(s); return n + println(); }
  size_t println(char c) { size_t n = print(c); return n + println(); }
  size_t println(unsigned char v, int base = DEC) { size_t n = print(v, base); return n + println(); }
  size_t println(int v, int base = DEC) { size_t n = print(v, base); return n + println(); }
  size_t println(unsigned int v, int base = DEC) { size_t n = print(v, base); return n + println(); }
  size_t println(long v, int base = DEC) { size_t n = print(v, base); return n + println(); }
  size_t println(unsigned long v, int base = DEC) { size_t n = print(v, base); return n + println(); }
  size_t println(double v, int digits = 2) { size_t n = print(v, digits); return n + println(); }
  size_t println(const Printable &p) { size_t n = print(p); return n + println(); }
};
#endif
