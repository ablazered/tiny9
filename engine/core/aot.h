/* Machine code of a cart (TLV 0x0D, docs/cart.md). Installed carts run it only with the user's consent, built-in carts always. */
#ifndef TC_AOT_H
#define TC_AOT_H
#include <stdint.h>
#include "cart.h"

#define TC_AOT_CHIP_ESP32S3 1
#define TC_AOT_ABI 1
#define TC_AOT_WORK (2u << TC_BLOCK_LOG2_MAX)

enum { TC_AOT_OK = 0, TC_AOT_BAD = -1 };

/* Stages the machine code of program cart ci from ci->part, else from the store under key. NULL key: nothing is staged. NULL ci: end of launch. */
void tc_aot_stage(const tc_cart_info *ci, const char *key);
const tc_cart_aot *tc_aot_staged(void);
/* Checks the staged part and keeps work (TC_AOT_WORK bytes) for tc_aot_read. TC_AOT_BAD: part damaged or unreadable. */
int tc_aot_open(uint8_t *work);
/* Needs a successful tc_aot_open. Returns TC_AOT_OK or TC_AOT_BAD. */
int tc_aot_read(uint32_t off, uint8_t *dst, uint32_t n);
/* Returns this host's TC_AOT_CHIP_* value, 0 for none. The firmware defines this function, other hosts keep the weak default of 0. */
int tc_host_aot_chip(void);
/* 1 if the cart (header is enough) is WASM with machine code for this host's chip and loader. Installing such a cart needs the user's consent. */
int tc_cart_system_code(const uint8_t *cart, uint32_t len);
#endif
