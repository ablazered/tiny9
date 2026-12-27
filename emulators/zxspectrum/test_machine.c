/* Tests of the ZX Spectrum machine that run without a ROM. */
#include <stdio.h>
#include <string.h>
#include "zx.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
static uint8_t rom[16384];
static void boot(void) { zx_init(rom, 0); }
static int one(uint16_t addr, const uint8_t *code, int n, int32_t t0) {
    memcpy(zx.mem + addr, code, (size_t)n);
    cpu.pc = addr; cpu.t = t0;
    z80_step();
    return cpu.t - t0;
}
static void contention(void) {
    boot();
    static const uint8_t ld[] = { 0x3A, 0x00, 0x40 };
    CHECK(one(0x8000, ld, 3, 0) == 13, "LD A,(nn) outside the display time");
    CHECK(one(0x8000, ld, 3, 14000) == 13, "no delay before the first line");
    CHECK(one(0x8000, ld, 3, 14335) == 13 + 4, "the read of 0x4000 at 14335+10 waits 4 T (pattern 6 5 4 3 2 1 0 0)");
    CHECK(one(0x8000, ld, 3, 14335 + 128) == 13, "the border part of the line has no delay");
    static const uint8_t nop[] = { 0x00 };
    CHECK(one(0x4000, nop, 1, 14335) == 4 + 6, "an opcode fetch from 0x4000 at 14335 waits 6 T");
    CHECK(one(0x4000, nop, 1, 14335 + 128) == 4, "no delay in the 96 T-states of the border part of a line");
    CHECK(one(0x4000, nop, 1, 14335 + 224) == 4 + 6, "the next line repeats the pattern");
    CHECK(one(0x8000, nop, 1, 14335) == 4, "uncontended RAM is never delayed");
}
static void ports(void) {
    boot();
    static const uint8_t in_fd[] = { 0xDB, 0xFE }, in_ff[] = { 0xDB, 0xFF }, in_1f[] = { 0xDB, 0x1F };
    cpu.Z_A = 0xFD; zx.keys[1] = 4;
    one(0x8000, in_fd, 2, 0);
    CHECK(cpu.Z_A == 0xBB, "keyboard row 1: D pressed reads %02X, expected BB", cpu.Z_A);
    cpu.Z_A = 0xFE; zx.keys[1] = 4;
    one(0x8000, in_fd, 2, 0);
    CHECK(cpu.Z_A == 0xBF, "other row: nothing pressed reads %02X, expected BF", cpu.Z_A);
    memset(zx.keys, 0, sizeof zx.keys);
    cpu.Z_A = 0x00; zx.keys[0] = 1; zx.keys[7] = 2;
    one(0x8000, in_fd, 2, 0);
    CHECK((cpu.Z_A & 0x1F) == 0x1C, "rows merged: %02X", cpu.Z_A);
    zx.kemp = 0x11; cpu.Z_A = 0;
    one(0x8000, in_1f, 2, 0);
    CHECK(cpu.Z_A == 0x11, "Kempston reads %02X", cpu.Z_A);
    zx.mem[0x4000] = 0xAA; zx.mem[0x5800] = 0x47;
    cpu.Z_A = 0; one(0x8000, in_ff, 2, 14326);
    CHECK(cpu.Z_A == 0xAA, "floating bus at the first fetch of a line: bitmap byte, got %02X", cpu.Z_A);
    cpu.Z_A = 0; one(0x8000, in_ff, 2, 14327);
    CHECK(cpu.Z_A == 0x47, "floating bus at the next T-state: attribute byte, got %02X", cpu.Z_A);
    zx.mem[0x4001] = 0xBB; zx.mem[0x5801] = 0x58; zx.mem[0x4002] = 0xCC; zx.mem[0x5802] = 0x69; zx.mem[0x4100] = 0xDD; zx.mem[0x5820] = 0x7A;
    cpu.Z_A = 0; one(0x8000, in_ff, 2, 14328);
    CHECK(cpu.Z_A == 0xBB, "floating bus, third T-state of the group: bitmap byte x+1, got %02X", cpu.Z_A);
    cpu.Z_A = 0; one(0x8000, in_ff, 2, 14329);
    CHECK(cpu.Z_A == 0x58, "floating bus, fourth T-state of the group: attribute byte x+1, got %02X", cpu.Z_A);
    cpu.Z_A = 0; one(0x8000, in_ff, 2, 14330);
    CHECK(cpu.Z_A == 0xFF, "floating bus while the ULA is idle, got %02X", cpu.Z_A);
    cpu.Z_A = 0; one(0x8000, in_ff, 2, 14326 + 8);
    CHECK(cpu.Z_A == 0xCC, "floating bus, next group of 8 T-states: bitmap byte 2, got %02X", cpu.Z_A);
    cpu.Z_A = 0; one(0x8000, in_ff, 2, 14327 + 8);
    CHECK(cpu.Z_A == 0x69, "floating bus, next group: attribute byte 2, got %02X", cpu.Z_A);
    cpu.Z_A = 0; one(0x8000, in_ff, 2, 14326 + 224);
    CHECK(cpu.Z_A == 0xDD, "floating bus, line 1: bitmap row address 0x4100, got %02X", cpu.Z_A);
    cpu.Z_A = 0; one(0x8000, in_ff, 2, 14327 + 224 * 8);
    CHECK(cpu.Z_A == 0x7A, "floating bus, line 8: attribute row 1 (0x5820), got %02X", cpu.Z_A);
}
static void beeper(void) {
    boot();
    static const uint8_t out_fe[] = { 0xD3, 0xFE };
    zx_begin_slice();
    for (int i = 0; i < 6; i++) { cpu.Z_A = (uint8_t)(i & 1 ? 0 : 0x10 | 1); one(0x8000, out_fe, 2, 1000 + i * 3977); }
    CHECK(zx.edges == 6 && zx.border == 0, "6 EAR changes recorded, got %d", zx.edges);
    CHECK(zx_beeper_hz() > 430 && zx_beeper_hz() < 460, "3977 T half period is about 440 Hz, got %d", zx_beeper_hz());
    zx.edges = 2;
    CHECK(zx_beeper_hz() == 0, "two changes are a click, not a tone");
}
static void tape(void) {
    boot();
    static const uint8_t tap[] = { 4, 0, 0x00, 1, 2, 3,   6, 0, 0xFF, 9, 8, 7, 6, 0xFF, 5, 0, 0xFF, 1, 2, 3, 0 };
    zx_tape_set(tap, sizeof tap);
    CHECK(zx_tape_left() == 3, "three blocks");
    static const uint8_t call[] = { 0xCD, 0x56, 0x05 };
    memcpy(zx.mem + 0x8000, call, 3);
    cpu.pc = 0x8000; cpu.sp = 0xF000; cpu.Z_A = 0xFF; cpu.Z_F = 1; cpu.Z_DE = 4; cpu.ix = 0x9000;
    z80_step();
    CHECK(cpu.pc == 0x0556 && zx_tape_trap() == 1, "the trap answers at LD-BYTES");
    CHECK(cpu.pc == 0x8003 && (cpu.Z_F & 1) && cpu.ix == 0x9004 && cpu.Z_DE == 0, "returns to the caller, carry set, IX advanced, DE 0");
    CHECK(zx.mem[0x9000] == 9 && zx.mem[0x9003] == 6, "data copied after the flag byte");
    CHECK(zx_tape_left() == 1, "the header block was skipped and the data block used");
    cpu.pc = 0x0556; cpu.sp = 0xF000 - 2; zx.mem[0xEFFE] = 0x00; zx.mem[0xEFFF] = 0x80; cpu.Z_A = 0xFF; cpu.Z_F = 1; cpu.Z_DE = 3; cpu.ix = 0x9000;
    zx_tape_trap();
    CHECK(!(cpu.Z_F & 1), "a block with a wrong parity byte: carry reset (tape loading error)");
    cpu.pc = 0x0556; cpu.sp = 0xF000 - 2; cpu.Z_A = 0xFF; cpu.Z_F = 1;
    zx_tape_trap();
    CHECK(!(cpu.Z_F & 1), "end of tape: carry reset (tape loading error)");
    zx_tape_set(tap, sizeof tap); cpu.Z_A = 0; cpu.Z_DE = 1; cpu.ix = 0x9100; cpu.pc = 0x0556; zx_tape_trap();
    CHECK(!(cpu.Z_F & 1), "a block longer than DE is a parity error, like the ROM's");
}
static void snapshots(void) {
    static uint8_t sna[27 + 49152];
    memset(sna, 0, sizeof sna);
    sna[0] = 0x3F; sna[19] = 4; sna[21] = 0x55; sna[22] = 0xAA; sna[23] = 0x00; sna[24] = 0x80; sna[25] = 1; sna[26] = 2;
    sna[27 + 0x8000 - 0x4000] = 0x34; sna[27 + 0x8001 - 0x4000] = 0x12;
    boot();
    CHECK(zx_load_sna(sna, sizeof sna) == 0 && cpu.pc == 0x1234 && cpu.sp == 0x8002 && cpu.Z_A == 0xAA && cpu.Z_F == 0x55 && cpu.iff1 && cpu.im == 1 && zx.border == 2 && cpu.i == 0x3F, "sna registers");
    CHECK(zx_load_sna(sna, 100) == -1, "short sna refused");
    static uint8_t z[30 + 5000];
    memset(z, 0, sizeof z);
    z[0] = 0x11; z[1] = 0x22; z[6] = 0x00; z[7] = 0x90; z[8] = 0x00; z[9] = 0xF0; z[12] = 0x20 | 0x04; z[27] = z[28] = 1; z[29] = 1;
    static const uint8_t body[] = { 1, 2, 0xED, 0xED, 5, 7, 3 };
    memcpy(z + 30, body, sizeof body);
    boot();
    int r = zx_load_z80(z, 30 + sizeof body);
    CHECK(r == -1, "v1 .z80 that does not fill 48 KB is refused");
    static uint8_t full[30 + 49152 + 4];
    memcpy(full, z, 30); full[12] = 0x04;
    for (int i = 0; i < 49152; i++) full[30 + i] = (uint8_t)(i * 7);
    CHECK(zx_load_z80(full, 30 + 49152) == 0 && cpu.pc == 0x9000 && cpu.Z_A == 0x11 && zx.mem[0x4000 + 100] == (uint8_t)(100 * 7) && zx.border == 2, "v1 .z80 uncompressed");
    static uint8_t v3[30 + 2 + 54 + 3 * (3 + 16384)];
    memset(v3, 0, sizeof v3);
    v3[8] = 0x00; v3[9] = 0xE0; v3[30] = 54; v3[32] = 0x00; v3[33] = 0xA0; v3[34] = 0;
    uint8_t *p = v3 + 32 + 54;
    for (int pg = 0; pg < 3; pg++) { p[0] = 0xFF; p[1] = 0xFF; p[2] = (uint8_t)(pg == 0 ? 8 : pg == 1 ? 4 : 5); memset(p + 3, 0x10 + pg, 16384); p += 3 + 16384; }
    CHECK(zx_load_z80(v3, sizeof v3) == 0 && cpu.pc == 0xA000 && zx.mem[0x4000] == 0x10 && zx.mem[0x8000] == 0x11 && zx.mem[0xC000] == 0x12, "v3 .z80 pages 8 4 5 land at 4000 8000 C000");
    v3[34] = 4;
    CHECK(zx_load_z80(v3, sizeof v3) == -1, "a 128K .z80 is refused");
}
static void flash(void) {
    boot();
    zx.flash = 0; zx.frames = 0;
    while (zx.frames < 15) zx_run(100);
    CHECK(zx.flash == 0, "FLASH phase unchanged after 15 frames");
    while (zx.frames < 16) zx_run(100);
    CHECK(zx.flash == 1 && zx.scr_dirty, "FLASH phase toggles at frame 16 and marks the screen dirty");
    while (zx.frames < 31) zx_run(100);
    CHECK(zx.flash == 1, "FLASH phase holds for 16 frames");
    while (zx.frames < 32) zx_run(100);
    CHECK(zx.flash == 0, "FLASH is back at frame 32");
}
int main(void) {
    contention(); ports(); beeper(); tape(); snapshots(); flash();
    printf(fails ? "test_machine: %d FAILED\n" : "test_machine: all passed\n", fails);
    return fails != 0;
}
