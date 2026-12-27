/* String formatting only, for the freestanding WASM build: %d %i %u %ld %lu %x %X %c %s %%, width, zero padding and '-'. */
#ifndef MINI_STDIO_H
#define MINI_STDIO_H
#include <stddef.h>
#include <stdarg.h>
#ifdef __cplusplus
extern "C" {
#endif
int vsnprintf(char *, size_t, const char *, va_list);
int snprintf(char *, size_t, const char *, ...);
int sprintf(char *, const char *, ...);
#ifdef __cplusplus
}
#endif
#endif
