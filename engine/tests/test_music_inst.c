#include "boards.h"
#include "test.h"
#include "arena.h"

static int16_t out[1 << 17];
static int latency_ms;
int tc_host_audio_latency_ms(void) { return latency_ms; }

static uint32_t fnv(const int16_t *p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) { h ^= (uint16_t)p[i]; h *= 16777619u; h ^= (uint16_t)p[i] >> 8; h *= 16777619u; }
    return h;
}
static void play_block(int n, int block) {
    int16_t *o = out;
    while (n > 0) { int c = n < block ? n : block; tc_audio_render(o, c); o += c; n -= c; }
}
static void inst_block(uint8_t b[TC_SFX_BYTES], int wave, int vol) {
    memset(b, 0, TC_SFX_BYTES);
    b[0] = (uint8_t)wave; b[1] = (uint8_t)vol; b[6] = 1; b[8] = 255; b[10] = 5;
}
static void set_inst(int slot, int wave, int vol) { uint8_t b[TC_SFX_BYTES]; inst_block(b, wave, vol); CHECK_EQ(tc_music_inst(slot, b), 0); }
static void rec(uint8_t *r, int dt, int trk, int op, int vol, int inst, int aux, int hz) {
    r[0] = (uint8_t)dt; r[1] = (uint8_t)(dt >> 8); r[2] = (uint8_t)(trk | op << 4); r[3] = (uint8_t)vol; r[4] = (uint8_t)inst; r[5] = (uint8_t)aux;
    r[6] = (uint8_t)(hz * 4); r[7] = (uint8_t)(hz * 4 >> 8);
}
static void err_is(const char *want) {
    uint8_t e[120];
    tc_music_error(e, sizeof e);
    if (strstr((const char *)e, want) == NULL) { test_failures++; printf("FAIL %s:%d: error \"%s\" lacks \"%s\"\n", __FILE__, __LINE__, e, want); }
}

static void two_slots(void) { set_inst(19, TC_WAVE_SAW, 200); set_inst(29, TC_WAVE_TRI, 120); }
static uint32_t one_note(int inst, int at, int from, int to) {
    tc_audio_reset();
    tc_music_begin(120, 0);
    two_slots();
    CHECK_EQ(tc_music_note(0, at, 440, 3000, 255, inst), 0);
    CHECK_EQ(tc_music_go(), 0);
    play_block(to, 735);
    return fnv(out + from, to - from);
}

static void test_note_instrument(void) {
    CHECK_EQ(one_note(0, 0, 0, 4000), one_note(1, 0, 0, 4000));
    CHECK(one_note(20, 0, 0, 4000) != one_note(0, 0, 0, 4000));
    CHECK(one_note(20, 0, 0, 4000) != one_note(30, 0, 0, 4000));
    uint32_t first = one_note(20, 0, 0, 4000), second = one_note(30, 5000, 5000, 9000);
    tc_audio_reset();
    tc_music_begin(120, 0);
    two_slots();
    CHECK_EQ(tc_music_note(0, 0, 440, 3000, 255, 20), 0);
    CHECK_EQ(tc_music_note(0, 5000, 440, 3000, 255, 30), 0);
    CHECK_EQ(tc_music_go(), 0);
    play_block(9000, 735);
    CHECK_EQ(fnv(out, 4000), first);
    CHECK_EQ(fnv(out + 5000, 4000), second);
}

