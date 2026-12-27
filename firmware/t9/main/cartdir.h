/* Directory of the "carts" partition (layout: carts.py). Do not mmap it: with a mapping, writes to the saves partition stop cache and engine. */
#ifndef T9_CARTDIR_H
#define T9_CARTDIR_H
#include <stdint.h>
#include "slots.h"

#define T9_CART_MIN 27
#define T9_CARTDIR_BYTES 16384
typedef struct { t9_flash fl; uint32_t count; uint8_t raw[T9_CARTDIR_BYTES]; } t9_cartdir;
/* header is valid only during the call. len is the file length. */
typedef void (*t9_cartdir_fn)(void *ctx, const char *key, const uint8_t *header, uint32_t len, uint32_t header_len);

/* Returns 0, or -1 without a valid directory. Only fl.read and fl.size are used. */
int t9_cartdir_open(t9_cartdir *d, const t9_flash *fl);
/* Returns 0, or -1 if `key` is not found. The cartridge body is not read: the core checks the CRC at launch. */
int t9_cartdir_find(const t9_cartdir *d, const char *key, uint32_t *off, uint32_t *len);
/* Calls fn in directory order for each cartridge that t9_cartdir_find accepts and whose TCRT header fits in hdr (hdr_cap bytes). */
void t9_cartdir_each(const t9_cartdir *d, uint8_t *hdr, uint32_t hdr_cap, t9_cartdir_fn fn, void *ctx);
#endif
