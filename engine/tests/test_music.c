#include "boards.h"
#include "test.h"
#include "arena.h"

static int16_t pcm[1 << 16];

static uint32_t fnv(const int16_t *p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) { h ^= (uint16_t)p[i]; h *= 16777619u; h ^= (uint16_t)p[i] >> 8; h *= 16777619u; }
    return h;
}
static void render_block(int16_t *out, int n, int block) {
    while (n > 0) { int c = n < block ? n : block; tc_audio_render(out, c); out += c; n -= c; }
}
static int first_nonzero(const int16_t *p, int n) {
    for (int i = 0; i < n; i++) if (p[i]) return i;
    return -1;
}
static void mml(const char *s, int loop) { CHECK_EQ(tc_music_play(s, (int)strlen(s), loop), 0); }
static void err_is(const char *want) {
    uint8_t e[120];
    tc_music_error(e, sizeof e);
    if (strstr((const char *)e, want) == NULL) { test_failures++; printf("FAIL %s:%d: error \"%s\" lacks \"%s\"\n", __FILE__, __LINE__, e, want); }
}

static void test_timing(void) {
    tc_audio_reset();
    CHECK_EQ(tc_music_begin(120, 0), 0);
    CHECK_EQ(tc_music_note(0, 1000, 440, 3000, 255, 0), 0);
    CHECK_EQ(tc_music_note(1, 1000, 880, 3000, 255, 0), 0);
    CHECK_EQ(tc_music_go(), 0);
    render_block(pcm, 6000, 6000);
    int on = first_nonzero(pcm, 6000);
    CHECK(on >= 1000 && on <= 1002);
    uint32_t whole = fnv(pcm, 6000);
    int sizes[] = {1, 7, 441, 735, 4096};
    for (int k = 0; k < 5; k++) {
        tc_audio_reset();
        tc_music_begin(120, 0); tc_music_note(0, 1000, 440, 3000, 255, 0); tc_music_note(1, 1000, 880, 3000, 255, 0); tc_music_go();
        render_block(pcm, 6000, sizes[k]);
        CHECK_EQ(fnv(pcm, 6000), whole);
    }
    tc_audio_reset();
    tc_music_begin(120, 0); tc_music_note(0, 1001, 440, 3000, 255, 0); tc_music_note(1, 1001, 880, 3000, 255, 0); tc_music_go();
    render_block(pcm, 6000, 735);
    CHECK_EQ(first_nonzero(pcm, 6000), on + 1);
}

static void test_mml_lengths(void) {
    tc_audio_reset();
    mml("t120 l4 o4 c r c", 0);
    render_block(pcm, 40000, 1000);
    int a = first_nonzero(pcm, 40000);
    CHECK(a >= 0 && a < 3);
    int b = -1;
    for (int i = 11025 - 1000; i < 40000; i++) if (pcm[i] && i > 11025 + 10000) { b = i; break; }
    CHECK(b >= 2 * 11025 && b <= 2 * 11025 + 2);
    tc_audio_reset();
    CHECK_EQ(tc_music_playing(), 0);
    mml("t120 l4 o4 c", 0);
    CHECK_EQ(tc_music_playing(), 1);
    render_block(pcm, 11025 + 2000, 512);
    CHECK_EQ(tc_music_playing(), 0);
}

static void test_loop_tracks_controls(void) {
    tc_audio_reset();
    mml("t240 l8 o4 c e g r", 1);
    render_block(pcm, 44100, 997);
    CHECK_EQ(fnv(pcm, 22050), fnv(pcm + 22050, 22050));
    CHECK_EQ(tc_music_playing(), 1);
    tc_music_stop(0);
    CHECK_EQ(tc_music_playing(), 0);

    tc_audio_reset();
    tc_music_begin(120, 0);
    uint8_t tri[TC_SFX_BYTES] = {TC_WAVE_TRI, 200, 0, 0, 0, 0, 1, 0, 255, 0, 5, 0};
    CHECK_EQ(tc_music_inst(1, tri), 0);
    CHECK_EQ(tc_music_mml(0, "o4 l8 cdefgab>c", 15), 0);
    CHECK_EQ(tc_music_mml(1, "o2 l4 c g c g", 13), 0);
    CHECK_EQ(tc_music_go(), 0);
    render_block(pcm, 2000, 2000);
    int both = tc_audio_peak();
    tc_audio_reset();
    tc_music_begin(120, 0);
    tc_music_mml(0, "o4 l8 cdefgab>c", 15);
    tc_music_mml(1, "o2 l4 c g c g", 13);
    tc_music_go();
    tc_music_mute(1, 1);
    render_block(pcm, 2000, 2000);
    int one = tc_audio_peak();
    CHECK(both > one && one > 0);
    tc_music_vol(-1, 128);
    render_block(pcm, 2000, 2000);
    CHECK(tc_audio_peak() < one * 6 / 10 + 200);
    tc_music_stop(0);
    tc_audio_peak();

    tc_audio_reset();
    mml("t100 l4 o4 c c", 0);
    tc_music_tempo(200);
    render_block(pcm, 40000, 4096);
    int second = -1;
    for (int i = 6400; i < 40000; i++) if (pcm[i]) { second = i; break; }
    CHECK(second >= 6615 && second <= 6617);
}