static void test_reg_instrument(void) {
    static int16_t whole[6000];
    tc_audio_reset();
    tc_music_begin(120, 0);
    set_inst(19, TC_WAVE_SAW, 200);
    CHECK_EQ(tc_music_reg(0, 100, 440, 255, 0), 0);
    CHECK_EQ(tc_music_reg(0, 2100, 440, 255, 20), 0);
    CHECK_EQ(tc_music_reg(0, 5000, 0, 0, 0), 0);
    CHECK_EQ(tc_music_go(), 0);
    play_block(6000, 6000);
    memcpy(whole, out, sizeof whole);
    tc_audio_reset();
    tc_music_begin(120, 0);
    set_inst(19, TC_WAVE_SAW, 200);
    CHECK_EQ(tc_music_reg(0, 2100, 440, 255, 20), 0);
    CHECK_EQ(tc_music_reg(0, 5000, 0, 0, 0), 0);
    CHECK_EQ(tc_music_go(), 0);
    play_block(6000, 6000);
    CHECK_EQ(fnv(whole + 2100, 2800), fnv(out + 2100, 2800));
    tc_audio_reset();
    tc_music_begin(120, 0);
    CHECK_EQ(tc_music_reg(0, 100, 440, 255, 1), 0);
    CHECK_EQ(tc_music_reg(0, 2100, 880, 255, 0), 0);
    CHECK_EQ(tc_music_go(), 0);
    play_block(4000, 4000);
    int quiet = 0;
    for (int i = 2090; i < 2110; i++) quiet += out[i] == 0;
    CHECK(quiet < 20);
}

static void test_slot_limits(void) {
    uint8_t b[TC_SFX_BYTES];
    inst_block(b, TC_WAVE_SQ50, 70);
    tc_audio_reset();
    tc_music_begin(120, 0);
    CHECK_EQ(TC_MUSIC_INST, 255);
    CHECK_EQ(tc_music_inst(254, b), 0);
    CHECK_EQ(tc_music_inst(255, b), -1);
    err_is("1..255");
    CHECK_EQ(tc_music_inst(-1, b), -1);
    CHECK_EQ(tc_music_note(0, 0, 440, 100, 255, 256), -1);
    err_is("instrument");
    CHECK_EQ(tc_music_reg(0, 0, 440, 255, -1), -1);
    CHECK_EQ(tc_music_note(0, 0, 440, 100, 255, 255), 0);
    tc_music_stop(0);
}

static uint32_t events_song(int n, int block) {
    tc_audio_reset();
    tc_music_begin(120, 0);
    set_inst(19, TC_WAVE_SAW, 200);
    CHECK_EQ(tc_music_note(0, 1000, 440, 3000, 255, 20), 0);
    CHECK_EQ(tc_music_note(1, 2000, 330, 1500, 128, 0), 0);
    CHECK_EQ(tc_music_go(), 0);
    play_block(n, block);
    return fnv(out, n);
}
static uint32_t stream_song(int n, int block, int extra_rests) {
    static uint8_t r[8 * 8];
    int k = 0, dt = 1000;
    for (int i = 0; i < extra_rests; i++) rec(r + 8 * k++, 0, 0, 7, 0, 0, 0, 0);
    rec(r + 8 * k++, dt, 0, 0, 255, 20, 0, 440);
    rec(r + 8 * k++, 1000, 1, 0, 128, 0, 0, 330);
    rec(r + 8 * k++, 1500, 1, 1, 0, 0, 0, 0);
    rec(r + 8 * k++, 500, 0, 1, 0, 0, 0, 0);
    tc_audio_reset();
    tc_music_begin(120, 0);
    set_inst(19, TC_WAVE_SAW, 200);
    CHECK_EQ(tc_music_stream(r, 8 * k), 0);
    CHECK_EQ(tc_music_go(), 0);
    play_block(n, block);
    return fnv(out, n);
}

