#include "phys.h"
#include "boards.h"
#include <math.h>
#include <stdlib.h>
#include "run_host.h"
#include "fx.h"

static void fresh(int fps) {
    release();
    tc_set_fps(fps);
    tc_fx_reset();
}

static void test_shake(void) {
    fresh(30);
    int dx, dy, max_seen = 0;
    tc_fx_shake(8, 10);
    for (int i = 0; i < 12; i++) {
        int left = tc_fx_shake_offset(&dx, &dy), bound = (8 * left + 9) / 10;
        CHECK(abs(dx) <= bound && abs(dy) <= bound);
        if (i == 0) CHECK_EQ(left, 10);
        max_seen = abs(dx) > max_seen ? abs(dx) : max_seen;
        tc_fx_update();
    }
    CHECK(max_seen > 0);
    CHECK_EQ(tc_fx_shake_offset(&dx, &dy), 0);
    CHECK(dx == 0 && dy == 0);
    tc_fx_shake(8, 10);
    tc_fx_shake(1, 3);
    CHECK_EQ(tc_fx_shake_offset(&dx, &dy), 10);
    tc_fx_shake(0, 5);
    CHECK_EQ(tc_fx_shake_offset(&dx, &dy), 10);
    fresh(30);
    int a[20], b[20];
    tc_fx_shake(6, 20);
    for (int i = 0; i < 20; i++) { tc_fx_shake_offset(&a[i], &dy); tc_fx_update(); }
    fresh(30);
    tc_fx_shake(6, 20);
    for (int i = 0; i < 20; i++) { tc_fx_shake_offset(&b[i], &dy); tc_fx_update(); }
    CHECK_EQ(memcmp(a, b, sizeof a), 0);
}

static void test_freeze_particles(void) {
    fresh(30);
    tc_fx_freeze(3);
    CHECK_EQ(tc_fx_update(), 1); CHECK_EQ(tc_fx_update(), 1); CHECK_EQ(tc_fx_update(), 1); CHECK_EQ(tc_fx_update(), 0);
    tc_fx_freeze(100);
    CHECK(tc_fx_frozen() <= 60);
    fresh(30);
    tc_fx_opts e = { .kind = "debris", .n = 0, .color = -1, .shape = -1, .fade = -1, .angle = TC_FX_NOANGLE, .spread = TC_FX_NOANGLE, .gravity = TC_FX_NOVAL, .friction = TC_FX_NOVAL };
    CHECK_EQ(tc_fx_emit(&e, 100, 100), 8);
    int x, y, y0;
    CHECK(tc_fx_particle_xy(0, &x, &y0));
    tc_fx_freeze(5);
    int before = tc_fx_particle_count();
    for (int i = 0; i < 5; i++) tc_fx_update();
    CHECK(tc_fx_particle_xy(0, &x, &y));
    CHECK_EQ(y, y0);
    CHECK_EQ(tc_fx_particle_count(), before);
    e.kind = "nonsense";
    CHECK_EQ(tc_fx_emit(&e, 0, 0), 0);
    fresh(30);
    e.kind = "smoke"; e.n = 1; e.speed = 0;
    tc_fx_emit(&e, 50, 200);
    tc_fx_particle_xy(0, &x, &y0);
    for (int i = 0; i < 10; i++) tc_fx_update();
    tc_fx_particle_xy(0, &x, &y);
    CHECK(y < y0);
    for (int i = 0; i < 60; i++) tc_fx_update();
    CHECK_EQ(tc_fx_particle_count(), 0);
}

static void test_caps(void) {
    fresh(30);
    tc_fx_opts e = { .kind = "explosion", .color = -1, .shape = -1, .fade = -1, .angle = TC_FX_NOANGLE, .spread = TC_FX_NOANGLE, .gravity = TC_FX_NOVAL, .friction = TC_FX_NOVAL, .life = 500 };
    CHECK_EQ(tc_fx_particle_cap(), 1024);
    for (int i = 0; i < 100; i++) tc_fx_emit(&e, 200, 100);
    CHECK_EQ(tc_fx_particle_count(), 1024);
    e.n = 5000;
    CHECK_EQ(tc_fx_emit(&e, 0, 0), 1024);
    CHECK(tc_fx_particle_count() <= 1024);
    tb_select(2);
    tc_fx_reset();
    CHECK_EQ(tc_fx_particle_cap(), 64);
    e.n = 0;
    for (int i = 0; i < 10; i++) tc_fx_emit(&e, 20, 20);
    CHECK_EQ(tc_fx_particle_count(), 64);
    tb_select(0);
    tc_fx_reset();
    tc_fx_weather("rain", 4 * 256);
    for (int i = 0; i < 200; i++) tc_fx_update();
    CHECK(tc_fx_particle_count() <= 256);
    CHECK(tc_fx_particle_count() > 50);
    tc_fx_weather(NULL, 0);
    for (int i = 0; i < 100; i++) tc_fx_update();
    CHECK(tc_fx_particle_count() < 20);
}

