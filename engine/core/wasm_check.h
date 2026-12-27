/* Validator for WASM modules. wasm3 0.5.0 checks little, so a damaged or hostile module can make wasm3 read and write outside its memory. */
#ifndef TC_WASM_CHECK_H
#define TC_WASM_CHECK_H
#include <stdint.h>

/* Returns NULL if valid (WASM 1.0, sign extension, saturating conversions, memory.copy/fill, function imports only), else static error text. Uses 4+ KB of C heap. */
const char *tc_wasm_check(const uint8_t *bin, uint32_t len);
#endif