static void test_stream(void) {
    uint32_t ev = events_song(8000, 735);
    CHECK_EQ(stream_song(8000, 735, 0), ev);
    CHECK_EQ(stream_song(8000, 1, 0), ev);
    CHECK_EQ(stream_song(8000, 4096, 0), ev);
    CHECK_EQ(stream_song(8000, 735, 3), ev);
    int lo, hi;
    CHECK_EQ(tc_music_tracks(), 2);
    CHECK_EQ(tc_music_track_range(0, &lo, &hi), 1);
    CHECK_EQ(lo, 440);
    CHECK_EQ(tc_music_length_ms(), 4000 * 1000 / TC_SAMPLE_RATE);
    tc_audio_reset();
    tc_music_begin(120, 0);
    static uint8_t r[8];
    rec(r, 3000, 2, 0, 255, 0, 0, 220);
    CHECK_EQ(tc_music_note(0, 0, 440, 1500, 255, 0), 0);
    CHECK_EQ(tc_music_stream(r, 8), 0);
    CHECK_EQ(tc_music_go(), 0);
    play_block(4000, 735);
    CHECK_EQ(tc_music_tracks(), 3);
    CHECK(tc_music_pos() >= 0);
    tc_music_stop(0);
}

static void test_stream_loop_and_size(void) {
    static uint8_t big[8 * 20000];
    for (int i = 0; i < 20000; i++) rec(big + 8 * i, i ? 2 : 100, 0, 2, 255, 0, 0, 200 + i % 300);
    tc_audio_reset();
    tc_music_begin(120, 1);
    CHECK_EQ(tc_music_stream(big, sizeof big), 0);
    CHECK_EQ(tc_music_go(), 0);
    CHECK_EQ(tc_arena_leased_bytes(), sizeof big);
    int len = 100 + 2 * 19999;
    play_block(len + 1000, 735);
    CHECK_EQ(tc_music_playing(), 1);
    CHECK(tc_music_pos() < 1000);
    tc_music_stop(0);
}

static void test_stream_is_a_copy(void) {
    static uint8_t r[8 * 200];
    for (int i = 0; i < 200; i++) rec(r + 8 * i, 40, i & 3, 2, 255, 1 + i % 5, 0, 200 + i);
    uint32_t h[2];
    for (int k = 0; k < 2; k++) {
        tc_audio_reset();
        tc_music_begin(120, 1);
        CHECK_EQ(tc_music_stream(r, sizeof r), 0);
        CHECK_EQ(tc_music_go(), 0);
        if (k) memset(r, 0xFF, sizeof r);
        play_block(20000, 735);
        h[k] = fnv(out, 20000);
    }
    CHECK_EQ(h[1], h[0]);
    tc_music_begin(120, 0);
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    const uint32_t cap = tc_lua_mem_cap;
    tc_lua_mem_cap = (uint32_t)sizeof r - 1;
    memset(r, 0, sizeof r);
    CHECK_EQ(tc_music_stream(r, sizeof r), -1);
    err_is("out of memory for the music stream");
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    tc_lua_mem_cap++;
    CHECK_EQ(tc_music_stream(r, sizeof r), 0);
    tc_lua_mem_cap = cap;
    tc_audio_reset();
    CHECK_EQ(tc_arena_leased_bytes(), 0);
}

static void test_stream_errors(void) {
    uint8_t r[16];
    rec(r, 10, 0, 0, 255, 0, 0, 440); rec(r + 8, 10, 0, 1, 0, 0, 0, 0);
    tc_audio_reset();
    CHECK_EQ(tc_music_stream(r, 16), -1);
    err_is("music_begin");
    tc_music_begin(120, 0);
    CHECK_EQ(tc_music_stream(r, 15), -1);
    err_is("8 bytes");
    rec(r + 8, 10, 0, 5, 0, 0, 0, 0);
    CHECK_EQ(tc_music_stream(r, 16), -1);
    err_is("record 2 has op 5");
    rec(r + 8, 10, 0, 3, 0, 0, 11, 0);
    CHECK_EQ(tc_music_stream(r, 16), -1);
    err_is("record 2 has a wave");
    rec(r + 8, 10, 0, 1, 0, 0, 0, 0);
    CHECK_EQ(tc_music_stream(r, 16), 0);
    CHECK_EQ(tc_music_stream(r, 16), -1);
    err_is("already has a stream");
    tc_music_stop(0);
}