static void positions(int fps, int ticks, int *out) {
    fresh(fps);
    tc_fx_opts e = { .kind = "debris", .n = 8, .color = -1, .shape = -1, .fade = -1, .angle = TC_FX_NOANGLE, .spread = TC_FX_NOANGLE, .gravity = TC_FX_NOVAL, .friction = TC_FX_NOVAL };
    tc_fx_emit(&e, 200, 120);
    for (int i = 0; i < ticks; i++) tc_fx_update();
    for (int i = 0; i < 8; i++) { int x, y; tc_fx_particle_xy(i, &x, &y); out[2 * i] = x; out[2 * i + 1] = y; }
}

static void test_frame_rate(void) {
    int a[16], b[16], c[16];
    positions(30, 10, a);
    positions(60, 20, b);
    positions(30, 10, c);
    CHECK_EQ(memcmp(a, c, sizeof a), 0);
    int worst = 0;
    for (int i = 0; i < 16; i++) worst = abs(a[i] - b[i]) > worst ? abs(a[i] - b[i]) : worst;
    CHECK(worst <= 3);
    if (worst > 3) printf("  30 fps vs 60 fps positions differ by %d px\n", worst);
}

static void test_freeze_lua(void) {
    run("local n = 0\nfunction _update() n += 1 dset(0, n) if frame() == 4 then freeze(3) end end\nfunction _draw() dset(1, frame()) end\n");
    step(0, 20);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ((int)slot(0), 17);
    CHECK_EQ((int)slot(1), 20);
}

static void test_no_stain(void) {
    run("function _init() cls(0) rectfill(100, 100, 140, 140, 7) end\n"
        "function _update() local f = frame() if f == 3 then shake(8, 6) flash(3) emit('explosion', 200, 60) popup('+5', 300, 100) end end\n"
        "function _draw() end\n");
    step(0, 2);
    uint8_t clean[T_PHYS_BYTES];
    memcpy(clean, tc_framebuffer(), (size_t)tc_fb_stride() * tc_height());
    step(0, 5);
    CHECK(memcmp(clean, tc_framebuffer(), (size_t)tc_fb_stride() * tc_height()) != 0);
    step(0, 80);
    CHECK_EQ(memcmp(clean, tc_framebuffer(), (size_t)tc_fb_stride() * tc_height()), 0);
}

static void test_transitions(void) {
    static const char *const kinds[] = {"fade", "wipe", "wipe_left", "wipe_up", "wipe_down", "iris", "dissolve", "blinds"};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        char src[600];
        snprintf(src, sizeof src,
                 "local called = 0\nfunction _init() dset(0, 0) dset(1, 0) end\nfunction _update()\n  if frame() == 2 then transition('%s', 20, function() called += 1 dset(0, called) dset(1, frame()) end) end\n"
                 "  dset(2, transitioning() and 1 or 0)\nend\nfunction _draw() cls(0) rect(0, 0, 399, 239, 7) end\n", kinds[i]);
        run(src);
        step(0, 5);
        CHECK(count_ink() > 0 && count_ink() < tc_width() * tc_height() / 3);
        step(0, 12);
        CHECK(count_ink() < tc_width() * tc_height());
        step(0, 13);
        CHECK_EQ(count_ink(), tc_width() * tc_height());
        CHECK_EQ((int)slot(0), 1);
        CHECK_EQ((int)slot(1), 12);
        step(0, 30);
        CHECK_EQ((int)slot(0), 1);
        CHECK_EQ((int)slot(2), 0);
        CHECK_EQ(count_ink(), 2 * 400 + 2 * 238);
        CHECK(tc_run_error() == NULL);
    }
}

