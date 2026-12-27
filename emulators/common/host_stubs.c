/* Host stubs for the native tools (runner, tests). Save data is not persistent and there are no data carts. */
#include <stdlib.h>
#include "tc.h"
#include "arena.h"

void *tc_host_arena(size_t need) { return calloc(1, need); }
void tc_host_save_load(uint8_t *buf, int len) { (void)buf; (void)len; }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }
__attribute__((weak)) int tc_data_read(const char *name, int off, uint8_t *dst, int len) { (void)name; (void)off; (void)dst; (void)len; return -1; }
