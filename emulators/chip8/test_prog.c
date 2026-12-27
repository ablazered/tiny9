#include <stdio.h>
#include <string.h>
#include "chip8.h"
#include "tc.h"
#include "board.h"
#include "pic.h"

enum { T_PHYS_STRIDE = 400 / 8, T_PHYS_BYTES = 400 / 8 * 240 };

extern const tc_program chip8_program;
static int failures;
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

#define CHECK_EQ(a, b) do { long va_ = (long)(a), vb_ = (long)(b); if (va_ != vb_) { failures++; \
    printf("FAIL %s:%d: %s == %s (%ld vs %ld)\n", __FILE__, __LINE__, #a, #b, va_, vb_); } } while (0)

static uint32_t now;
static void start(const uint8_t *rom, uint32_t len, int tps) {
    chip8_quirks q = chip8_defaults(C8_XOCHIP);
    if (tps) q.tps = (uint16_t)tps;
    chip8_load(rom, len, &q);
    tc_run(&chip8_program);
    tc_set_buttons(0);
    now = 0;
}
/* The time is rounded up to whole milliseconds so that each tc_advance() call runs exactly one update. */
static void frames(int n, uint32_t buttons) {
    tc_set_buttons(buttons);
    for (int i = 0; i < n; i++) { CHECK_EQ(tc_advance(now), 1); now = (uint32_t)(((long)(tc_frame()) * 1000 + 59) / 60); }
}
static int ink(int x, int y) { return (tc_screen()[y * tc_phys_stride() + x / 8] >> (7 - x % 8)) & 1; }

static void test_keymap_pause_reset(void) {
    static const uint8_t wait_key[] = { 0x61, 0x01, 0x60, 0x05, 0xE0, 0x9E, 0x12, 0x02, 0x61, 0x02, 0x12, 0x0A };
    start(wait_key, sizeof wait_key, 0);
    frames(3, 0);
    CHECK_EQ(c8.v[1], 1);
    frames(2, TC_BTN_A);
    CHECK_EQ(c8.v[1], 2);
    static const uint8_t counter[] = { 0x70, 0x01, 0x12, 0x00 };
    start(counter, sizeof counter, 2);
    frames(2, 0);
    CHECK_EQ(c8.v[0], 2);
    frames(1, TC_BTN_START); frames(3, 0);
    CHECK_EQ(c8.v[0], 2);
    frames(1, TC_BTN_START);
    CHECK_EQ(c8.v[0], 3);
    frames(3, 0); CHECK_EQ(c8.v[0], 6);
    frames(1, TC_BTN_SELECT);
    CHECK_EQ(c8.v[0], 1);
}

static void test_screen_placement(void) {
    static const uint8_t draw0[] = { 0xA0, 0x00, 0xD0, 0x05, 0x12, 0x04 };
    start(draw0, sizeof draw0, 0);
    frames(2, 0);
    CHECK_EQ(ink(72, 56), 1); CHECK_EQ(ink(87, 59), 1);
    CHECK_EQ(ink(88, 56), 0); CHECK_EQ(ink(71, 56), 1); CHECK_EQ(ink(72, 55), 1);
    CHECK_EQ(ink(80, 60), 0); CHECK_EQ(ink(72, 72), 1); CHECK_EQ(ink(72, 76), 0);
    static const uint8_t hires[] = { 0x00, 0xFF, 0xA0, 0x00, 0xD0, 0x05, 0x12, 0x06 };
    start(hires, sizeof hires, 0);
    frames(2, 0);
    CHECK_EQ(ink(8, 24), 1); CHECK_EQ(ink(19, 26), 1);
    CHECK_EQ(ink(20, 24), 0); CHECK_EQ(ink(7, 24), 1);
}

static void test_low_screen(void) {
    const tc_board *low = 0;
    for (int i = 0; i < TC_CATALOG_COUNT && !low; i++) if (tc_catalog[i].w == 384 && tc_catalog[i].h == 168) low = &tc_catalog[i];
    CHECK_EQ(low != 0, 1);
    if (!low) return;
    CHECK_EQ(tc_board_set(low), 0);
    static const uint8_t lores[] = { 0xA0, 0x00, 0xD0, 0x05, 0x12, 0x04 }, hires[] = { 0x00, 0xFF, 0xA0, 0x00, 0xD0, 0x05, 0x12, 0x06 };
    start(lores, sizeof lores, 0);
    frames(2, 0);
    CHECK_EQ(ink(64, 20), 1); CHECK_EQ(ink(79, 23), 1); CHECK_EQ(ink(80, 20), 0); CHECK_EQ(ink(63, 20), 1); CHECK_EQ(ink(64, 19), 1);
    start(hires, sizeof hires, 0);
    frames(2, 0);
    CHECK_EQ(ink(64, 20), 1); CHECK_EQ(ink(71, 21), 1); CHECK_EQ(ink(72, 20), 0); CHECK_EQ(ink(63, 20), 1); CHECK_EQ(ink(64, 19), 1);
    CHECK_EQ(tc_board_set(TC_BOARD_FIRST), 0);
}

static void test_two_planes(void) {
    static const uint8_t one[] = { 0xA0, 0x00, 0xD0, 0x05, 0x12, 0x04 };
    start(one, sizeof one, 0);
    frames(2, 0);
    CHECK_EQ(tc_pic_used(), 0);
    static const uint8_t two[] = { 0xF2, 0x01, 0xA0, 0x00, 0xD0, 0x05, 0x12, 0x06 };
    start(two, sizeof two, 0);
    frames(2, 0);
    CHECK_EQ(tc_pic_used(), 1);
    CHECK_EQ(tc_pic_mode(), TC_PIC_THRESHOLD);
    CHECK_EQ(ink(72, 56), 1); CHECK_EQ(ink(73, 56), 1); CHECK_EQ(ink(74, 57), 1); CHECK_EQ(ink(88, 56), 0); CHECK_EQ(ink(71, 56), 1);
    tc_pic_mode_step(1);
    CHECK_EQ(tc_pic_mode(), TC_PIC_TONES);
    frames(12, 0);
    CHECK_EQ(ink(72, 56) + ink(73, 56) + ink(72, 57) + ink(73, 57), 3);
    CHECK_EQ(ink(88, 56), 0);
    chip8_reset();
    CHECK_EQ(c8.two_planes, 0);
}

static int run_audio(int n, uint32_t buttons) {
    static int16_t pcm[368];
    int peak = 0;
    for (int i = 0; i < n; i++) {
        frames(1, buttons);
        tc_audio_render(pcm, 368);
        int p = tc_audio_peak();
        if (p > peak) peak = p;
    }
    return peak;
}

static void test_sound(void) {
    static const uint8_t beep[] = { 0x60, 0x08, 0xF0, 0x18, 0x12, 0x04 };
    start(beep, sizeof beep, 0);
    CHECK_EQ(run_audio(2, 0) > 0, 1);
    static const uint8_t quiet[] = { 0x12, 0x00 };
    start(quiet, sizeof quiet, 0);
    run_audio(20, 0);
    CHECK_EQ(run_audio(3, 0), 0);
}

static void test_sound_stops(void) {
    static const uint8_t long_beep[] = { 0x60, 0xFF, 0xF0, 0x18, 0x12, 0x04 };
    start(long_beep, sizeof long_beep, 0);
    CHECK_EQ(run_audio(3, 0) > 0, 1);
    c8.st = 0;
    run_audio(8, 0);
    CHECK_EQ(run_audio(3, 0), 0);
    start(long_beep, sizeof long_beep, 0);
    CHECK_EQ(run_audio(3, 0) > 0, 1);
    run_audio(1, TC_BTN_START);
    run_audio(8, 0);
    CHECK_EQ(run_audio(3, 0), 0);
    run_audio(1, TC_BTN_START);
    CHECK_EQ(run_audio(3, 0) > 0, 1);
}

static int region_equal(const uint8_t *a, const uint8_t *b, int rows) {
    for (int y = 0; y < rows; y++)
        if (memcmp(a + y * tc_phys_stride(), b + y * tc_phys_stride(), tc_phys_stride())) return 0;
    return 1;
}

static void test_fault_and_empty(void) {
    static const uint8_t bad[] = { 0x5A, 0xB1 };
    start(bad, sizeof bad, 0);
    frames(2, 0);
    CHECK_EQ(c8.halted, 2);
    CHECK_EQ(c8.fault_op, 0x5AB1); CHECK_EQ(c8.fault_pc, 0x200);
    char h[5] = { 0 };
    c8_hex4(h, 0x5AB1); CHECK_EQ(strcmp(h, "5AB1"), 0);
    c8_hex4(h, 0x0200); CHECK_EQ(strcmp(h, "0200"), 0);
    static uint8_t got[56 * T_PHYS_STRIDE];
    memcpy(got, tc_screen(), sizeof got);
    tc_cls(7); tc_color(0);
    tc_text("Bad opcode 5AB1 at 0200", 8, 4);
    static uint8_t want[T_PHYS_BYTES];
    tc_present(want);
    CHECK_EQ(region_equal(got, want, 56), 1);
    int text_paper = 0;
    for (int x = 0; x < 400; x++) text_paper += !ink(x, 6);
    CHECK_EQ(text_paper > 0, 1);
}

static void test_cart_buffer(void) {
    enum { CAP = C8_HDR + C8_ROM_MAX };
    CHECK_EQ(chip8_cart_buffer(CAP + 1) == 0, 1);
    CHECK_EQ(chip8_cart_start(CAP + 1), -1);
    uint8_t *b = chip8_cart_buffer(CAP);
    CHECK_EQ(b != 0, 1);
    static const uint8_t body[] = { C8_HDR_VER, C8_CHIP8, 0, 0, 3, 0, 4, 6, 2, 8, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x70, 0x01, 0x12, 0x00 };
    memcpy(chip8_cart_buffer(sizeof body), body, sizeof body);
    CHECK_EQ(chip8_cart_start(sizeof body), 0);
    chip8_frame(); CHECK_EQ(c8.v[0], 2);
}

int main(void) {
    tc_srand(1);
    test_keymap_pause_reset(); test_screen_placement(); test_low_screen(); test_two_planes(); test_sound(); test_sound_stops();
    test_fault_and_empty(); test_cart_buffer();
    printf(failures ? "test_prog: %d FAILED\n" : "test_prog: all passed\n", failures);
    return failures != 0;
}