static void test_registers_and_loop_point(void) {
    tc_audio_reset();
    tc_music_begin(120, 0);
    CHECK_EQ(tc_music_reg(0, 100, 440, 255, 0), 0);
    CHECK_EQ(tc_music_reg(0, 1100, 880, 100, 0), 0);
    CHECK_EQ(tc_music_reg(0, 2100, 0, 0, 0), 0);
    CHECK_EQ(tc_music_go(), 0);
    render_block(pcm, 4000, 4000);
    int on = first_nonzero(pcm, 4000);
    CHECK(on >= 100 && on <= 102);
    int last = 0;
    for (int i = 0; i < 4000; i++) if (pcm[i]) last = i;
    CHECK(last >= 2100 && last < 2100 + 480);
    int h1 = 0, h2 = 0;
    for (int i = 300; i < 1000; i++) h1 = pcm[i] > h1 ? pcm[i] : h1;
    for (int i = 1300; i < 2000; i++) h2 = pcm[i] > h2 ? pcm[i] : h2;
    CHECK(h1 > 0 && h2 > 0 && h2 * 10 < h1 * 5);

    uint32_t with = 0, without = 0;
    for (int k = 0; k < 2; k++) {
        tc_audio_reset();
        tc_music_begin(120, 0);
        tc_music_note(0, 0, 300, 6000, 255, 0);
        if (k) CHECK_EQ(tc_music_wave(0, 2000, TC_WAVE_TRI), 0);
        tc_music_go();
        render_block(pcm, 4000, 4000);
        int d = 0;
        if (k) { tc_audio_reset(); tc_music_begin(120, 0); tc_music_note(0, 0, 300, 6000, 255, 0); tc_music_go(); static int16_t ref[4000]; render_block(ref, 4000, 4000); while (d < 4000 && ref[d] == pcm[d]) d++; CHECK(d >= 2000 && d <= 2001); }
        if (k) with = fnv(pcm, 4000); else without = fnv(pcm, 4000);
    }
    CHECK(with != without);

    tc_audio_reset();
    tc_music_begin(120, 1);
    tc_music_note(0, 0, 440, 1500, 255, 0);
    tc_music_note(0, 5000, 660, 1500, 255, 0);
    CHECK_EQ(tc_music_loop_at(5000), 0);
    tc_music_go();
    render_block(pcm, 12000, 999);
    CHECK_EQ(first_nonzero(pcm + 2000, 2900), -1);
    int z1 = 0, z2 = 0, z3 = 0;                                  /* zero crossings in 1000 samples: 2 * f * 1000 / 22050 = 40 at 440 Hz, 60 at 660 Hz */
    for (int i = 5200; i < 6200; i++) z1 += (pcm[i - 1] < 0) != (pcm[i] < 0);
    for (int i = 8200; i < 9200; i++) z2 += (pcm[i - 1] < 0) != (pcm[i] < 0);
    for (int i = 200; i < 1200; i++) z3 += (pcm[i - 1] < 0) != (pcm[i] < 0);
    CHECK(z1 >= 57 && z1 <= 63);
    CHECK(z2 >= 57 && z2 <= 63);
    CHECK(z3 >= 37 && z3 <= 43);
    CHECK_EQ(tc_music_playing(), 1);
    tc_music_stop(0);
    tc_audio_reset();
}

