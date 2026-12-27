#include "Print.h"
#include <string.h>

size_t Print::write(const uint8_t *buf, size_t n) {
  size_t i = 0;
  while (i < n && write(buf[i])) i++;
  return i;
}
size_t Print::write(const char *s) { return s ? write((const uint8_t *)s, strlen(s)) : 0; }
size_t Print::print(const __FlashStringHelper *s) { return write((const char *)s); }
size_t Print::print(unsigned long v, int base) {
  if (base == 0) return write((uint8_t)v);
  if (base < 2) base = 10;
  char buf[34];
  char *p = buf + sizeof buf;
  *--p = 0;
  do { unsigned d = v % base; v /= base; *--p = d < 10 ? '0' + d : 'A' + d - 10; } while (v);
  return write(p);
}
size_t Print::print(long v, int base) {
  if (base == 10 && v < 0) return write((uint8_t)'-') + print((unsigned long)-v, 10);
  return print((unsigned long)v, base);
}
size_t Print::print(double v, int digits) {
  size_t n = 0;
  if (v != v) return write("nan");
  if (v < 0) { n += write((uint8_t)'-'); v = -v; }
  double r = 0.5;
  for (int i = 0; i < digits; i++) r /= 10.0;
  v += r;
  unsigned long ip = (unsigned long)v;
  double fr = v - (double)ip;
  n += print(ip, 10);
  if (digits > 0) {
    n += write((uint8_t)'.');
    while (digits-- > 0) { fr *= 10.0; unsigned d = (unsigned)fr; n += write((uint8_t)('0' + d)); fr -= d; }
  }
  return n;
}
