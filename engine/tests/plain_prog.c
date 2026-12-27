/* Test cart without cart data or file access. */
#include "../include/tc_api.h"

TC_EXPORT("init") void init(void) {}
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) { cls(0); color(7); print("plain", 4, 4); }
