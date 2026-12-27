/* Test WASM program. The saved engine_version() is for comparison with engine() in Lua. */
#include "../include/tc_api.h"

TC_EXPORT("init") void init(void) { int v = engine_version(); save_put(0, &v, 4); }
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) {}
