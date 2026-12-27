/* Raw deflate (RFC 1951) codec for hibernation snapshot pages. Each chunk is one dynamic Huffman block with no matches outside the chunk. */
#ifndef TC_HIB_DF_H
#define TC_HIB_DF_H
#include <stdint.h>

/* Compresses n (1..TC_HIB_LZ_CHUNK) bytes into dst of size n. Returns the packed length, or 0 if not below n: the caller stores raw data. */
uint32_t tc_hib_df_pack(uint8_t *dst, const uint8_t *src, uint32_t n);
#endif
