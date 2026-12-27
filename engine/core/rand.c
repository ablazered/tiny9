/* PCG32 (XSH-RR 64/32) random number generator, O'Neill reference algorithm. */
#include "tc.h"

static TC_STATE tc_pcg g = { 0x853c49e6748fea9bULL, 0xda3e39cb94b95bdbULL };

__attribute__((weak)) uint64_t tc_host_entropy(void) { return 0; }

uint32_t tc_pcg_next(tc_pcg *p) {
    uint64_t old = p->state;
    p->state = old * 6364136223846793005ULL + p->inc;
    uint32_t xs = (uint32_t)(((old >> 18u) ^ old) >> 27u);
    uint32_t rot = (uint32_t)(old >> 59u);
    return (xs >> rot) | (xs << ((32u - rot) & 31u));
}

void tc_pcg_seed(tc_pcg *p, uint64_t seed, uint64_t seq) {
    p->state = 0u;
    p->inc = (seq << 1u) | 1u;
    tc_pcg_next(p);
    p->state += seed;
    tc_pcg_next(p);
}

uint32_t tc_rand(void) { return tc_pcg_next(&g); }
void tc_srand_seq(uint64_t seed, uint64_t seq) { tc_pcg_seed(&g, seed, seq); }

void tc_rand_state(tc_pcg *out) { *out = g; }
void tc_rand_restore(const tc_pcg *in) { g = *in; }

void tc_srand(uint64_t seed) { tc_srand_seq(seed, 54u); }

/* The unbiased bounded value uses the rejection method from the PCG paper. */
uint32_t tc_rnd(uint32_t n) {
    if (n == 0) return 0;
    uint32_t threshold = (uint32_t)(-n) % n;
    for (;;) {
        uint32_t r = tc_rand();
        if (r >= threshold) return r % n;
    }
}
