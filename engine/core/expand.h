/* Blobs of the data carts of the running program, built one at a time in the scratch window. A host without a store uses the defaults in lua_blob.c. */
#ifndef TC_EXPAND_H
#define TC_EXPAND_H
#include <stdint.h>
#include "store.h"

/* Calls name() for every blob of the program's data carts, ordered by cart name, store order and table order. Returns the number of blobs. */
int tc_expand_names(void (*name)(void *ctx, const uint8_t *s, uint32_t n), void *ctx);
void tc_expand_reset(void);
/* Number of data carts with blobs that the last tc_expand_names() or tc_expand_read() searched. */
int tc_expand_carts(void);
/* Returns 0 (blob in *p, *len, valid until the next use of the scratch window), -1 (no cart has the blob) or -2 (read error, see why). */
int tc_expand_read(const uint8_t *name, uint32_t n, const uint8_t **p, uint32_t *len, char *why, unsigned why_len);
/* Sets the data cart that started the WASM program: data_read("") means that cart. tc_expand_reset() forgets the name. */
void tc_expand_launched(const char *name);
#endif
