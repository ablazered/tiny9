#include <stdio.h>
#include <string.h>
#include "chip8.h"
#include "tc.h"

static int failures;
static uint8_t save_image[TC_SAVE_SIZE];
void tc_host_save_load(uint8_t *buf, int len) { memcpy(buf, save_image, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { memcpy(save_image, buf, (size_t)len); }

#define CHECK_EQ(a, b) do { long va_ = (long)(a), vb_ = (long)(b); if (va_ != vb_) { failures++; \
    printf("FAIL %s:%d: %s == %s (%ld vs %ld)\n", __FILE__, __LINE__, #a, #b, va_, vb_); } } while (0)

static uint8_t rom[512];
static void run(const uint16_t *ops, int n, int flags, int steps) {
    for (int k = 0; k < n; k++) { rom[2 * k] = (uint8_t)(ops[k] >> 8); rom[2 * k + 1] = (uint8_t)ops[k]; }
    chip8_quirks q = chip8_defaults(C8_XOCHIP);
    q.flags = (uint16_t)flags;
    chip8_load(rom, (uint32_t)(2 * n), &q);
    for (int k = 0; k < steps; k++) chip8_step();
}
#define RUN(flags, steps, ...) do { const uint16_t o_[] = { __VA_ARGS__ }; run(o_, (int)(sizeof o_ / 2), flags, steps); } while (0)
#define V(n) c8.v[n]
#define PX(x, y) (c8.px[(y) * (c8.hires ? 128 : 64) + (x)])

static void test_flag_register_target(void) {
    RUN(0, 3, 0x6FFF, 0x6101, 0x8F14); CHECK_EQ(V(15), 1);
    RUN(0, 3, 0x6F01, 0x6102, 0x8F15); CHECK_EQ(V(15), 0);
    RUN(0, 3, 0x6F05, 0x6102, 0x8F17); CHECK_EQ(V(15), 0);
    RUN(C8_Q_SHIFT_VX, 2, 0x6F03, 0x8F16); CHECK_EQ(V(15), 1);
    RUN(C8_Q_SHIFT_VX, 2, 0x6F81, 0x8F1E); CHECK_EQ(V(15), 1);
}

static void test_logic_flag(void) {
    for (int op = 1; op <= 3; op++) {
        RUN(C8_Q_LOGIC_VF0, 4, 0x6F01, 0x6001, 0x6103, (uint16_t)(0x8010 | op)); CHECK_EQ(V(15), 0);
        RUN(0, 4, 0x6F01, 0x6001, 0x6103, (uint16_t)(0x8010 | op)); CHECK_EQ(V(15), 1);
    }
    RUN(C8_Q_LOGIC_VF0, 3, 0x6F03, 0x6101, 0x8F12); CHECK_EQ(V(15), 0);
}

static void test_sprite_start(void) {
    RUN(C8_Q_CLIP, 4, 0x6042, 0x6120, 0xA000, 0xD015);
    CHECK_EQ(PX(2, 0), 1); CHECK_EQ(PX(1, 0), 0); CHECK_EQ(PX(0, 0), 0);
    RUN(C8_Q_CLIP, 4, 0x603E, 0x611F, 0xA000, 0xD015);
    CHECK_EQ(PX(62, 31), 1); CHECK_EQ(PX(63, 31), 1); CHECK_EQ(PX(0, 31), 0); CHECK_EQ(PX(0, 0), 0);
    RUN(0, 4, 0x603E, 0x611F, 0xA000, 0xD015);
    CHECK_EQ(PX(0, 31), 1); CHECK_EQ(PX(62, 0), 1);
    RUN(C8_Q_CLIP, 5, 0x00FF, 0x6082, 0x6140, 0xA000, 0xD015);
    CHECK_EQ(PX(2, 0), 1); CHECK_EQ(PX(0, 0), 0);
}

static void test_tps_and_rom_limits(void) {
    uint8_t body[C8_HDR + 2] = { C8_HDR_VER, C8_CHIP8, 0, 0, 0, 0, 4, 6, 2, 8, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x70, 0x01 };
    CHECK_EQ(chip8_load_body(body, sizeof body), -1);
    body[4] = 1; CHECK_EQ(chip8_load_body(body, sizeof body), 0);
    chip8_frame(); CHECK_EQ(V(0), 1);
    static uint8_t big[C8_ROM_MAX + 100];
    for (uint32_t k = 0; k < sizeof big; k++) big[k] = (uint8_t)(k * 7 + 1);
    chip8_load(big, sizeof big, 0);
    CHECK_EQ(c8.ram[0x200], big[0]); CHECK_EQ(c8.ram[0xFFFF], big[C8_ROM_MAX - 1]);
    CHECK_EQ(0x200 + C8_ROM_MAX, 65536);
}

/* Test ROM: on an empty save it stores all 16 flags (VF = 0x55). On later runs it stores flag 0 only. */
static const uint16_t RPL_ROM[] = { 0xFF85, 0x3F55, 0x1210, 0x6001, 0xF075, 0x120A, 0, 0, 0x6F55, 0xFF75, 0x1214 };

static void test_rpl_flags(void) {
    memset(save_image, 0, sizeof save_image);
    tc_save_put(0, save_image, TC_SAVE_SIZE);
    run(RPL_ROM, (int)(sizeof RPL_ROM / 2), 0, 20);
    RUN(0, 1, 0xFF85); CHECK_EQ(V(15), 0);
    run(RPL_ROM, (int)(sizeof RPL_ROM / 2), 0, 20);
    run(RPL_ROM, (int)(sizeof RPL_ROM / 2), 0, 1);
    CHECK_EQ(V(0), 1); CHECK_EQ(V(15), 0x55);
}

static void test_buzz_range(void) {
    c8.audio_set = 1;
    memset(c8.pattern, 0xF0, sizeof c8.pattern);
    c8.pitch = 64; CHECK_EQ(c8_buzz_hz(), 500);
    c8.pitch = 208; CHECK_EQ(c8_buzz_hz() > 3900 && c8_buzz_hz() < 4100, 1);
    c8.pitch = 255; CHECK_EQ(c8_buzz_hz() > 7700 && c8_buzz_hz() < 8100, 1);
    c8.pitch = 0; CHECK_EQ(c8_buzz_hz() > 190 && c8_buzz_hz() < 210, 1);
}

int main(void) {
    tc_srand(1);
    test_flag_register_target(); test_logic_flag(); test_sprite_start(); test_tps_and_rom_limits();
    test_rpl_flags(); test_buzz_range();
    printf(failures ? "test_edge: %d FAILED\n" : "test_edge: all passed\n", failures);
    return failures != 0;
}
