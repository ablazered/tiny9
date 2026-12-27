/* libc subset for the freestanding WASM build (not the native build). malloc is a bump allocator and free() does nothing. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

void *memcpy(void *d, const void *s, size_t n) { __builtin_memcpy(d, s, n); return d; }
void *memmove(void *d, const void *s, size_t n) { __builtin_memmove(d, s, n); return d; }
void *memset(void *d, int c, size_t n) { __builtin_memset(d, c, n); return d; }
int memcmp(const void *x, const void *y, size_t n) { const uint8_t *a = x, *b = y; for (; n; n--, a++, b++) if (*a != *b) return *a - *b; return 0; }
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
size_t strnlen(const char *s, size_t n) { size_t i = 0; while (i < n && s[i]) i++; return i; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (uint8_t)*a - (uint8_t)*b; }
int strncmp(const char *a, const char *b, size_t n) { for (; n; n--, a++, b++) { if (*a != *b || !*a) return (uint8_t)*a - (uint8_t)*b; } return 0; }
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
char *strncpy(char *d, const char *s, size_t n) { size_t i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return 0; } }

static uint8_t arena[32 * 1024] __attribute__((aligned(8)));
static size_t arena_top;
void *malloc(size_t n) {
  n = (n + 7) & ~(size_t)7;
  if (arena_top + n + 8 > sizeof arena) return 0;
  uint8_t *p = arena + arena_top + 8;
  *(size_t *)(p - 8) = n;
  arena_top += n + 8;
  return p;
}
void free(void *p) { (void)p; }
void *realloc(void *p, size_t n) {
  if (!p) return malloc(n);
  size_t old = *(size_t *)((uint8_t *)p - 8);
  if (n <= old) return p;
  void *q = malloc(n);
  if (q) memcpy(q, p, old);
  return q;
}
void *calloc(size_t a, size_t b) { void *p = malloc(a * b); if (p) memset(p, 0, a * b); return p; }
int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }
int atoi(const char *s) { int v = 0, neg = 0; if (*s == '-') { neg = 1; s++; } while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return neg ? -v : v; }
static uint32_t rs = 1;
void srand(unsigned s) { rs = s ? s : 1; }
int rand(void) { rs = rs * 1103515245u + 12345u; return (int)((rs >> 16) & 32767); }

double sqrt(double x) { return __builtin_sqrt(x); }
float sqrtf(float x) { return __builtin_sqrtf(x); }
double fabs(double x) { return __builtin_fabs(x); }
float fabsf(float x) { return __builtin_fabsf(x); }
double floor(double x) { return __builtin_floor(x); }
float floorf(float x) { return __builtin_floorf(x); }
double ceil(double x) { return __builtin_ceil(x); }
float ceilf(float x) { return __builtin_ceilf(x); }
double fmod(double a, double b) { return a - b * __builtin_trunc(a / b); }
static double wrap_pi(double x) { const double tp = 6.283185307179586; x = x - tp * __builtin_floor(x / tp + 0.5); return x; }
double sin(double x) { x = wrap_pi(x); double x2 = x * x; return x * (1 - x2 / 6 * (1 - x2 / 20 * (1 - x2 / 42 * (1 - x2 / 72 * (1 - x2 / 110))))); }
double cos(double x) { return sin(x + 1.5707963267948966); }
double tan(double x) { return sin(x) / cos(x); }
float sinf(float x) { return (float)sin(x); }
float cosf(float x) { return (float)cos(x); }
double atan(double x) { double a = x < 0 ? -x : x, r; if (a > 1) r = 1.5707963267948966 - atan(1 / a); else { double a2 = a * a; r = a * (0.9998660 + a2 * (-0.3302995 + a2 * (0.1801410 + a2 * (-0.0851330 + a2 * 0.0208351)))); } return x < 0 ? -r : r; }
double atan2(double y, double x) {
  if (x > 0) return atan(y / x);
  if (x < 0) return y >= 0 ? atan(y / x) + 3.141592653589793 : atan(y / x) - 3.141592653589793;
  return y > 0 ? 1.5707963267948966 : y < 0 ? -1.5707963267948966 : 0;
}
float atan2f(float y, float x) { return (float)atan2(y, x); }
double exp(double x) { double r = 1, t = 1; for (int i = 1; i < 20; i++) { t *= x / i; r += t; } return r; }
double log(double x) { if (x <= 0) return -1e30; double y = (x - 1) / (x + 1), y2 = y * y, r = 0, t = y; for (int i = 1; i < 40; i += 2) { r += t / i; t *= y2; } return 2 * r; }
double pow(double a, double b) { return exp(b * log(a)); }

void *__dso_handle;
int __cxa_atexit(void (*f)(void *), void *a, void *d) { (void)f; (void)a; (void)d; return 0; }
void __cxa_pure_virtual(void) { __builtin_trap(); }
void *_Znwm(size_t n) { return malloc(n); }
void *_Znam(size_t n) { return malloc(n); }
void _ZdlPv(void *p) { free(p); }
void _ZdaPv(void *p) { free(p); }
void _ZdlPvm(void *p, size_t n) { (void)n; free(p); }

#include <stdarg.h>
int vsnprintf(char *out, size_t cap, const char *f, va_list ap) {
  size_t n = 0;
#define PUT(ch) do { if (n + 1 < cap) out[n] = (char)(ch); n++; } while (0)
  for (; *f; f++) {
    if (*f != '%') { PUT(*f); continue; }
    f++;
    int left = 0, zero = 0, width = 0, lng = 0;
    for (;; f++) { if (*f == '-') left = 1; else if (*f == '0') zero = 1; else break; }
    while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
    while (*f == 'l') { lng = 1; f++; }
    char tmp[24], *t = tmp + sizeof tmp;
    const char *s = 0;
    size_t len = 0;
    if (*f == 'd' || *f == 'i' || *f == 'u' || *f == 'x' || *f == 'X') {
      int sign = 0;
      unsigned long v;
      if (*f == 'd' || *f == 'i') { long x = lng ? va_arg(ap, long) : va_arg(ap, int); sign = x < 0; v = sign ? 0UL - (unsigned long)x : (unsigned long)x; }
      else v = lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
      unsigned base = (*f == 'x' || *f == 'X') ? 16 : 10;
      do { unsigned d = (unsigned)(v % base); *--t = (char)(d < 10 ? '0' + d : (*f == 'X' ? 'A' : 'a') + d - 10); v /= base; } while (v);
      if (sign) *--t = '-';
      s = t; len = (size_t)(tmp + sizeof tmp - t);
    } else if (*f == 'c') { *--t = (char)va_arg(ap, int); s = t; len = 1; }
    else if (*f == 's') { s = va_arg(ap, const char *); if (!s) s = "(null)"; len = strlen(s); }
    else if (*f == '%') { PUT('%'); continue; }
    else break;
    for (size_t pad = (size_t)width > len && !left ? (size_t)width - len : 0; pad; pad--) PUT(zero && *f != 's' ? '0' : ' ');
    for (size_t k = 0; k < len; k++) PUT(s[k]);
    for (size_t pad = (size_t)width > len && left ? (size_t)width - len : 0; pad; pad--) PUT(' ');
  }
  if (cap) out[n < cap ? n : cap - 1] = 0;
  return (int)n;
#undef PUT
}
int snprintf(char *o, size_t c, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(o, c, f, a); va_end(a); return r; }
int sprintf(char *o, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(o, (size_t)-1 >> 1, f, a); va_end(a); return r; }

char *itoa(int v, char *buf, int base) {
  char tmp[34], *t = tmp + sizeof tmp, *o = buf;
  unsigned u = v < 0 && base == 10 ? 0u - (unsigned)v : (unsigned)v;
  *--t = 0;
  do { unsigned d = u % (unsigned)base; *--t = (char)(d < 10 ? '0' + d : 'a' + d - 10); u /= (unsigned)base; } while (u);
  if (v < 0 && base == 10) *--t = '-';
  while ((*o++ = *t++)) {}
  return buf;
}