static void test_voices_and_errors(void) {
    tc_audio_reset();
    int v = tc_tone(300, 500, TC_WAVE_SQ50, 200);
    render_block(pcm, 300, 300);
    CHECK(tc_audio_peak() > 1000);
    tc_voice_stop(v);
    render_block(pcm, 300, 300);
    CHECK_EQ(tc_audio_peak(), 0);

    uint8_t w[16] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0};
    tc_wave_table(1, w);
    tc_tone(200, 100, TC_WAVE_TAB1, 255);
    render_block(pcm, 2000, 2000);
    int pos = 0, neg = 0;
    for (int i = 400; i < 2000; i++) { pos += pcm[i] > 500; neg += pcm[i] < -500; }
    CHECK(pos > 400 && neg > 400);

    tc_audio_reset();
    CHECK_EQ(tc_music_mml(0, "c", 1), -1);
    err_is("music_begin");
    tc_music_begin(120, 0);
    CHECK_EQ(tc_music_note(40, 0, 440, 100, 255, 0), -1);
    err_is("track");
    CHECK_EQ(tc_music_note(0, -5, 440, 100, 255, 0), -1);
    err_is("negative");
    tc_audio_reset();
    for (int k = 0; k < 2; k++) {
        CHECK_EQ(tb_select(k ? TB_SMALL : TB_LS027B7DH01), 0);
        const uint32_t budget = tc_lua_mem_cap;
        CHECK_EQ(tc_music_begin(120, 0), 0);
        int r = 0, n = 0;
        for (; n < 400000 && !r; n++) r = tc_music_note(0, n * 10, 440, 5, 255, 0);
        CHECK_EQ(r, -1);
        err_is("out of memory for music events");
        CHECK_EQ(n - 1, (int)(budget / 24));
        CHECK(tc_arena_leased_bytes() <= budget && tc_arena_leased_bytes() > budget - 24);
        tc_music_stop(0);
        CHECK_EQ(tc_music_play("t200 o4 l8 cdefg", 16, 0), 0);
        CHECK_EQ(tc_arena_leased_bytes(), 10 * 12);
        render_block(pcm, 2000, 2000);
        int loud = 0;
        for (int i = 0; i < 2000; i++) loud += pcm[i] > 1000 || pcm[i] < -1000;
        CHECK(loud > 100);
        tc_audio_reset();
        CHECK_EQ(tc_arena_leased_bytes(), 0);
    }
    CHECK_EQ(tb_select(0), 0);
}

static void test_song_memory(void) {
    tc_audio_reset();
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    CHECK_EQ(tc_music_begin(120, 0), 0);
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    for (int i = 0; i < 1000; i++) CHECK_EQ(tc_music_note(i % 3, i * 50, 300 + i, 40, 200, 0), 0);
    CHECK(tc_arena_leased_bytes() >= 2000 * 12 && tc_arena_leased_bytes() <= 2 * 2000 * 12);
    CHECK_EQ(tc_music_go(), 0);
    CHECK_EQ(tc_arena_leased_bytes(), 2000 * 12);
    CHECK_EQ(tc_music_playing(), 1);
    tc_music_stop(0);
    CHECK_EQ(tc_arena_leased_bytes(), 2000 * 12);
    tc_arena_release();
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    const uint32_t cap = tc_lua_mem_cap;
    tc_lua_mem_cap = 2 * 12 * 100 + 8;
    CHECK_EQ(tc_music_begin(120, 0), 0);
    int i = 0;
    while (i < 200 && tc_music_note(0, i * 100, 440, 50, 255, 0) == 0) i++;
    CHECK_EQ(i, 100);
    err_is("out of memory for music events");
    CHECK_EQ(tc_music_go(), 0);
    CHECK_EQ(tc_arena_leased_bytes(), 2 * 12 * 100);
    render_block(pcm, 30000, 1000);
    int on = 0;
    for (int k = 0; k < 30000; k++) on += pcm[k] != 0;
    CHECK(on > 4000);
    tc_lua_mem_cap = cap;
    tc_audio_reset();
    CHECK_EQ(tc_arena_leased_bytes(), 0);
}

void test_music(void) {
    test_timing();
    test_mml_lengths();
    test_loop_tracks_controls();
    test_registers_and_loop_point();
    test_voices_and_errors();
    test_song_memory();
}