static int ms_of(int samples) { return (int)((int64_t)samples * 1000 / TC_SAMPLE_RATE); }
static void test_heard_position(void) {
    tc_audio_reset();
    tc_music_begin(120, 1);
    CHECK_EQ(tc_music_note(0, 0, 440, 7000, 255, 0), 0);
    CHECK_EQ(tc_music_note(0, 7900, 440, 100, 255, 0), 0);
    CHECK_EQ(tc_music_loop_at(5000), 0);
    CHECK_EQ(tc_music_go(), 0);
    int len = tc_music_length_ms() * TC_SAMPLE_RATE / 1000;
    latency_ms = 0;
    play_block(3000, 750);
    CHECK_EQ(tc_music_pos(), ms_of(3000));
    latency_ms = 20;
    CHECK_EQ(tc_music_pos(), ms_of(3000) - 20);
    latency_ms = 500;
    CHECK_EQ(tc_music_pos(), 0);
    play_block(len - 3000 + 1000, 750);
    latency_ms = 0;
    CHECK(tc_music_pos() >= ms_of(6000) - 1 && tc_music_pos() <= ms_of(6000) + 1);
    latency_ms = 10;
    CHECK(tc_music_pos() >= ms_of(6000) - 11 && tc_music_pos() <= ms_of(6000) - 9);
    latency_ms = 100;
    int want = ms_of(6000 - 2205 + (len - 5000));
    CHECK(tc_music_pos() >= want - 1 && tc_music_pos() <= want + 1);
    latency_ms = 0;
    tc_music_stop(0);
}

static int peak_of(const int16_t *p, int n) { int m = 0; for (int i = 0; i < n; i++) { int a = p[i] < 0 ? -p[i] : p[i]; if (a > m) m = a; } return m; }
static void long_song(void) {
    tc_audio_reset();
    tc_music_begin(120, 1);
    CHECK_EQ(tc_music_note(0, 0, 440, 40000, 255, 0), 0);
    CHECK_EQ(tc_music_note(1, 5000, 660, 40000, 255, 0), 0);
    CHECK_EQ(tc_music_go(), 0);
}
static void test_pause(void) {
    enum { A = 3000, P = 7000, B = 5000 };
    static int16_t ref[A + B];
    long_song();
    play_block(A + B, 750);
    memcpy(ref, out, sizeof ref);
    long_song();
    latency_ms = 20;
    play_block(A, 750);
    int heard = tc_music_pos();
    CHECK(heard > 0);
    CHECK_EQ(tc_music_pause(1), 1);
    CHECK_EQ(tc_music_playing(), 1);
    play_block(P, 750);
    CHECK_EQ(peak_of(out, P), 0);
    CHECK_EQ(tc_music_pos(), heard);
    tc_tone(300, 100, TC_WAVE_SQ50, 200);
    play_block(500, 250);
    CHECK(peak_of(out, 500) > 1000);
    tc_voice_stop(0); tc_voice_stop(1); tc_voice_stop(2); tc_voice_stop(3);
    CHECK_EQ(tc_music_pause(0), 0);
    CHECK_EQ(tc_music_pos(), heard);
    play_block(B, 750);
    CHECK_EQ(fnv(out, B), fnv(ref + A, B));
    CHECK_EQ(tc_music_pos(), heard + ms_of(B));
    CHECK_EQ(tc_music_pause(1), 1);
    long_song();
    play_block(1000, 250);
    CHECK(peak_of(out, 1000) > 1000);
    CHECK_EQ(tc_music_pause(1), 1);
    tc_music_stop(0);
    CHECK_EQ(tc_music_pause(1), 0);
    long_song();
    play_block(1000, 250);
    CHECK(peak_of(out, 1000) > 1000);
    latency_ms = 0;
    tc_music_stop(0);
}

void test_music_inst(void) {
    test_pause();
    test_heard_position();
    test_note_instrument();
    test_reg_instrument();
    test_slot_limits();
    test_stream();
    test_stream_loop_and_size();
    test_stream_is_a_copy();
    test_stream_errors();
}
