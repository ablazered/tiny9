#include <stdio.h>
#include <string.h>
#include "chip8.h"
#include "tc.h"

static int failures;
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

#define CHECK_EQ(a, b) do { long va_ = (long)(a), vb_ = (long)(b); if (va_ != vb_) { failures++; \
    printf("FAIL %s:%d: %s == %s (%ld vs %ld)\n", __FILE__, __LINE__, #a, #b, va_, vb_); } } while (0)

static uint8_t rom[512];
static uint32_t rom_len;

static void run(const uint16_t *ops, int n, int flags, int steps) {
    for (int k = 0; k < n; k++) { rom[2 * k] = (uint8_t)(ops[k] >> 8); rom[2 * k + 1] = (uint8_t)ops[k]; }
    rom_len = (uint32_t)(2 * n);
    chip8_quirks q = chip8_defaults(C8_XOCHIP);
    q.flags = (uint16_t)flags;
    chip8_load(rom, rom_len, &q);
    for (int k = 0; k < steps; k++) chip8_step();
}
#define RUN(flags, steps, ...) do { const uint16_t o_[] = { __VA_ARGS__ }; run(o_, (int)(sizeof o_ / 2), flags, steps); } while (0)
#define V(n) c8.v[n]
#define PX(x, y) (c8.px[(y) * (c8.hires ? 128 : 64) + (x)])

static void test_arith(void) {
    RUN(0, 3, 0x60FF, 0x6102, 0x8014);
    CHECK_EQ(V(0), 1); CHECK_EQ(V(15), 1);
    RUN(0, 3, 0x6001, 0x6102, 0x8015);
    CHECK_EQ(V(0), 255); CHECK_EQ(V(15), 0);
    RUN(0, 3, 0x6005, 0x6102, 0x8015);
    CHECK_EQ(V(0), 3); CHECK_EQ(V(15), 1);
    RUN(0, 3, 0x6005, 0x6102, 0x8017);
    CHECK_EQ(V(0), 253); CHECK_EQ(V(15), 0);
    RUN(0, 2, 0x6EFF, 0x7E02);
    CHECK_EQ(V(14), 1); CHECK_EQ(V(15), 0);
    RUN(0, 3, 0x6F01, 0x6101, 0x8F14);
    CHECK_EQ(V(15), 0);
    RUN(0, 3, 0x60F0, 0x610F, 0x8011); CHECK_EQ(V(0), 0xFF);
    RUN(0, 3, 0x60F0, 0x610F, 0x8012); CHECK_EQ(V(0), 0x00);
    RUN(0, 3, 0x60F0, 0x61FF, 0x8013); CHECK_EQ(V(0), 0x0F);
    RUN(C8_Q_LOGIC_VF0, 4, 0x6F01, 0x6001, 0x6103, 0x8011); CHECK_EQ(V(15), 0);
    RUN(0, 4, 0x6F01, 0x6001, 0x6103, 0x8011); CHECK_EQ(V(15), 1);
}

static void test_shift(void) {
    RUN(0, 3, 0x6001, 0x6103, 0x8016);
    CHECK_EQ(V(0), 1); CHECK_EQ(V(15), 1);
    RUN(C8_Q_SHIFT_VX, 3, 0x6006, 0x6103, 0x8016);
    CHECK_EQ(V(0), 3); CHECK_EQ(V(15), 0);
    RUN(0, 3, 0x6000, 0x6181, 0x801E);
    CHECK_EQ(V(0), 2); CHECK_EQ(V(15), 1);
    RUN(C8_Q_SHIFT_VX, 3, 0x6040, 0x6101, 0x801E);
    CHECK_EQ(V(0), 0x80); CHECK_EQ(V(15), 0);
}

static void poke_op(int addr, int op) { c8.ram[addr] = (uint8_t)(op >> 8); c8.ram[addr + 1] = (uint8_t)op; }

static void test_flow(void) {
    RUN(0, 3, 0x2208, 0x6001, 0x1210, 0, 0x6102, 0x00EE);
    CHECK_EQ(V(1), 2); CHECK_EQ(c8.pc, 0x202); CHECK_EQ(c8.sp, 0);
    RUN(0, 2, 0x6005, 0x3005); CHECK_EQ(c8.pc, 0x206);
    RUN(0, 2, 0x6005, 0x4005); CHECK_EQ(c8.pc, 0x204);
    RUN(0, 3, 0x6005, 0x6105, 0x5010); CHECK_EQ(c8.pc, 0x208);
    RUN(0, 3, 0x6005, 0x6106, 0x9010); CHECK_EQ(c8.pc, 0x208);
    RUN(0, 1, 0x3000, 0xF000); CHECK_EQ(c8.pc, 0x206);
    RUN(0, 2, 0x6003, 0xB300); CHECK_EQ(c8.pc, 0x303);
    RUN(C8_Q_JUMP_VX, 2, 0x6203, 0xB200); CHECK_EQ(c8.pc, 0x203);
}

static void test_memory(void) {
    RUN(0, 3, 0x607B, 0xA300, 0xF033);
    CHECK_EQ(c8.ram[0x300], 1); CHECK_EQ(c8.ram[0x301], 2); CHECK_EQ(c8.ram[0x302], 3);
    RUN(0, 4, 0x6011, 0x6122, 0xA300, 0xF155);
    CHECK_EQ(c8.ram[0x300], 0x11); CHECK_EQ(c8.ram[0x301], 0x22); CHECK_EQ(c8.i, 0x302);
    RUN(C8_Q_KEEP_I, 4, 0x6011, 0x6122, 0xA300, 0xF155); CHECK_EQ(c8.i, 0x300);
    RUN(0, 1, 0xA300); c8.ram[0x300] = 7; c8.ram[0x301] = 8; poke_op(0x202, 0xF165); chip8_step();
    CHECK_EQ(V(0), 7); CHECK_EQ(V(1), 8); CHECK_EQ(c8.i, 0x302);
    RUN(0, 5, 0x6001, 0x6102, 0x6203, 0xA300, 0x5022);
    CHECK_EQ(c8.ram[0x300], 1); CHECK_EQ(c8.ram[0x301], 2); CHECK_EQ(c8.ram[0x302], 3);
    RUN(0, 5, 0x6001, 0x6102, 0x6203, 0xA300, 0x5202);
    CHECK_EQ(c8.ram[0x300], 3); CHECK_EQ(c8.ram[0x302], 1);
    RUN(0, 1, 0xA300); c8.ram[0x300] = 9; c8.ram[0x301] = 8; poke_op(0x202, 0x5213); chip8_step();
    CHECK_EQ(V(2), 9); CHECK_EQ(V(1), 8);
    RUN(0, 2, 0x600A, 0xF029); CHECK_EQ(c8.i, 50);
    RUN(0, 2, 0x6001, 0xF030); CHECK_EQ(c8.i, 90);
    RUN(0, 1, 0xF000, 0x1234); CHECK_EQ(c8.i, 0x1234); CHECK_EQ(c8.pc, 0x204);
    RUN(0, 3, 0x6002, 0xA300, 0xF01E); CHECK_EQ(c8.i, 0x302);
}

static void test_draw(void) {
    RUN(0, 4, 0x6000, 0xA000, 0xD005, 0xD005);
    CHECK_EQ(V(15), 1); CHECK_EQ(PX(0, 0), 0); CHECK_EQ(PX(1, 0), 0);
    RUN(0, 3, 0x6000, 0xA000, 0xD005);
    CHECK_EQ(V(15), 0); CHECK_EQ(PX(0, 0), 1); CHECK_EQ(PX(3, 0), 1); CHECK_EQ(PX(4, 0), 0);
    CHECK_EQ(PX(1, 1), 0); CHECK_EQ(PX(3, 1), 1); CHECK_EQ(PX(0, 4), 1);
    RUN(0, 4, 0x603E, 0x6100, 0xA000, 0xD015);
    CHECK_EQ(PX(62, 0), 1); CHECK_EQ(PX(63, 0), 1); CHECK_EQ(PX(0, 0), 1); CHECK_EQ(PX(1, 0), 1);
    RUN(C8_Q_CLIP, 4, 0x603E, 0x6100, 0xA000, 0xD015);
    CHECK_EQ(PX(63, 0), 1); CHECK_EQ(PX(0, 0), 0); CHECK_EQ(PX(1, 0), 0);
    RUN(0, 4, 0x6040, 0x6120, 0xA000, 0xD015);
    CHECK_EQ(PX(0, 0), 1);
    RUN(0, 4, 0x6000, 0xA000, 0xD005, 0x00E0); CHECK_EQ(PX(0, 0), 0);
}

static void test_modes(void) {
    RUN(0, 1, 0x00FF); CHECK_EQ(c8.hires, 1);
    RUN(0, 4, 0x00FF, 0x6000, 0xA000, 0xD000);
    CHECK_EQ(PX(0, 0), 1); CHECK_EQ(PX(3, 0), 1); CHECK_EQ(PX(4, 0), 0); CHECK_EQ(PX(8, 0), 1); CHECK_EQ(PX(11, 0), 1);
    CHECK_EQ(c8.px[64 * 128 - 1], 0);
    RUN(0, 4, 0x00FF, 0xA000, 0xD005, 0x00C2);
    CHECK_EQ(PX(0, 0), 0); CHECK_EQ(PX(0, 1), 0); CHECK_EQ(PX(0, 2), 1); CHECK_EQ(PX(1, 3), 0); CHECK_EQ(PX(0, 3), 1);
    RUN(0, 5, 0x00FF, 0x6102, 0xA000, 0xD015, 0x00D1);
    CHECK_EQ(PX(0, 1), 1); CHECK_EQ(PX(1, 1), 1); CHECK_EQ(PX(0, 2), 1); CHECK_EQ(PX(1, 2), 0); CHECK_EQ(PX(0, 5), 1); CHECK_EQ(PX(0, 6), 0);
    RUN(0, 4, 0x00FF, 0xA000, 0xD005, 0x00FB);
    CHECK_EQ(PX(0, 0), 0); CHECK_EQ(PX(4, 0), 1); CHECK_EQ(PX(7, 0), 1); CHECK_EQ(PX(8, 0), 0);
    RUN(0, 6, 0x00FF, 0x6008, 0x6100, 0xA000, 0xD015, 0x00FC);
    CHECK_EQ(PX(4, 0), 1); CHECK_EQ(PX(7, 0), 1); CHECK_EQ(PX(8, 0), 0);
    RUN(0, 4, 0x00FF, 0xA000, 0xD005, 0x00FE);
    CHECK_EQ(c8.hires, 0);
    for (int k = 0; k < 128 * 64; k++) CHECK_EQ(c8.px[k], 0);
    RUN(0, 1, 0x00FD); CHECK_EQ(c8.halted, 1);
}

static void test_planes(void) {
    RUN(0, 3, 0xF201, 0xA000, 0xD005); CHECK_EQ(PX(0, 0), 2);
    RUN(0, 3, 0xF301, 0xA000, 0xD005);
    CHECK_EQ(PX(0, 0), 1); CHECK_EQ(PX(2, 0), 3); CHECK_EQ(PX(3, 0), 1);
    RUN(0, 5, 0xF301, 0xA000, 0xD005, 0xF201, 0x00E0);
    CHECK_EQ(PX(0, 0), 1); CHECK_EQ(PX(2, 0), 1);
}

static void test_timers_keys(void) {
    RUN(0, 3, 0x600A, 0xF015, 0xF107);
    CHECK_EQ(c8.dt, 10); CHECK_EQ(V(1), 10); chip8_frame(); CHECK_EQ(c8.dt, 9);
    RUN(0, 2, 0x6003, 0xF018); CHECK_EQ(c8.st, 3); chip8_frame(); CHECK_EQ(c8.st, 2);
    RUN(0, 3, 0x6005, 0xE09E, 0x6101); CHECK_EQ(V(1), 1);
    run((const uint16_t[]){ 0x6005, 0xE09E, 0x6101 }, 3, 0, 0);
    chip8_set_keys(1 << 5); chip8_step(); chip8_step(); CHECK_EQ(c8.pc, 0x206); CHECK_EQ(V(1), 0);
    RUN(0, 2, 0x6005, 0xE0A1); CHECK_EQ(c8.pc, 0x206);
    RUN(0, 1, 0xF30A); CHECK_EQ(c8.wait_reg, 3);
    chip8_set_keys(1 << 7); CHECK_EQ(c8.wait_reg, 3);
    chip8_set_keys(0); CHECK_EQ(c8.wait_reg, 0xFF); CHECK_EQ(V(3), 7);
}

static void test_frame_budget(void) {
    chip8_quirks q = chip8_defaults(C8_XOCHIP);
    q.tps = 5;
    static const uint8_t spin[] = { 0x12, 0x00 };
    chip8_load(spin, 2, &q);
    chip8_frame(); CHECK_EQ(c8.pc, 0x200);
    static const uint8_t counter[] = { 0x70, 0x01, 0x12, 0x00 };
    chip8_load(counter, 4, &q);
    chip8_frame(); CHECK_EQ(V(0), 3);
    q.flags = C8_Q_VBLANK;
    static const uint8_t blank[] = { 0x70, 0x01, 0xD0, 0x05, 0x12, 0x00 };
    chip8_load(blank, 6, &q);
    chip8_frame(); CHECK_EQ(V(0), 1);
    chip8_frame(); CHECK_EQ(V(0), 2);
}

static void test_faults(void) {
    RUN(0, 1, 0x5121); CHECK_EQ(c8.halted, 2); CHECK_EQ(c8.fault_op, 0x5121);
    RUN(0, 1, 0x00EE); CHECK_EQ(c8.halted, 2);
    RUN(0, 1, 0x0123); CHECK_EQ(c8.halted, 2);
    RUN(0, 2, 0xF0FF, 0); CHECK_EQ(c8.halted, 2);
    RUN(0, 1, 0x0000); CHECK_EQ(c8.halted, 1);
    uint8_t loop[] = { 0x22, 0x00 };
    chip8_quirks q = chip8_defaults(C8_XOCHIP);
    chip8_load(loop, 2, &q);
    for (int k = 0; k < 40; k++) chip8_step();
    CHECK_EQ(c8.halted, 2);
}

static void test_body(void) {
    uint8_t body[C8_HDR + 4] = { C8_HDR_VER, C8_SCHIP, C8_Q_CLIP | C8_Q_VBLANK, 0, 30, 0, 1, 2, 3, 4, 5, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0x60, 0x2A, 0x12, 0x00 };
    CHECK_EQ(chip8_load_body(body, sizeof body), 0);
    CHECK_EQ(c8.q.platform, C8_SCHIP); CHECK_EQ(c8.q.flags, C8_Q_CLIP | C8_Q_VBLANK); CHECK_EQ(c8.q.tps, 30);
    CHECK_EQ(c8.q.keys[0], 1); CHECK_EQ(c8.q.keys[5], 255);
    chip8_step(); CHECK_EQ(V(0), 0x2A);
    body[0] = 2; CHECK_EQ(chip8_load_body(body, sizeof body), -1);
    body[0] = 1; body[6] = 16; CHECK_EQ(chip8_load_body(body, sizeof body), -1);
    body[6] = 1; CHECK_EQ(chip8_load_body(body, C8_HDR), -1);
}

int main(void) {
    tc_srand(1);
    test_arith(); test_shift(); test_flow(); test_memory(); test_draw(); test_modes(); test_planes();
    test_timers_keys(); test_frame_budget(); test_faults(); test_body();
    printf(failures ? "test_ops: %d FAILED\n" : "test_ops: all passed\n", failures);
    return failures != 0;
}
