#include "../include/tc_api.h"

static char buf[65];
static int have, kind = -1;

TC_EXPORT("cart_file") int cart_file(int k) { kind = k; return k > 1; }

TC_EXPORT("cart_buffer") char *cart_buffer(int len) { return len > 64 ? 0 : buf; }

TC_EXPORT("cart_start") int cart_start(int len) {
    if (kind >= 0) {
        char o[7] = { 'F', (char)('0' + kind), len > 0 ? buf[0] : '.', len > 1 ? buf[1] : '.', len > 2 ? buf[2] : '.', len > 3 ? buf[3] : '.', 0 };
        for (int i = 0; i < 7; i++) buf[i] = o[i];
        have = 1;
        return save_put(0, buf, 6);
    }
    if (len < 1 || buf[0] != 'D') return 7;
    buf[len] = 0;
    have = 1;
    return save_put(0, buf, len);
}

TC_EXPORT("init") void init(void) {}
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) { cls(0); if (have) print(buf, 10, 10); }
