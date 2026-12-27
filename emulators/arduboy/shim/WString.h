#ifndef WSTRING_H
#define WSTRING_H
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
class String {
 public:
  String(const char *s = "") { set(s, strlen(s)); }
  String(const String &o) { set(o.buf, o.len); }
  String(char c) { char t[2] = {c, 0}; set(t, 1); }
  String(int v, unsigned base = 10) { fromNum((long)v, base); }
  String(unsigned v, unsigned base = 10) { fromNum((long)v, base); }
  String(long v, unsigned base = 10) { fromNum(v, base); }
  String(unsigned long v, unsigned base = 10) { fromNum((long)v, base); }
  ~String() { free(buf); }
  String &operator=(const String &o) { if (this != &o) { free(buf); set(o.buf, o.len); } return *this; }
  String &operator=(const char *s) { free(buf); set(s, strlen(s)); return *this; }
  String &operator+=(const String &o) { append(o.buf, o.len); return *this; }
  String &operator+=(const char *s) { append(s, strlen(s)); return *this; }
  String &operator+=(char c) { append(&c, 1); return *this; }
  friend String operator+(const String &a, const String &b) { String r(a); r += b; return r; }
  friend String operator+(const String &a, const char *b) { String r(a); r += b; return r; }
  friend String operator+(const char *a, const String &b) { String r(a); r += b; return r; }
  bool operator==(const String &o) const { return len == o.len && memcmp(buf, o.buf, len) == 0; }
  bool operator==(const char *s) const { return strcmp(buf, s) == 0; }
  bool operator!=(const String &o) const { return !(*this == o); }
  char operator[](unsigned i) const { return i < len ? buf[i] : 0; }
  const char *c_str() const { return buf; }
  unsigned length() const { return len; }
 private:
  void set(const char *s, unsigned n) { buf = (char *)malloc(n + 1); memcpy(buf, s, n); buf[n] = 0; len = n; }
  void append(const char *s, unsigned n) { buf = (char *)realloc(buf, len + n + 1); memcpy(buf + len, s, n); len += n; buf[len] = 0; }
  void fromNum(long v, unsigned base) {
    char t[34]; char *p = t + sizeof t; *--p = 0; bool neg = v < 0 && base == 10; unsigned long u = neg ? -v : v;
    do { unsigned d = u % base; u /= base; *--p = d < 10 ? '0' + d : 'A' + d - 10; } while (u);
    if (neg) *--p = '-';
    set(p, strlen(p));
  }
  char *buf = nullptr;
  unsigned len = 0;
};
#endif
