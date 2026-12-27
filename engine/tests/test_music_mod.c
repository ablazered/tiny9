#include <stdlib.h>
#include "test.h"
#include "arena.h"

static int16_t pcm[1 << 16];

static int make_mod(uint8_t *m, const int (*notes)[3], int n_notes) {
    memset(m, 0, 1084 + 1024 + 64);
    memcpy(m, "test module", 11);
    uint8_t *s1 = m + 20;
    s1[22] = 0; s1[23] = 32;
    s1[25] = 64;
    s1[26] = 0; s1[27] = 0; s1[28] = 0; s1[29] = 32;
    m[950] = 1;
    memcpy(m + 1080, "M.K.", 4);
    for (int i = 0; i < n_notes; i++) {
        uint8_t *c = m + 1084 + (notes[i][0] * 4 + notes[i][1]) * 4;
        int per = notes[i][2];
        c[0] = (uint8_t)(per >> 8); c[1] = (uint8_t)per; c[2] = 0x10; c[3] = 0;
    }
    uint8_t *d = m + 1084 + 1024;
    for (int i = 0; i < 64; i++) d[i] = (uint8_t)(i < 32 ? 100 : 156);
    return 1084 + 1024 + 64;
}
static int crossings(int a, int b) { int n = 0; for (int i = a + 1; i < b; i++) n += (pcm[i - 1] < 0) != (pcm[i] < 0); return n; }
static double hz(int a, int b) { return crossings(a, b) / 2.0 * TC_SAMPLE_RATE / (b - a); }
static void err_has(const char *want) {
    uint8_t e[120];
    tc_music_error(e, sizeof e);
    if (strstr((const char *)e, want) == NULL) { test_failures++; printf("FAIL %s:%d: error \"%s\" lacks \"%s\"\n", __FILE__, __LINE__, e, want); }
}


/* Overrides the weak audio lock of core/audio.c. With `gap` set, the first unlock renders a block, as the output task does. */
static int locks, depth, gap, gap_peak = -1, gap_playing = -1;
void tc_host_audio_lock(void) { locks++; depth++; }
void tc_host_audio_unlock(void) {
    depth--;
    if (gap && locks == 1) {
        static int16_t out[512];
        tc_audio_peak();
        tc_audio_render(out, 512);
        gap_peak = tc_audio_peak();
        gap_playing = tc_music_playing();
    }
}

static void test_module_start_lock(void) {
    static uint8_t mod[1084 + 1024 + 64];
    static int16_t ref[6000];
    const int notes[][3] = { {0, 0, 428}, {2, 0, 214} };
    int len = make_mod(mod, notes, 2);
    tc_audio_reset();
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    tc_audio_render(ref, 6000);
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    tc_audio_render(pcm, 3000);
    locks = 0; gap = 1;
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    gap = 0;
    CHECK_EQ(locks, 2);
    CHECK_EQ(depth, 0);
    CHECK_EQ(gap_playing, 0);
    CHECK_EQ(gap_peak, 0);
    tc_audio_render(pcm, 6000);
    CHECK_EQ(memcmp(pcm, ref, 6000 * sizeof(int16_t)), 0);
    locks = 0;
    CHECK_EQ(tc_music_play((const char *)mod, len, 1), 0);
    CHECK_EQ(locks, 2);
    CHECK_EQ(depth, 0);
    tc_music_stop(0);
    tc_audio_reset();
}

static void test_song_start_lock(void) {
    static const char mml[] = "t140 l8 o4 cdefgab>c<bagfedc r4 o5 c e g e c4 r4";
    static int16_t ref[8000];
    tc_audio_reset();
    CHECK_EQ(tc_music_play(mml, (int)strlen(mml), 1), 0);
    tc_audio_render(ref, 8000);
    CHECK_EQ(tc_music_play(mml, (int)strlen(mml), 1), 0);
    tc_audio_render(pcm, 3000);
    locks = 0; gap = 1;
    CHECK_EQ(tc_music_play(mml, (int)strlen(mml), 1), 0);
    gap = 0;
    CHECK_EQ(locks, 2);
    CHECK_EQ(depth, 0);
    CHECK_EQ(gap_playing, 0);
    CHECK_EQ(gap_peak, 0);
    tc_audio_render(pcm, 8000);
    CHECK_EQ(memcmp(pcm, ref, 8000 * sizeof(int16_t)), 0);
    locks = 0;
    CHECK_EQ(tc_music_play("o4 c d e x!", 11, 0) < 0 || tc_music_playing(), 1);
    CHECK_EQ(depth, 0);
    tc_music_stop(0);
    tc_audio_reset();
}

