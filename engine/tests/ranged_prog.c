/* Test program for a ranged data cart (flag 64) with no cart_buffer export. */
#include "../include/tc_api.h"

enum { READ_MAX = 4096, LONG_READ = 20000 };
static unsigned char buf[LONG_READ];
static unsigned char mix(unsigned i) { unsigned x = i * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (unsigned char)(x >> 24); }
static unsigned char blocky(unsigned i) { return (i >> 16) % 5 == 2 ? mix(i) : mix(i >> 5); }

static int r[6];
static void check_read(int len, int off, int want) {
    int expect = len - off < want ? len - off : want;
    int got = data_read("", off, buf, want);
    r[1]++;
    int ok = got == expect;
    for (int k = 0; ok && k < got; k++) ok = buf[k] == (len & 1 ? blocky((unsigned)(off + k)) : mix((unsigned)(off + k)));
    if (!ok) { r[2]++; if (r[3] < 0) r[3] = off; }
}

TC_EXPORT("cart_file") int cart_file(int kind) { return kind != 0; }

TC_EXPORT("cart_start") int cart_start(int len) {
    r[0] = len; r[1] = r[2] = r[4] = r[5] = 0; r[3] = -1;
    unsigned seed = 12345u;
    for (int i = 0; i < (len & 1 ? 100 : 400); i++) {        /* All reads run in one call, and a call has a time budget. An odd-length cart gets fewer reads. */
        seed = seed * 1103515245u + 12345u;
        int off = (int)((seed >> 4) % (unsigned)len);
        seed = seed * 1103515245u + 12345u;
        check_read(len, off, 1 + (int)((seed >> 8) % READ_MAX));
    }
    if (len & 1) {
        for (int at = 4096; at < len; at += 4096) check_read(len, at - 7, 20);
        for (int at = 0; at < len; at += LONG_READ) check_read(len, at, LONG_READ);
    }
    r[4] = data_read("", len, buf, 8);
    r[5] = data_read("", -1, buf, 8);
    save_put(0, r, sizeof r);
    return r[2] != 0 || r[4] != 0 || r[5] != -1;
}

TC_EXPORT("init") void init(void) {}
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) { cls(0); }
