/* Benchmark of cartridge body decoding (CRC included) in ns per output byte: bench A.t9 B.t9 ... */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "cart.h"

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

int main(int argc, char **argv) {
    uint8_t **carts = calloc((size_t)argc, sizeof *carts);
    tc_cart_info *ci = calloc((size_t)argc, sizeof *ci);
    uint32_t cap = 0, raw = 0, stored = 0;
    int dict = 0, n = 0;
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        if (!f) { perror(argv[i]); return 1; }
        fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
        carts[n] = malloc((size_t)len);
        if (fread(carts[n], 1, (size_t)len, f) != (size_t)len || tc_cart_parse(carts[n], (uint32_t)len, &ci[n])) { fprintf(stderr, "bad cart %s\n", argv[i]); return 1; }
        fclose(f);
        if (ci[n].raw_len > cap) cap = ci[n].raw_len;
        raw += ci[n].raw_len; stored += ci[n].body_len; dict += (ci[n].flags & TC_CART_FLAG_DICT1) != 0;
        n++;
    }
    uint8_t *dst = malloc(cap + 1);
    int reps = 0;
    double t0 = now(), t;
    do {
        for (int i = 0; i < n; i++) if (tc_cart_body(&ci[i], dst, ci[i].raw_len)) { fprintf(stderr, "decode failed\n"); return 1; }
        reps++;
    } while ((t = now() - t0) < 1.0);
    printf("%d carts (%d with dictionary): body %u B -> %u B; %.2f ns per output byte, %.1f us per cart\n", n, dict, stored, raw,
           t * 1e9 / ((double)raw * reps), t * 1e6 / ((double)n * reps));
    return 0;
}
