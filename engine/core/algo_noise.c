/* p5.js (and Processing) noise() in Q16, same numbers on all targets. The table comes from the same LCG as noiseSeed() of p5.js (a = 1664525, c = 1013904223, m = 2^32). Unlike p5.js, table values are 16-bit and the sum is limited to 0..1. The cosine is a table with linear interpolation. */
#include "algo.h"
#include "board.h"
#include "arena.h"
#include "algo_noise_tab.h"

enum { SIZE = 4095, YWRAP = 1 << 4, ZWRAP = 1 << 8, MAX_OCTAVES = 16 };

_Static_assert((SIZE + 1) * sizeof(uint16_t) == TC_NOISE_BYTES, "arena.h sizes the noise table's lease by TC_NOISE_BYTES");
#ifdef TC_ARENA_HOST
#define table ((uint16_t *)tc_arena_leased(TC_LEASE_NOISE))
#else
static uint16_t table[SIZE + 1];
#endif
static uint32_t seed_now;
static TC_STATE int built, octaves = 4;
static TC_STATE int64_t falloff = 32768;

void tc_noise_reset(void) { seed_now = 0; built = 0; octaves = 4; falloff = 32768; }

void tc_noise_seed(uint32_t seed) { seed_now = seed; built = 0; }

void tc_noise_detail(int o, int64_t f) {
    if (o > 0) octaves = o > MAX_OCTAVES ? MAX_OCTAVES : o;
    if (f > 0) falloff = f > (4 << 16) ? (4 << 16) : f;
}

static void build(void) {
    uint32_t z = seed_now;
    for (int i = 0; i <= SIZE; i++) { z = z * 1664525u + 1013904223u; table[i] = (uint16_t)(z >> 16); }
    built = 1;
}

/* A new lease needs a rebuild even when `built` is set. */
static int ready(void) {
#ifdef TC_ARENA_HOST
    const int fresh = tc_arena_leased(TC_LEASE_NOISE) == NULL;
    if (!tc_ondemand(TC_LEASE_NOISE)) return 0;
    if (fresh) built = 0;
#endif
    if (!built) build();
    return 1;
}

static int32_t smooth(uint32_t f) {
    uint32_t i = f >> 6, k = f & 63;
    return (int32_t)noise_cos_q16[i] + (int32_t)(((int64_t)noise_cos_q16[i + 1] - noise_cos_q16[i]) * (int64_t)k >> 6);
}

static int32_t lerp(int32_t a, int32_t b, int32_t t) { return a + (int32_t)(((int64_t)t * (b - a)) >> 16); }

static int32_t at(int64_t of) { return table[(uint64_t)of & SIZE]; }

int tc_noise_q16(int64_t x, int64_t y, int64_t z, uint32_t *out) {
    if (!ready()) return -1;
    int64_t r = 0, ampl = 32768;
    for (int o = 0; o < octaves; o++) {
        int64_t of = (x >> 16) + ((y >> 16) << 4) + ((z >> 16) << 8);
        int32_t rx = smooth((uint32_t)(x & 0xffff)), ry = smooth((uint32_t)(y & 0xffff));
        int32_t n1 = lerp(at(of), at(of + 1), rx), n2 = lerp(at(of + YWRAP), at(of + YWRAP + 1), rx);
        n1 = lerp(n1, n2, ry);
        of += ZWRAP;
        n2 = lerp(at(of), at(of + 1), rx);
        int32_t n3 = lerp(at(of + YWRAP), at(of + YWRAP + 1), rx);
        n2 = lerp(n2, n3, ry);
        n1 = lerp(n1, n2, smooth((uint32_t)(z & 0xffff)));
        r += (n1 * ampl) >> 16;
        ampl = (ampl * falloff) >> 16;
        x <<= 1; y <<= 1; z <<= 1;
    }
    *out = r < 0 ? 0 : r > 65536 ? 65536 : (uint32_t)r;
    return 0;
}
