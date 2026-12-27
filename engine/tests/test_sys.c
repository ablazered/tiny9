#include "test.h"
#include "tc_state.h"

static uint8_t host_store[TC_SAVE_SIZE];
static int store_calls;
void tc_host_save_load(uint8_t *buf, int len) { memcpy(buf, host_store, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { memcpy(host_store, buf, (size_t)len); store_calls++; }

static uint64_t host_entropy = 0x5EED;
uint64_t tc_host_entropy(void) { return host_entropy; }

static int updates, draws, last_p, last_h, last_r, init_calls;
static void p_init(void) { init_calls++; }
static void p_update(void) {
    updates++;
    last_p = tc_btnp(TC_BTN_A); last_h = tc_btn(TC_BTN_A); last_r = tc_btnr(TC_BTN_A);
}
static void p_draw(void) { draws++; tc_cls(0); tc_pset(1, 1, 1); }
static const tc_program prog = { p_init, p_update, p_draw };

static void start(void) {
    updates = draws = init_calls = 0;
    tc_set_buttons(0);
    tc_input_latch();
    tc_run(&prog);
}

static void test_timer(void) {
    start();
    CHECK_EQ(init_calls, 1);
    CHECK_EQ(tc_advance(1000), 1);
    CHECK_EQ(updates, 1); CHECK_EQ(draws, 1); CHECK_EQ(tc_frame(), 1);
    CHECK((tc_screen()[0] & 0) == 0);
    CHECK_EQ(tc_advance(1016), 0);
    CHECK_EQ(draws, 1);
    CHECK_EQ(tc_advance(1017), 1);
    CHECK_EQ(tc_advance(1090), 4);
    CHECK_EQ(tc_advance(11100), 5);
    CHECK_EQ(tc_advance(11105), 0);
    CHECK_EQ(tc_set_fps(TC_FPS_MIN - 1), -1);
    CHECK_EQ(tc_set_fps(TC_FPS_MAX + 1), -1);
    CHECK_EQ(tc_fps(), 60);
    CHECK_EQ(tc_set_fps(30), 0);
    int before = updates;
    tc_advance(11205);
    CHECK_EQ(updates - before, 3);
    CHECK_EQ(tc_advance(11200), 0);
    CHECK_EQ(draws > 0, 1);
    CHECK_EQ(tc_screen()[0] | tc_screen()[tc_phys_stride() + 0], 0x40);
}

static void test_catchup_draws(void) {
    static const int ms[] = { 17, 34, 50, 84 }, want_u[] = { 1, 2, 3, 5 }, want_d[] = { 1, 1, 2, 3 };
    for (int i = 0; i < 4; i++) {
        start();
        tc_advance(0);
        int u = updates, d = draws;
        CHECK_EQ(tc_advance((uint32_t)ms[i]), want_u[i]);
        CHECK_EQ(updates - u, want_u[i]);
        CHECK_EQ(draws - d, want_d[i]);
    }
}

static void test_input(void) {
    start();
    tc_advance(0);
    CHECK_EQ(last_h, 0);
    tc_set_buttons(TC_BTN_A | TC_BTN_LEFT);
    tc_advance(17);
    CHECK_EQ(last_p, 1); CHECK_EQ(last_h, 1);
    CHECK_EQ(tc_btn(TC_BTN_LEFT), 1); CHECK_EQ(tc_btn(TC_BTN_RIGHT), 0);
    CHECK_EQ(tc_btn(TC_BTN_LEFT | TC_BTN_RIGHT), 1);
    tc_advance(34);
    CHECK_EQ(last_p, 0); CHECK_EQ(last_h, 1);
    tc_set_buttons(0);
    tc_advance(51);
    CHECK_EQ(last_r, 1); CHECK_EQ(last_h, 0);
    tc_advance(68);
    CHECK_EQ(last_r, 0);
    tc_set_buttons(TC_BTN_A);
    tc_set_buttons(0);
    tc_advance(85);
    CHECK_EQ(last_p, 1); CHECK_EQ(last_h, 1);
    tc_advance(102);
    CHECK_EQ(last_r, 1); CHECK_EQ(last_h, 0);
    tc_set_buttons(TC_BTN_A);
    int before = updates;
    tc_advance(102 + 100);
    CHECK(updates - before >= 2);
    CHECK_EQ(last_p, 0); CHECK_EQ(last_h, 1);
    tc_set_buttons(0);
}

static int rep_frame(uint32_t mask, int delay, int rate) {
    tc_set_buttons(mask);
    tc_input_latch();
    return tc_btnrep(TC_BTN_A, delay, rate) | tc_btnrep(TC_BTN_LEFT, delay, rate) << 1;
}

static void test_btnrep(void) {
    start();
    static const int want[11] = {1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0};
    for (int f = 0; f < 11; f++) CHECK_EQ(rep_frame(TC_BTN_A, 3, 2), want[f]);
    CHECK_EQ(rep_frame(0, 3, 2), 0);
    for (int f = 0; f < 6; f++) CHECK_EQ(rep_frame(TC_BTN_A, 3, 2), want[f]);
    rep_frame(0, 3, 2);
    for (int f = 0; f < 4; f++) rep_frame(TC_BTN_A, 3, 2);
    static const int both[4] = {2, 1, 0, 3};
    for (int f = 0; f < 4; f++) CHECK_EQ(rep_frame(TC_BTN_A | TC_BTN_LEFT, 3, 2), both[f]);
    rep_frame(0, 3, 2);
    for (int f = 0; f < 3; f++) CHECK_EQ(rep_frame(TC_BTN_A, 0, 1), 1);
    CHECK_EQ(rep_frame(TC_BTN_A, -5, 0), 1);
    rep_frame(0, 0, 1);
    CHECK_EQ(rep_frame(TC_BTN_A, 100, 4), 1);
    for (int f = 0; f < 50; f++) CHECK_EQ(rep_frame(TC_BTN_A, 100, 4), 0);
    rep_frame(0, 100, 4);
    rep_frame(TC_BTN_LEFT, 3, 2);
    CHECK_EQ(tc_btnrep(TC_BTN_LEFT | TC_BTN_RIGHT, 3, 2), 1);
    CHECK_EQ(tc_btnrep(TC_BTN_RIGHT, 3, 2), 0);
    rep_frame(0, 3, 2);
}

static int default_fires(int fps, int frames) {
    start();
    CHECK_EQ(tc_set_fps(fps), 0);
    int bits = 0;
    for (int f = 0; f < frames; f++) {
        tc_set_buttons(TC_BTN_B);
        tc_input_latch();
        if (tc_btnrep_default(TC_BTN_B)) bits |= 1 << f;
    }
    tc_set_buttons(0);
    tc_input_latch();
    tc_set_fps(60);
    return bits;
}

static void test_btnrep_default(void) {
    CHECK_EQ(default_fires(60, 22), 1 << 0 | 1 << 12 | 1 << 16 | 1 << 20);
    CHECK_EQ(default_fires(30, 12), 1 << 0 | 1 << 6 | 1 << 8 | 1 << 10);
    CHECK_EQ(default_fires(50, 17), 1 << 0 | 1 << 10 | 1 << 13 | 1 << 16);
}

static void test_fps_50(void) {
    start();
    CHECK_EQ(tc_set_fps(50), 0);
    CHECK_EQ(tc_fps(), 50);
    CHECK_EQ(tc_advance(1000), 1);
    int before = updates;
    for (uint32_t t = 1; t <= 1000; t++) tc_advance(1000 + t);
    CHECK_EQ(updates - before, 50);
    before = updates;
    CHECK_EQ(tc_advance(2000 + 19), 0);
    CHECK_EQ(tc_advance(2000 + 20), 1);
    CHECK_EQ(updates - before, 1);
    for (int fps = TC_FPS_MIN; fps <= TC_FPS_MAX; fps++) {
        start();
        CHECK_EQ(tc_set_fps(fps), 0);
        tc_advance(1000);
        before = updates;
        for (uint32_t t = 1; t <= 1000; t++) tc_advance(1000 + t);
        CHECK(updates - before >= fps - 1 && updates - before <= fps);
    }
    tc_set_fps(60);
}

static int late_in_update, late_in_draw;
static void late_update(void) { late_in_update = tc_late(); }
static void late_draw(void) { late_in_draw = tc_late(); }
static void test_late(void) {
    static const tc_program lp = { NULL, late_update, late_draw };
    tc_run(&lp);
    CHECK_EQ(tc_late(), 0);
    tc_advance(0);
    CHECK_EQ(late_in_update, 1); CHECK_EQ(late_in_draw, 1);
    tc_advance(17);
    CHECK_EQ(late_in_update, 1); CHECK_EQ(late_in_draw, 1);
    tc_advance(17 + 67);
    CHECK_EQ(late_in_update, 2); CHECK_EQ(late_in_draw, 2);
    tc_advance(17 + 67 + 34);
    CHECK_EQ(late_in_draw, 2);
    tc_advance(17 + 67 + 34 + 17);
    CHECK_EQ(late_in_draw, 1);
    CHECK_EQ(tc_late(), 0);
}

static int64_t host_time;
int64_t tc_host_unix_time(void) { return host_time; }
static void test_clock(void) {
    host_time = 1800000000;
    CHECK_EQ(tc_clock(), 1800000000);
    host_time = 0;
    CHECK_EQ(tc_clock(), 0);
    host_time = -86400;
    CHECK_EQ(tc_clock(), 0);
    host_time = 4102444800LL;
    CHECK_EQ(tc_clock(), 2147483647);
}

static void test_save(void) {
    memset(host_store, 0, sizeof host_store);
    host_store[10] = 77;
    store_calls = 0;
    tc_run(&prog);
    uint8_t b = 0;
    CHECK_EQ(tc_save_get(10, &b, 1), 0); CHECK_EQ(b, 77);
    const char msg[] = "hello";
    CHECK_EQ(tc_save_put(100, msg, 6), 0);
    CHECK_EQ(store_calls, 0);
    char back[6];
    CHECK_EQ(tc_save_get(100, back, 6), 0);
    CHECK_EQ(memcmp(back, "hello", 6), 0);
    CHECK_EQ(tc_save_put(tc_save_size() - 6, msg, 6), 0);
    CHECK_EQ(tc_save_put(tc_save_size() - 5, msg, 6), -1);
    CHECK_EQ(tc_save_get(-1, back, 1), -1);
    CHECK_EQ(tc_save_get(0, back, tc_save_size() + 1), -1);
    CHECK_EQ(store_calls, 0);
    tc_save_flush();
    CHECK_EQ(store_calls, 1);
    CHECK_EQ(memcmp(host_store + 100, "hello", 6), 0);
    tc_save_flush();
    CHECK_EQ(store_calls, 1);
}

static void test_save_deferred(void) {
    memset(host_store, 0, sizeof host_store);
    start();
    tc_advance(1000);
    store_calls = 0;
    tc_save_put(0, "a", 1);
    tc_advance(1000 + 16);
    tc_advance(1000 + TC_SAVE_FLUSH_MS - 1);
    CHECK_EQ(store_calls, 0);
    tc_save_put(1, "b", 1);
    tc_advance(1000 + TC_SAVE_FLUSH_MS + 1);
    CHECK_EQ(store_calls, 1);
    CHECK_EQ(host_store[0], 'a'); CHECK_EQ(host_store[1], 'b');
    tc_advance(1000 + 3 * TC_SAVE_FLUSH_MS);
    CHECK_EQ(store_calls, 1);
    tc_save_put(2, "c", 1);
    start();
    CHECK_EQ(store_calls, 2);
    CHECK_EQ(host_store[2], 'c');
    tc_advance(10);
    tc_save_put(3, "d", 1);
    tc_host_menu_request();
    tc_advance(20);
    CHECK_EQ(store_calls, 3);
    CHECK_EQ(host_store[3], 'd');
    tc_host_menu_request();
    tc_advance(30);
}

static int render_peak(int n) {
    static int16_t buf[1024];
    int peak = 0;
    for (; n > 0; n -= 1024) {
        tc_audio_render(buf, n < 1024 ? n : 1024);
        int p = tc_audio_peak();
        if (p > peak) peak = p;
    }
    return peak;
}

static void test_audio(void) {
    render_peak(2048);
    CHECK_EQ(render_peak(512), 0);
    tc_tone(440, 100, TC_WAVE_SQ50, 255);
    int p = render_peak(1024);
    CHECK(p > 4000 && p <= 32767);
    render_peak(TC_SAMPLE_RATE / 5);
    CHECK_EQ(render_peak(512), 0);
    for (int w = 0; w <= TC_WAVE_NOISE; w++) {
        tc_tone(300, 60, w, 200);
        CHECK(render_peak(800) > 1000);
        render_peak(TC_SAMPLE_RATE / 4);
        CHECK_EQ(render_peak(256), 0);
    }
    uint8_t laser[TC_SFX_BYTES] = {TC_WAVE_SAW, 180, 0x08, 0x07, 0x78, 0xEC, 0, 20, 120, 6, 15, 0x42};
    tc_sfx(laser);
    CHECK(render_peak(1000) > 1000);
    render_peak(TC_SAMPLE_RATE);
    CHECK_EQ(render_peak(256), 0);
    int idx[9];
    for (int i = 0; i < 9; i++) idx[i] = tc_tone(200 + i * 50, 500, TC_WAVE_TRI, 100);
    for (int i = 0; i < 9; i++) CHECK(idx[i] >= 0 && idx[i] < TC_VOICES);
    CHECK_EQ(idx[8], idx[0]);
    CHECK(render_peak(512) > 1000);
    render_peak(TC_SAMPLE_RATE * 2);
    CHECK_EQ(render_peak(256), 0);
    tc_tone(440, 100, TC_WAVE_SQ50, 40);
    int quiet = render_peak(1024);
    render_peak(TC_SAMPLE_RATE / 4);
    tc_tone(440, 100, TC_WAVE_SQ50, 200);
    CHECK(render_peak(1024) > quiet * 3);
    render_peak(TC_SAMPLE_RATE / 4);
}

static int frame_peak(void) {
    static uint32_t t = 1000;
    CHECK_EQ(tc_advance(t += 17), 1);
    int p = render_peak(1024);
    render_peak(TC_SAMPLE_RATE / 4);
    return p;
}

static void test_note_queue(void) {
    uint8_t blip[TC_SFX_BYTES] = {TC_WAVE_SQ50, 255, 0xB8, 0x01, 0, 0, 1, 0, 255, 0, 5, 0};
    render_peak(TC_SAMPLE_RATE);
    start();
    frame_peak();
    CHECK_EQ(tc_tone_at(0, 440, 20, TC_WAVE_SQ50, 255), 0);
    CHECK(render_peak(1024) > 1000);
    render_peak(TC_SAMPLE_RATE / 4);
    CHECK_EQ(tc_tone_at(2, 440, 20, TC_WAVE_SQ50, 255), 0);
    CHECK_EQ(frame_peak(), 0);
    CHECK(frame_peak() > 1000);
    CHECK_EQ(frame_peak(), 0);
    CHECK_EQ(tc_sfx_at(1, blip), 0);
    CHECK(frame_peak() > 1000);
    CHECK_EQ(tc_tone_at(-5, 440, 20, TC_WAVE_SQ50, 255), 0);
    CHECK(render_peak(1024) > 1000);
    render_peak(TC_SAMPLE_RATE / 4);
    tc_tone_at(1, 440, 20, TC_WAVE_SQ50, 255);
    tc_snd_clear();
    CHECK_EQ(frame_peak(), 0);
    tc_tone_at(1, 440, 20, TC_WAVE_SQ50, 255);
    start();
    CHECK_EQ(frame_peak(), 0);
    CHECK_EQ(frame_peak(), 0);
    for (int i = 0; i < TC_NOTE_QUEUE; i++) CHECK_EQ(tc_tone_at(3, 440, 20, TC_WAVE_SQ50, 255), 0);
    CHECK_EQ(tc_tone_at(1, 440, 20, TC_WAVE_SQ50, 255), -1);
    CHECK_EQ(tc_sfx_at(1, blip), -1);
    CHECK_EQ(frame_peak(), 0);
    CHECK_EQ(frame_peak(), 0);
    CHECK(frame_peak() > 1000);
    CHECK_EQ(tc_tone_at(1, 440, 20, TC_WAVE_SQ50, 255), 0);
    CHECK(frame_peak() > 1000);
}

static void seeded_init(void) { tc_srand(42); }

static void test_entropy_seed(void) {
    host_entropy = 0x5EED;
    tc_srand(0x5EED);
    uint32_t want = tc_rand();
    start();
    CHECK_EQ(tc_rand(), want);
    start();
    CHECK_EQ(tc_rand(), want);
    host_entropy = 0x5EEE;
    start();
    CHECK(tc_rand() != want);
    host_entropy = 0x5EED;
    static const tc_program seeded = { seeded_init, NULL, NULL };
    tc_run(&seeded);
    CHECK_EQ(tc_rand(), 0xa15c02b7u);
}

void test_sys(void) {
    test_timer();
    test_catchup_draws();
    test_input();
    test_btnrep();
    test_btnrep_default();
    test_fps_50();
    test_late();
    test_clock();
    test_save();
    test_save_deferred();
    test_audio();
    test_note_queue();
    test_entropy_seed();
}
