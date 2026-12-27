/* A user's file as a data cart. The device builds the cart in memory and does not change the file on the volume. */
#ifndef T9_DATACART_H
#define T9_DATACART_H
#include <stddef.h>
#include <stdint.h>

enum { T9_DC_HDR_MAX = 24 + 1 + 64 + 1 + 32 + 1 + 3 + 8 };
/* Writes the header to out[T9_DC_HDR_MAX] and returns its length. Name: file stem. Extension: lower case. Above file_max: ranged cart, CRC zero. */
size_t t9_datacart_header(uint8_t *out, const char *file, const char *target, uint32_t body_len, uint32_t file_max);
/* CRC of the whole cart. Call order: start (header with a zero CRC field), add (body), set (result into the header). */
uint32_t t9_datacart_crc_start(const uint8_t *hdr, size_t hdr_len);
uint32_t t9_datacart_crc_add(uint32_t crc, const uint8_t *p, size_t n);
void t9_datacart_crc_set(uint8_t *hdr, uint32_t crc);
#endif
