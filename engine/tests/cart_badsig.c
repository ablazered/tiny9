/* Test cart whose cart_buffer returns i64. tc_run_wasm_data must reject the cart before calling cart_buffer. */
#include "../include/tc_api.h"

TC_EXPORT("cart_buffer") long long cart_buffer(int len) { return len > 0 ? 0x1122334455667788LL : 0; }
TC_EXPORT("cart_start") int cart_start(int len) { return len; }

TC_EXPORT("init") void init(void) {}
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) { cls(0); print("badsig", 10, 10); }
