#ifndef FUZZ_H
#define FUZZ_H
#include <stddef.h>
#include <stdint.h>

/* State from one input must not change the behavior of the next. Report failures of the tested code with FUZZ_CHECK. */
void fuzz_one(const uint8_t *data, size_t len);

/* Zeroed block. Access past the end stops the program. Without AddressSanitizer, n is rounded up to align and fuzz_free checks the bytes before the block. */
void *fuzz_alloc(size_t n, size_t align);
void fuzz_free(void *p);
uint8_t *fuzz_copy(const uint8_t *p, size_t n);

void fuzz_fail(const char *file, int line, const char *what);
#define FUZZ_CHECK(c) do { if (!(c)) fuzz_fail(__FILE__, __LINE__, #c); } while (0)
#endif
