#ifndef MODEM_TEST_H
#define MODEM_TEST_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

extern int modem_failures;
#define CHECK(c) do { if (!(c)) { modem_failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_EQ(a, b) do { long long a_ = (long long)(a), b_ = (long long)(b); if (a_ != b_) { modem_failures++; \
    printf("FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, a_, b_); } } while (0)

/* xorshift64*, separate from the engine PRNG because the modem code reseeds the engine PRNG. */
static inline uint32_t trnd(void) {
    static uint64_t s = 0x9E3779B97F4A7C15ull;
    s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
    return (uint32_t)((s * 0x2545F4914F6CDD1Dull) >> 32);
}
static inline uint32_t trnd_n(uint32_t n) { return trnd() % n; }

void test_modem_fec(void);
void test_modem_rlnc(void);
void test_modem_pkt(void);
void test_modem_e2e(void);
#endif
