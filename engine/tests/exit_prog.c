/* A WASM test program that calls exit() on its second frame to return to the shell. */
#include "../include/tc_api.h"

static int n;

TC_EXPORT("init") void init(void) {}
TC_EXPORT("update") void update(void) { if (++n == 2) exit(); }
TC_EXPORT("draw") void draw(void) { cls(0); print("exit", 10, 10); }
