/* 48K machine. ULA delays on 0x4000..0x7FFF start at T-state 14335 (192 lines of 128 T, pattern 6 5 4 3 2 1 0 0). Internal cycles and ports have no delay. */
#include "zx.h"

zx_t zx;

static int contention(int32_t t) {
    int32_t u = t - 14335;
    if (u < 0 || u >= 192 * 224) return 0;
    u %= 224;
    return u < 128 && (u & 7) < 6 ? 6 - (u & 7) : 0;
}
static void touch(uint16_t a) { if (a < 0x5B00) zx.scr_dirty = 1; }
uint8_t zx_fetch(uint16_t a) {
    if ((a & 0xC000) == 0x4000) cpu.t += contention(cpu.t);
    cpu.t += 4;
    return zx.mem[a];
}
uint8_t zx_rd(uint16_t a) {
    if ((a & 0xC000) == 0x4000) cpu.t += contention(cpu.t);
    cpu.t += 3;
    return zx.mem[a];
}
void zx_wr(uint16_t a, uint8_t v) {
    if (a >= 0x4000) {
        if (a < 0x8000) cpu.t += contention(cpu.t);
        touch(a);
        zx.mem[a] = v;
    }
    cpu.t += 3;
}
/* The byte that the ULA reads (0xFF when idle). Order in each 8 T-states: bitmap x, attribute x, bitmap x+1, attribute x+1. */
static uint8_t floating_bus(void) {
    int32_t u = cpu.t - 1 - 14336;
    if (u < 0 || u >= 192 * 224 || (u % 224) >= 128) return 0xFF;
    int line = u / 224, c = u % 224, x = (c >> 3) * 2, ph = c & 7;
    if (ph > 3) return 0xFF;
    if (ph & 1) return zx.mem[0x5800 + (line >> 3) * 32 + x + (ph >> 1)];
    return zx.mem[0x4000 | (line & 0xC0) << 5 | (line & 7) << 8 | (line & 0x38) << 2 | (x + (ph >> 1))];
}
uint8_t zx_in(uint16_t port) {
    cpu.t += 4;
    if (!(port & 1)) {
        uint8_t r = 0, rows = (uint8_t)(port >> 8);
        for (int i = 0; i < 8; i++) if (!(rows >> i & 1)) r |= zx.keys[i];
        return (uint8_t)(~r & 0x1F) | 0xA0 | (uint8_t)(zx.ear_in << 6);
    }
    if (!(port & 0x20)) return zx.kemp;
    return floating_bus();
}
void zx_out(uint16_t port, uint8_t v) {
    cpu.t += 4;
    if (port & 1) return;
    zx.border = v & 7;
    uint8_t e = v >> 4 & 1;
    if (e != zx.ear_out) {
        zx.ear_out = e;
        if (zx.edges < 256) zx.edge_t[zx.edges++] = (uint32_t)cpu.t;
    }
}
void zx_begin_slice(void) { zx.edges = 0; }
/* fast: skip the 1.6 s ROM RAM test and start at 0x11EF (RAM-DONE) with the register values that the test leaves on a 48K machine. */
void zx_init(const uint8_t *rom, int fast) {
    uint8_t *m = (uint8_t *)&zx;
    for (unsigned i = 0; i < sizeof zx; i++) m[i] = 0;
    for (int i = 0; i < ZX_ROM_SIZE; i++) zx.mem[i] = rom[i];
    z80_reset();
    zx.border = 7; zx.scr_dirty = 1;
    if (fast) {
        cpu.pc = 0x11EF; cpu.Z_A = 0x3F; cpu.Z_F = 0x68; cpu.Z_BC = 0x00FF; cpu.Z_DE = 0xFFFF; cpu.Z_HL = 0; cpu.sp = 0xFFFF; cpu.i = 0x3F; cpu.r = 0x18;
    }
}
void zx_run(int tstates) {
    int32_t left = tstates;
    while (left > 0) {
        if (cpu.pc == 0x0556 && zx_tape_trap()) continue;
        int32_t before = cpu.t;
        z80_step();
        if (cpu.t >= ZX_FRAME_T) {
            cpu.t -= ZX_FRAME_T;
            left -= ZX_FRAME_T - before + cpu.t;
            zx.frames++;
            if (!(zx.frames & 15)) { zx.flash ^= 1; zx.scr_dirty = 1; }
        } else left -= cpu.t - before;
        if (cpu.t < 32) z80_irq();
    }
}
