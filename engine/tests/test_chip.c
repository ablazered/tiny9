#include <stdio.h>
#include <stdlib.h>
#include "blit.h"
#include "run.h"
#include "chip_harness.h"
#include "gfx_cost.h"
#include "boards.h"
#include "lua_cost.h"

int test_failures;
static int stored_mode = -1, load_mode = TC_CHIP_ENFORCE;
uint64_t tc_host_entropy(void) { return 0x5EED; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }
int tc_host_chip_load(void) { return load_mode; }
void tc_host_chip_store(int mode) { stored_mode = mode; }

static void test_settings_and_menu(void) {
    tc_run(&work_prog);
    CHECK_EQ(tc_chip_mode(), TC_CHIP_ENFORCE);
    load_mode = TC_CHIP_OFF;
    tc_run(&work_prog);
    CHECK_EQ(tc_chip_mode(), TC_CHIP_ENFORCE);
    tc_chip_set_mode(7);
    CHECK_EQ(tc_chip_mode(), TC_CHIP_ENFORCE);
    CHECK_EQ(stored_mode, TC_CHIP_ENFORCE);
    tc_chip_set_mode(-1);
    CHECK_EQ(tc_chip_mode(), TC_CHIP_OFF);
    CHECK_EQ(stored_mode, TC_CHIP_OFF);

    tc_run(&work_prog);
    now = 1000;
    step(0);
    tc_host_menu_request();
    step(17);
    for (int i = 0; i < 3; i++) { tc_set_buttons(TC_BTN_DOWN); tc_set_buttons(0); step(17); }
    tc_set_buttons(TC_BTN_A); tc_set_buttons(0); step(17);
    for (int i = 0; i < 5; i++) { tc_set_buttons(TC_BTN_DOWN); tc_set_buttons(0); step(17); }
    tc_set_buttons(TC_BTN_A); tc_set_buttons(0); step(17);
    CHECK_EQ(tc_chip_mode(), TC_CHIP_SHOW);
    tc_set_buttons(TC_BTN_RIGHT); tc_set_buttons(0); step(17);
    CHECK_EQ(tc_chip_mode(), TC_CHIP_ENFORCE);
    tc_set_buttons(TC_BTN_RIGHT); tc_set_buttons(0); step(17);
    CHECK_EQ(tc_chip_mode(), TC_CHIP_OFF);
    tc_set_buttons(TC_BTN_LEFT); tc_set_buttons(0); step(17);
    CHECK_EQ(tc_chip_mode(), TC_CHIP_ENFORCE);
    CHECK_EQ(stored_mode, TC_CHIP_ENFORCE);
    int u = updates;
    step(100);
    CHECK_EQ(updates, u);
    tc_chip_set_mode(TC_CHIP_OFF);
}

static void test_cost_model(void) {
    tc_chip_set_mode(TC_CHIP_SHOW);
    work_ops = 4000;
    restart(&work_prog);
    CHECK_EQ(step(0), 1);
    tc_chip_work w = tc_chip_frame_counts();
    tc_chip_cost c = tc_chip_frame_cost();
    CHECK_EQ(w.lua_ops, 4000);
    CHECK_EQ(w.present_bytes, tc_phys_bytes() / TC_PRESENT_COPY_DIV);
    CHECK_EQ(w.wasm_ops + w.pixels + w.audio_samples + w.modem_samples, 0);
    CHECK_EQ(c.lua_us, us_of(4000, TC_CHIP_LUA));
    CHECK_EQ(c.present_us, us_of(tc_phys_bytes() / TC_PRESENT_COPY_DIV, TC_CHIP_PRESENT));
    CHECK_EQ(c.frame_us, us_of(1, TC_CHIP_FRAME));
    CHECK_EQ(c.total_us, c.lua_us + c.present_us + c.frame_us + c.ccall_us + c.hostcall_us);
    CHECK(c.lua_us > 0 && c.present_us > 0);

    static int16_t pcm[2048];
    work_ops = 0;
    tc_tone(440, 2000, TC_WAVE_SQ50, 200);
    tc_audio_render(pcm, 2048);
    step(17);
    CHECK_EQ(tc_chip_frame_counts().audio_samples, 368);
    CHECK_EQ(tc_chip_frame_cost().audio_us, us_of(368, TC_CHIP_AUDIO));
    for (int i = 0; i < 4; i++) step(17);
    CHECK_EQ(tc_chip_frame_counts().audio_samples, 368);
    step(17);
    CHECK_EQ(tc_chip_frame_counts().audio_samples, 2048 - 5 * 368);
    step(17);
    CHECK_EQ(tc_chip_frame_counts().audio_samples, 0);
    tc_audio_reset();
    tc_audio_render(pcm, 2048);
    step(17);
    CHECK_EQ(tc_chip_frame_counts().audio_samples, 0);
    for (int i = 0; i < 3; i++) tc_tone(300 + 50 * i, 2000, TC_WAVE_SQ50, 200);
    tc_audio_render(pcm, 2048);
    step(17);
    CHECK_EQ(tc_chip_frame_counts().audio_samples, 3 * 368);
    CHECK_EQ(tc_chip_frame_counts().audio_rendered, 368);
    for (int i = 0; i < 5; i++) step(17);
    tc_audio_reset();
    step(17);
    CHECK_EQ(tc_chip_frame_counts().audio_samples, 0);
    static const char SONG[] = "tracker\ninst 1 wave=sq50 vol=0.2\npattern a\n"
        "C-3 01 | D-3 01 | E-3 01 | F-3 01 | G-3 01 | A-3 01 | B-3 01 | C-4 01 | D-4 01 | E-4 01\n"
        "... .. | ... .. | ... .. | ... .. | ... .. | ... .. | ... .. | ... .. | ... .. | ... ..\n";
    CHECK_EQ(tc_music_play(SONG, (int)sizeof SONG - 1, 1), 0);
    tc_audio_render(pcm, 2048);
    step(17);
    CHECK_EQ(tc_chip_frame_counts().audio_samples, 10 * 368);
    CHECK(tc_chip_frame_cost().audio_us * 100 <= 15 * 16667);
    CHECK(tc_chip_frame_cost().audio_us * 100 >= 5 * 16667);
    tc_music_stop(0);
    tc_audio_reset();
    tc_audio_render(pcm, 2048);
    for (int i = 0; i < 6; i++) step(17);
    tc_chip_count_modem(1000);
    step(17);
    CHECK_EQ(tc_chip_frame_counts().modem_samples, 800);
    CHECK_EQ(tc_chip_frame_cost().modem_us, us_of(800, TC_CHIP_MODEM));
    tc_chip_set_mode(TC_CHIP_OFF);
}

