/* Test WASM program: the left half of the screen shows has("fast") from init, the right half from update. */
#include "../include/tc_api.h"

static int at_init, at_update;
TC_EXPORT("init") void init(void) { at_init = has("fast"); }
TC_EXPORT("update") void update(void) { at_update = has("fast"); }
TC_EXPORT("draw") void draw(void) {
    cls(0); color(7);
    if (at_init) rectfill(0, 0, width() / 2 - 1, height() - 1);
    if (at_update) rectfill(width() / 2, 0, width() - 1, height() - 1);
}
