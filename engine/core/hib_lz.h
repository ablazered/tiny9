/* Hibernation snapshot codec in the LZ4 block layout. Each chunk of up to TC_HIB_LZ_CHUNK bytes is coded independently. */
#ifndef TC_HIB_LZ_H
#define TC_HIB_LZ_H
#include <stdint.h>

enum { TC_HIB_LZ_CHUNK = 4096, TC_HIB_LZ_BOUND = TC_HIB_LZ_CHUNK + TC_HIB_LZ_CHUNK / 255 + 16 };

/* n is 1..TC_HIB_LZ_CHUNK, dst holds TC_HIB_LZ_BOUND bytes. Returns the coded length, or 0 if not shorter than n (store the chunk as is). */
uint32_t tc_hib_lz_pack(uint8_t *dst, const uint8_t *src, uint32_t n);
/* Expands clen coded bytes to exactly n bytes at dst. 0 = ok, -1 = the coded bytes are damaged (nothing is written outside dst[0..n)). */
int tc_hib_lz_unpack(uint8_t *dst, uint32_t n, const uint8_t *src, uint32_t clen);
#endif