static void test_transition_halves(void) {
    run("local called = 0\nfunction _init() dset(0, 0) dset(1, 0) end\nfunction _update()\n  local f = frame()\n"
        "  if f == 2 then transition_cover('fade', 10, function() called += 1 dset(0, called) dset(1, f) end) end\n"
        "  if f == 40 then transition_uncover('fade', 10) end\n  dset(2, transitioning() and 1 or 0)\nend\nfunction _draw() cls(0) rect(0, 0, 399, 239, 7) end\n");
    step(0, 5);
    CHECK(count_ink() > 0 && count_ink() < tc_width() * tc_height());
    step(0, 13);
    CHECK_EQ(count_ink(), tc_width() * tc_height());
    CHECK_EQ((int)slot(0), 1);
    step(0, 30);
    CHECK_EQ(count_ink(), tc_width() * tc_height());
    CHECK_EQ((int)slot(2), 1);
    CHECK_EQ((int)slot(0), 1);
    step(0, 45);
    CHECK(count_ink() > 0 && count_ink() < tc_width() * tc_height());
    step(0, 60);
    CHECK_EQ((int)slot(2), 0);
    CHECK_EQ(count_ink(), 2 * 400 + 2 * 238);
    CHECK(tc_run_error() == NULL);
}

static void test_every_fraction(void) {
    run("local a, b, c = 0, 0, 0\nlocal h\nfunction _update()\n  local f = frame()\n  if f == 1 then every(0.5, function() a += 1 end) every(1.5, function() b += 1 end) h = every(0.25, function() c += 1 end) end\n"
        "  if f == 4 then cancel(h) end\n  dset(0, a) dset(1, b) dset(2, c) dset(3, h)\nend\nfunction _draw() cls(0) end\n");
    step(0, 10);
    CHECK_EQ((int)slot(0), 2 * 8);
    CHECK_EQ((int)slot(1), 5);
    CHECK_EQ((int)slot(2), 4 * 3);
    CHECK(slot(3) > 1000);
    CHECK(tc_run_error() == NULL);
}

static void test_popup_flash_tween(void) {
    run("function _update() local f = frame() if f == 2 then popup('+100', 200, 100, 10) dset(0, 0) end\n"
        "  if f == 2 then flash(4, true) end end\nfunction _draw() cls(0) end\n");
    step(0, 3);
    CHECK(count_ink() > tc_width() * tc_height() - 200);
    CHECK_EQ(tc_fx_popup_count(), 1);
    step(0, 9);
    CHECK(count_ink() < 200);
    CHECK(count_ink() > 10);
    step(0, 14);
    CHECK_EQ(tc_fx_popup_count(), 0);
    CHECK_EQ(count_ink(), 0);

    run("local o = {x = 0, y = 10}\nlocal fin = 0\nfunction _init() dset(0, 0) dset(1, 0) dset(2, 0) end\n"
        "function _update()\n  local f = frame()\n  if f == 2 then tween(o, 'x', 100, 10, 'linear', function() fin += 1 end) tween(o, {y = 50}, 4, 'inQuad') end\n"
        "  dset(0, o.x) dset(1, o.y) dset(2, fin)\nend\nfunction _draw() end\n");
    step(0, 8);
    CHECK(fabsf(slot(0) - 50) < 0.01f);
    CHECK(fabsf(slot(1) - 50) < 0.01f);
    CHECK_EQ((int)slot(2), 0);
    step(0, 14);
    CHECK_EQ((int)slot(0), 100);
    CHECK_EQ((int)slot(2), 1);
    run("local o = {x = 0}\nfunction _update() if frame() == 2 then tween(o, 'x', 10, 10, 'linear') end if frame() == 5 then tween_stop(o) end dset(0, o.x) end function _draw() end\n");
    step(0, 20);
    CHECK(fabsf(slot(0) - 3) < 0.01f);
}

static void test_determinism(void) {
    static const char *const prog =
        "function _update() local f = frame()\n  if f % 7 == 1 then emit('explosion', 100 + f, 80) end\n  if f % 11 == 1 then emit('confetti', 300, 200, 20) end\n"
        "  if f == 5 then weather('snow', 0.5) end if f == 20 then shake(5, 12) end\nend\nfunction _draw() cls(0) print(frame(), 4, 4, 7) end\n";
    uint32_t h[2];
    for (int round = 0; round < 2; round++) {
        run(prog);
        step(0, 60);
        h[round] = fnv(tc_framebuffer(), (size_t)tc_fb_stride() * tc_height());
    }
    CHECK_EQ(h[0], h[1]);
    CHECK(count_ink() > 100);
    run("srand(9) local a = rnd() local b = rnd() srand(9) emit('explosion', 10, 10, 30) shake(3) local c = rnd() local d = rnd() dset(0, a == c and b == d and 1 or 0)\nfunction _draw() end\n");
    step(0, 2);
    CHECK_EQ((int)slot(0), 1);
}