static int shape;
static void d_draw(void) {
    tc_cls(0);
    tc_color(1);
    switch (shape) {
    case 0: tc_rectfill(10, 10, 20, 5); break;
    case 1: tc_clip(0, 0, 10, 10); tc_rectfill(0, 0, 50, 50); tc_clip_reset(); break;
    case 2: tc_hline(5, 14, 3); tc_hline(-50, 400, 100); break;
    case 3: tc_line(0, 0, 9, 3); tc_line(20, 20, 20, 30); tc_line(100, 100, 90, 95); break;
    case 4: tc_pset(1, 1, 1); tc_pset(-5, 1, 1); break;
    case 5: tc_text("Привет", 4, 4); break;
    case 6: tc_rect(50, 50, 10, 6); break;
    case 7: { static const uint8_t b[8] = { 0xFF, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0xFF };
              tc_sprite s = { 8, 8, b, NULL };
              tc_blit(&s, 396, 4, 0); tc_blit(&s, 20, 20, TC_ROT_MASK); tc_blit(&s, -3, 0, 0); break; }
    default: break;
    }
}
static const tc_program draw_prog = { NULL, NULL, d_draw };

static long drawn_pixels(int s) {
    shape = s;
    restart(&draw_prog);
    step(0);
    return (long)tc_chip_frame_counts().pixels - (long)tc_phys_bytes() * TC_COST_CLS_BYTE_64THS / 64;
}

static void test_pixels(void) {
    tc_chip_set_mode(TC_CHIP_SHOW);
    CHECK_EQ(drawn_pixels(0), TC_FILL_UNITS(100) + 5 * TC_COST_SPAN_ROW);
    CHECK_EQ(drawn_pixels(1), TC_FILL_UNITS(100) + 10 * TC_COST_SPAN_ROW);
    CHECK_EQ(drawn_pixels(2), TC_FILL_UNITS(10) + TC_FILL_UNITS(400) + 2 * TC_COST_HSPAN);
    CHECK_EQ(drawn_pixels(3), (10 + 11 + 11) * TC_COST_LINE_STEP);
    CHECK_EQ(drawn_pixels(4), 2 * TC_COST_PSET);
    CHECK_EQ(drawn_pixels(5), count_ink() + 6 * (6 * 10 * TC_COST_GLYPH_CELL_64THS / 64));
    CHECK(count_ink() > 20);
    CHECK_EQ(drawn_pixels(6), 2 * (TC_COST_HSPAN + TC_FILL_UNITS(10)) + 8 * TC_COST_VSPAN_PIXEL);
    CHECK_EQ(drawn_pixels(7), 2 * tc_blit_units(8, 8, 0) + TC_BLIT_ROT_UNITS(64, 0));
    CHECK_EQ(tc_chip_frame_counts().present_bytes, tc_phys_bytes() / TC_PRESENT_COPY_DIV);
    tc_chip_set_mode(TC_CHIP_OFF);
}

static uint32_t run_counts_lua(int n, tc_chip_work *w) {
    static char src[256];
    int len = snprintf(src, sizeof src, "function _init() end function _update() local x = 0 for i = 1, %d do x = x + i end end function _draw() end", n);
    restart(&work_prog);
    CHECK_EQ(tc_run_lua(src, (uint32_t)len), 0);
    now = 1000;
    CHECK_EQ(step(0), 1);
    CHECK(tc_run_error() == NULL);
    *w = tc_chip_frame_counts();
    return w->lua_ops;
}

