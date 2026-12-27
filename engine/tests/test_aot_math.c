/* Tests the cart's double math (aot/libaot.c) against the host's. Integer rounding must match exactly. sqrt must be within 2 ulp. */
#include <math.h>
#include <stdio.h>
#define sqrt cart_sqrt
#define floor cart_floor
#define ceil cart_ceil
#define trunc cart_trunc
#define nearbyint cart_nearbyint
#define memcpy cart_memcpy
#define memmove cart_memmove
#define memset cart_memset
#define memcmp cart_memcmp
#include "../aot/libaot.c"
#undef sqrt
int main(void) {
    static const double v[] = { 0, 0.3, 0.5, 0.7, 1, 1.5, 2.5, 3.5, 2.4999, 1e10 + 0.5, 123456.789, 4503599627370495.5, 1e300, 5e-324, 2, 3, 1e-5, 9, 1e20 };
    int bad = 0;
    for (unsigned i = 0; i < sizeof v / sizeof *v; i++) for (int s = 0; s < 2; s++) {
        double x = s ? -v[i] : v[i];
        if (cart_floor(x) != floor(x) || cart_ceil(x) != ceil(x) || cart_trunc(x) != trunc(x) || cart_nearbyint(x) != nearbyint(x)) { printf("FAIL rounding of %g\n", x); bad++; }
        if (!s) { double a = cart_sqrt(x), b = sqrt(x), r = b ? (a - b) / b : a; if (r < 0) r = -r; if (r > 4.5e-16) { printf("FAIL sqrt %g: %g vs %g\n", x, a, b); bad++; } }
    }
    printf(bad ? "test_aot_math: %d FAILED\n" : "test_aot_math: all passed\n", bad);
    return bad != 0;
}
