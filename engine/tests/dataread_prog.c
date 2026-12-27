/* WASM test cart that reads sibling data carts with data_read. tests/test_launch.c checks the results in the cart's save image. */
#include "../include/tc_api.h"

static char buf[16];

TC_EXPORT("cart_buffer") char *cart_buffer(int len) { return len > 15 ? 0 : buf; }

TC_EXPORT("cart_start") int cart_start(int len) {
    struct { int r[7]; unsigned char bios[8], tail[8], zip[8], game[4]; } o = {{0}, {0}, {0}, {0}, {0}};
    unsigned char scratch[8];
    (void)len;
    o.r[0] = data_read("BIOS", 0, o.bios, 8);
    o.r[1] = data_read("BIOS", 96, o.tail, 8);
    o.r[2] = data_read("BIOS", 100, scratch, 8);
    o.r[3] = data_read("nope", 0, scratch, 8);
    o.r[4] = data_read("Zip", 1000, o.zip, 8);
    o.r[5] = data_read("", 0, o.game, 4);
    o.r[6] = data_read("BIOS", -1, scratch, 8);
    return save_put(0, &o, sizeof o);
}

TC_EXPORT("init") void init(void) {}
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) { cls(0); }