static void test_lua_ops(void) {
    tc_chip_work w;
    tc_chip_set_mode(TC_CHIP_SHOW);
    uint32_t a = run_counts_lua(1000, &w), b = run_counts_lua(1337, &w), c = run_counts_lua(2500, &w);
    const long iter = tc_lua_weight_at(TC_LC_ARITH, 0) + tc_lua_weight_at(TC_LC_FOR, 0);
    CHECK(labs((long)(b - a) * 1000 - 337 * iter) <= 1000);
    CHECK(labs((long)(c - b) * 1000 - 1163 * iter) <= 1000);
    CHECK(a * 1000 > 1000 * iter && a * 1000 < 1000 * iter + 60000);
    CHECK_EQ(w.wasm_ops, 0);
    CHECK_EQ(tc_chip_frame_cost().lua_us, us_of(c, TC_CHIP_LUA));
    const uint32_t mb = 1u << 20;
    CHECK(tc_lua_weight_at(TC_LC_GETFIELD, 0) < tc_lua_weight_at(TC_LC_GETFIELD, 200u << 10) && tc_lua_weight_at(TC_LC_GETFIELD, 200u << 10) < tc_lua_weight_at(TC_LC_GETFIELD, 400u << 10));
    CHECK_EQ(tc_lua_weight_at(TC_LC_GETFIELD, 448u << 10), tc_lua_weight_at(TC_LC_GETFIELD, 4 * mb));
    CHECK_EQ(tc_lua_weight_at(TC_LC_MOVE, 0), tc_lua_weight_at(TC_LC_MOVE, 4 * mb));
    tc_chip_set_mode(TC_CHIP_OFF);
}

/* wasm update() with n iterations of: local.get, i32.const 1, add, local.set, local.get, i32.const n, lt_s, br_if 0 */
static uint32_t wasm_loop(uint8_t *out, int n) {
    static const uint8_t t[] = {
        0, 'a', 's', 'm', 1, 0, 0, 0,  1, 4, 1, 0x60, 0, 0,  3, 4, 3, 0, 0, 0,
        7, 0x18, 3, 4, 'i', 'n', 'i', 't', 0, 0, 6, 'u', 'p', 'd', 'a', 't', 'e', 0, 1, 4, 'd', 'r', 'a', 'w', 0, 2,
        10, 0x1e, 3,  2, 0, 0x0b,
        0x16, 1, 1, 0x7f, 0x03, 0x40, 0x20, 0, 0x41, 1, 0x6a, 0x21, 0, 0x20, 0, 0x41, 0, 0, 0x48, 0x0d, 0, 0x0b, 0x0b,
        2, 0, 0x0b };
    memcpy(out, t, sizeof t);
    uint32_t at = (uint32_t)sizeof t - 10;              /* Offset of the 2-byte constant n. The bytes after n are br_if (2), lt_s (1), two ends (2) and draw (3). */
    out[at] = (uint8_t)((n & 0x7f) | 0x80);
    out[at + 1] = (uint8_t)(n >> 7);
    return (uint32_t)sizeof t;
}

static uint32_t run_counts_wasm(int n) {
    static uint8_t m[128];
    uint32_t len = wasm_loop(m, n);
    restart(&work_prog);
    CHECK_EQ(tc_run_wasm(m, len), 0);
    now = 1000;
    CHECK_EQ(step(0), 1);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(tc_chip_frame_counts().lua_ops, 0);
    return tc_chip_frame_counts().wasm_ops;
}

static void test_wasm_ops(void) {
    tc_chip_set_mode(TC_CHIP_SHOW);
    uint32_t a = run_counts_wasm(1000), b = run_counts_wasm(1500), c = run_counts_wasm(4000);
    CHECK_EQ(b - a, 500 * 3);
    CHECK_EQ(c - b, 2500 * 3);
    CHECK(a >= 3000 && a < 3030);
    CHECK_EQ(tc_chip_frame_cost().wasm_us, us_of(c, TC_CHIP_WASM));
    CHECK_EQ(tc_chip_estimated(), 0);
    tc_run_wasm_traits(TC_WASM_HEAVY);
    CHECK_EQ(run_counts_wasm(4000), c);
    CHECK_EQ(tc_chip_estimated(), 1);
    CHECK_EQ(tc_chip_frame_cost().wasm_us, (c * TC_COST_NATIVE_OP_NS + 500) / 1000);
    run_counts_wasm(1000);
    CHECK_EQ(tc_chip_estimated(), 0);
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32c3-st7567-128x64")), 0);
    tc_chip_machine_code(1);
    CHECK_EQ(tc_chip_estimated(), 0);
    tc_chip_machine_code(0);
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32s3-headless")), 0);
    tc_chip_set_mode(TC_CHIP_OFF);
}

int main(void) {
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32s3-headless")), 0);
    test_settings_and_menu();
    test_cost_model();
    test_pixels();
    test_lua_ops();
    test_wasm_ops();
    test_chip_enforce();
    test_chip_panel();
    printf(test_failures ? "test_chip: %d FAILED\n" : "test_chip: all passed\n", test_failures);
    return test_failures != 0;
}