static void test_module_pause(void) {
    static uint8_t mod[1084 + 1024 + 64];
    static int16_t ref[12000];
    const int notes[][3] = { {0, 0, 428}, {2, 0, 214} };
    int len = make_mod(mod, notes, 2);
    tc_audio_reset();
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    tc_audio_render(ref, 12000);
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    tc_audio_render(pcm, 4000);
    int heard = tc_music_pos();
    CHECK(tc_audio_peak() > 1000);
    CHECK_EQ(tc_music_pause(1), 1);
    CHECK_EQ(tc_music_playing(), 1);
    tc_audio_render(pcm, 9000);
    CHECK_EQ(tc_audio_peak(), 0);
    CHECK_EQ(tc_music_pos(), heard);
    CHECK_EQ(tc_music_pause(0), 0);
    tc_audio_render(pcm, 8000);
    CHECK_EQ(memcmp(pcm, ref + 4000, 8000 * sizeof(int16_t)), 0);
    CHECK(tc_music_pos() > heard);
    CHECK_EQ(tc_music_pause(1), 1);
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    tc_audio_render(pcm, 2000);
    CHECK(tc_audio_peak() > 1000);
    tc_music_stop(0);
    tc_audio_reset();
}

static void test_module_memory(const uint8_t *mod, int len) {
    tc_audio_reset();
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    const uint32_t held = tc_arena_leased_bytes();
    CHECK(held > (uint32_t)len && held < 65536);
    CHECK_EQ(tc_music_peak() >= held, 1);
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    CHECK_EQ(tc_arena_leased_bytes(), held);
    static int16_t ref[4000];
    tc_audio_render(ref, 4000);
    const uint32_t cap = tc_lua_mem_cap;
    tc_lua_mem_cap = held - 64;
    CHECK_EQ(tc_music_module(mod, len, 1), -1);
    err_has("out of memory");
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    CHECK_EQ(tc_music_playing(), 0);
    tc_lua_mem_cap = cap;
    CHECK_EQ(tc_music_module(mod, len, 1), 0);
    tc_audio_render(pcm, 4000);
    CHECK_EQ(memcmp(pcm, ref, sizeof ref), 0);
    tc_arena_release();
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    CHECK_EQ(tc_music_playing(), 0);
}

void test_music_mod(void) {
    test_module_pause();
    test_module_start_lock();
    test_song_start_lock();
    static uint8_t mod[1084 + 1024 + 64];
    const int notes[][3] = { {0, 0, 428}, {2, 0, 214} };
    int len = make_mod(mod, notes, 2);
    tc_audio_reset();
    CHECK_EQ(tc_music_module(mod, len, 0), 0);
    CHECK_EQ(tc_music_playing(), 1);
    tc_audio_render(pcm, 20000);
    double f0 = hz(400, 2500);
    CHECK(f0 > 120 && f0 < 140);
    int row2 = 2 * 2646;                                                    /* speed 6, tempo 125: a row is 6 * 441 = 2646 samples */
    double f2 = hz(row2 + 600, row2 + 2500);
    CHECK(f2 > 245 && f2 < 275);
    CHECK(tc_audio_peak() > 1000);
    static uint8_t two[1084 + 1024 + 64];
    const int both[][3] = { {0, 0, 428}, {0, 1, 428} };
    int len2 = make_mod(two, both, 2);
    int peaks[2];
    for (int mute = 0; mute < 2; mute++) {
        tc_audio_reset();
        CHECK_EQ(tc_music_module(two, len2, 0), 0);
        tc_music_mute(1, mute);
        tc_audio_render(pcm, 3000);
        peaks[mute] = tc_audio_peak();
    }
    CHECK(peaks[1] > 500 && peaks[1] * 10 < peaks[0] * 6);
    CHECK_EQ(tc_music_module(two, len2, 0), 0);
    tc_audio_render(pcm, 3000);
    int loud = tc_audio_peak();
    tc_music_vol(-1, 128);
    tc_audio_render(pcm, 3000);
    int soft = tc_audio_peak();
    CHECK(soft * 10 < loud * 6 && soft > 0);
    tc_music_stop(50);
    tc_audio_render(pcm, 600);
    CHECK_EQ(tc_music_playing(), 1);
    tc_audio_render(pcm, 600);
    CHECK_EQ(tc_music_playing(), 0);
    tc_music_stop(0);
    CHECK_EQ(tc_music_playing(), 0);

    CHECK_EQ(tc_music_module(mod, len, 0), 0);                              /* 64 rows * 6 ticks * 441 samples = 169344 */
    for (int left = 169343; left > 0; left -= 20000) tc_audio_render(pcm, left < 20000 ? left : 20000);
    CHECK_EQ(tc_music_playing(), 1);
    tc_audio_render(pcm, 1);
    CHECK_EQ(tc_music_playing(), 0);

    CHECK_EQ(tc_music_module((const uint8_t *)"not a module at all, just a sentence of text", 45, 0), -1);
    err_has("module");
    CHECK_EQ(tc_music_play((const char *)mod, len, 1), 0);
    CHECK_EQ(tc_music_playing(), 1);
    tc_music_stop(0);
    CHECK_EQ(tc_music_module(mod, 700, 0), -1);
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    tc_audio_reset();
    test_module_memory(mod, len);
}
