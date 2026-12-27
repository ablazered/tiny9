#include "boards.h"
#include "test.h"

static void put(int16_t *s, int n, int *start, int step) {
    uint8_t b[2 * TC_PCM_RING];
    for (int i = 0; i < n; i++) { int16_t v = (int16_t)(*start + i * step); b[2 * i] = (uint8_t)v; b[2 * i + 1] = (uint8_t)((uint16_t)v >> 8); s[i] = v; }
    CHECK_EQ(tc_pcm_push(b, 2 * n), n);
}

void test_pcm(void) {
    int16_t want[TC_PCM_RING], got[TC_PCM_RING * 2];
    int start = -300;
    tc_audio_reset();
    CHECK_EQ(tc_pcm_free(), TC_PCM_RING);
    put(want, 100, &start, 7);
    CHECK_EQ(tc_pcm_free(), TC_PCM_RING - 100);
    tc_audio_render(got, 100);
    CHECK(memcmp(got, want, 100 * sizeof *got) == 0);
    CHECK_EQ(tc_pcm_free(), TC_PCM_RING);

    put(want, 50, &start, -3);
    memset(got, 0x55, sizeof got);
    tc_audio_render(got, 80);
    CHECK(memcmp(got, want, 50 * sizeof *got) == 0);
    for (int i = 50; i < 80; i++) CHECK_EQ(got[i], 0);

    uint8_t big[2 * (TC_PCM_RING + 10) + 1] = {0};
    CHECK_EQ(tc_pcm_push(big, (int)sizeof big), TC_PCM_RING);
    CHECK_EQ(tc_pcm_free(), 0);
    CHECK_EQ(tc_pcm_push(big, 2), 0);
    tc_audio_render(got, 300);
    CHECK_EQ(tc_pcm_free(), 300);
    CHECK_EQ(tc_pcm_push(big, 3), 1);
    start = 1000;
    tc_audio_reset();
    for (int round = 0; round < 7; round++) {
        int n = 200 + round * 37;
        put(want, n, &start, 5);
        start += n * 5;
        tc_audio_render(got, n);
        CHECK(memcmp(got, want, (size_t)n * sizeof *got) == 0);
    }

    tc_audio_reset();
    int16_t solo[64], mixed[64];
    tc_tone(440, 200, TC_WAVE_SQ50, 255);
    tc_audio_render(solo, 64);
    tc_audio_reset();
    tc_tone(440, 200, TC_WAVE_SQ50, 255);
    start = 100; put(want, 64, &start, 0);
    tc_audio_render(mixed, 64);
    for (int i = 0; i < 64; i++) { int v = solo[i] + 100; CHECK_EQ(mixed[i], v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
    tc_audio_reset();
    start = 32767; put(want, 8, &start, 0);
    tc_audio_render(got, 8);
    CHECK_EQ(got[7], 32767);

    tc_audio_reset();
    CHECK_EQ(tc_pcm_square(1102, 10, 100, 50), 220);
    tc_audio_render(got, 221);
    {
        int ones = 0, flips = 0;
        for (int i = 0; i < 220; i++) { CHECK(got[i] == 12800 || got[i] == -12800); ones += got[i] > 0; if (i && (got[i] > 0) != (got[i - 1] > 0)) flips++; }
        CHECK(ones > 100 && ones < 120 && flips >= 20 && flips <= 23);
    }
    tc_audio_reset();
    CHECK_EQ(tc_pcm_square(1000, 1, 64, 50), 22);
    CHECK_EQ(tc_pcm_square(1000, 1, 64, 50), 22);
    tc_audio_render(got, 44);
    tc_audio_reset();
    int16_t one[44];
    CHECK_EQ(tc_pcm_square(1000, 2, 64, 50), 44);
    tc_audio_render(one, 44);
    CHECK(memcmp(got, one, sizeof one) == 0);
    tc_audio_reset();
    CHECK_EQ(tc_pcm_square(0, 100, 64, 50), TC_PCM_RING);
    CHECK_EQ(tc_pcm_square(440, 1, 64, 50), 0);
    tc_audio_render(got, 100);
    for (int i = 0; i < 100; i++) CHECK_EQ(got[i], 0);
    tc_audio_reset();
    CHECK_EQ(tc_pcm_square(440, 0, 64, 50), 0);
    CHECK_EQ(tc_pcm_square(440, -5, 64, 50), 0);
    CHECK_EQ(tc_pcm_free(), TC_PCM_RING);
    int16_t drained[TC_PCM_RING];
    CHECK_EQ(tc_pcm_square(300, 5, 64, 25), 110);
    CHECK_EQ(tc_pcm_drain(drained, TC_PCM_RING), 110);
    CHECK_EQ(tc_pcm_drain(drained, TC_PCM_RING), 0);
    CHECK_EQ(drained[0], 8192);
    CHECK_EQ(tc_pcm_free(), TC_PCM_RING);

    put(want, 10, &start, 0);
    tc_audio_reset();
    CHECK_EQ(tc_pcm_free(), TC_PCM_RING);
    tc_audio_render(got, 4);
    CHECK_EQ(got[0], 0);
}