static void test_jingle_over_song(void) {
    enum { N = 6 * TC_SAMPLE_RATE, AT = TC_SAMPLE_RATE, END = 4 * TC_SAMPLE_RATE };      /* END is after the longest jingle (3.6 s) and the 0.2 s return to the full level. */
    static int16_t plain[N], over[N];
    static const char song[] = "t120 o3 l8 v8 cdefgab>c<";
    tc_audio_reset();
    CHECK_EQ(tc_music_play(song, sizeof song - 1, 1), 0);
    tc_audio_render(plain, N);
    for (int tune = 0; tune < TC_JINGLES; tune++) {
        CHECK_EQ(tc_music_play(song, sizeof song - 1, 1), 0);
        tc_audio_render(over, AT);
        const int before = tc_music_pos();
        tc_music_jingle(tune);
        CHECK_EQ(tc_music_pos(), before);
        tc_audio_render(over + AT, END);
        CHECK_EQ(tc_music_pos(), (before + 4000) % 2000);
        tc_audio_render(over + AT + END, N - AT - END);
        CHECK(!memcmp(plain, over, AT * sizeof *plain));
        CHECK(memcmp(plain + AT, over + AT, 2000 * sizeof *plain));
        CHECK(!memcmp(plain + AT + END, over + AT + END, (N - AT - END) * sizeof *plain));
    }
    tc_music_jingle(TC_JINGLE_LOSE);
    tc_music_stop(0);
    tc_audio_render(over, TC_SAMPLE_RATE);
    int peak = 0;
    for (int i = 0; i < TC_SAMPLE_RATE; i++) if (over[i] > peak) peak = over[i];
    CHECK(peak > 1000);
    CHECK_EQ(tc_music_playing(), 1);
    tc_audio_render(over, 3 * TC_SAMPLE_RATE);
    CHECK_EQ(tc_music_playing(), 0);
    tc_audio_render(over, 1000);
    for (int i = 0; i < 1000; i++) CHECK_EQ(over[i], 0);
    tc_music_play(song, sizeof song - 1, 1);
    tc_music_jingle(TC_JINGLE_WIN);
    tc_music_stop(200);
    tc_audio_render(over, TC_SAMPLE_RATE);
    CHECK_EQ(tc_music_playing(), 1);
    tc_audio_render(over, 2 * TC_SAMPLE_RATE);
    CHECK_EQ(tc_music_playing(), 0);
    tc_music_jingle(TC_JINGLE_LOSE);
    tc_audio_render(over, 1000);
    tc_music_play(song, sizeof song - 1, 1);
    tc_audio_render(over, N);
    CHECK(!memcmp(plain, over, sizeof plain));
    tc_audio_reset();
}

static void test_screens_and_jingles(void) {
    run("function _draw() local f = frame() if f < 50 then title{name = 'DODGE', sub = 'dodge things', best = 5, hint = 'arrows'} else cls(0) rectfill(10, 10, 390, 230, 7) gameover{score = 7, best = 5} end end\n"
        "function _update() if frame() == 3 then jingle('win') end end\n");
    int peak = step(0, 8);
    CHECK(tc_run_error() == NULL);
    CHECK(peak > 0);
    CHECK(count_ink() > 3000);
    step(0, 100);
    CHECK(count_ink() > 3000);
    test_jingle_over_song();
    run("function _update() if frame() == 2 then music('jingle_lose') end if frame() == 4 then music('jingle_nothing') end end function _draw() end\n");
    CHECK(step(0, 6) > 0);
    CHECK(tc_run_error() == NULL);
}

static void particles_program(void) {
    run("function _update() if frame() == 2 then emit('smoke', 50, 50, 5) end if frame() == 3 then dset(0, emit('wat', 1, 1)) end end function _draw() end\n");
    step(0, 5);
}

static void test_cost_and_notes(void) {
    run("function _update() if frame() == 2 then for i = 1, 4 do emit('smoke', 200, 120, 30, {life = 300}) end end end function _draw() cls(0) end\n");
    step(0, 2);
    tc_chip_work none = tc_chip_frame_counts();
    step(0, 4);
    tc_chip_work many = tc_chip_frame_counts();
    CHECK(many.pixels > none.pixels + 100 * TC_FX_PARTICLE_COST);
    CHECK_EQ(tc_fx_particle_count(), 120);
    capture(particles_program);
    CHECK_EQ((int)slot(0), 0);
    CHECK_EQ(occurrences("emit(kind, x, y)"), 1);
}

void test_fx_ease(void);

void test_fx(void) {
    test_fx_ease();
    test_shake();
    test_freeze_particles();
    test_caps();
    test_frame_rate();
    test_freeze_lua();
    test_no_stain();
    test_transitions();
    test_transition_halves();
    test_every_fraction();
    test_popup_flash_tween();
    test_determinism();
    test_screens_and_jingles();
    test_cost_and_notes();
    printf("test_fx: done\n");
}
