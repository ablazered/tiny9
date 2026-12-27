/* Compares this Z80 core with superzazu/z80 (MIT, fetched by test_z80.sh) on random instructions. Usage: test_z80_diff [count] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../common/z80.h"
#include "z80ref.h"

static uint8_t mem[65536], rmem[65536];
static uint8_t last_out_v; static uint16_t last_out_p;
uint8_t zx_rd(uint16_t a) { cpu.t += 3; return mem[a]; }
void zx_wr(uint16_t a, uint8_t v) { cpu.t += 3; mem[a] = v; }
uint8_t zx_fetch(uint16_t a) { cpu.t += 4; return mem[a]; }
uint8_t zx_in(uint16_t p) { cpu.t += 4; return (uint8_t)((p & 0xFF) * 37 + 11); }
void zx_out(uint16_t p, uint8_t v) { cpu.t += 4; last_out_p = p & 0xFF; last_out_v = v; }
static uint8_t r_rd(void *u, uint16_t a) { (void)u; return rmem[a]; }
static void r_wr(void *u, uint16_t a, uint8_t v) { (void)u; rmem[a] = v; }
static uint8_t r_in(z80 *z, uint8_t p) { (void)z; return (uint8_t)(p * 37 + 11); }
static uint8_t r_out_v; static uint16_t r_out_p;
static void r_out(z80 *z, uint8_t p, uint8_t v) { (void)z; r_out_p = p; r_out_v = v; }

static uint32_t rs = 12345;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }

int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 200000, bad = 0;
    z80 ref;
    for (long it = 0; it < n; it++) {
        for (int i = 0; i < 65536; i += 4) { uint32_t v = rnd(); memcpy(mem + i, &v, 4); }
        int prefixed = (int)(rnd() % 4);
        uint8_t seq[4] = { (uint8_t)rnd(), (uint8_t)rnd(), (uint8_t)rnd(), (uint8_t)rnd() };
        if (prefixed == 1) seq[0] = 0xCB; else if (prefixed == 2) seq[0] = 0xED; else if (prefixed == 3) seq[0] = rnd() & 1 ? 0xDD : 0xFD;
        if (prefixed == 3 && (rnd() & 3) == 0) seq[1] = 0xCB;
        if (seq[0] == 0x76 || seq[0] == 0xF3 || seq[0] == 0xFB) seq[0] = 0x00;
        if (seq[0] == 0xDD || seq[0] == 0xFD) { while (seq[1] == 0xDD || seq[1] == 0xFD || seq[1] == 0xED || seq[1] == 0x76) seq[1] = (uint8_t)rnd(); }
        if (seq[0] == 0xED) {
            static const uint8_t OK[] = { 0x42, 0x4A, 0x52, 0x5A, 0x62, 0x6A, 0x72, 0x7A, 0x43, 0x4B, 0x53, 0x5B, 0x63, 0x6B, 0x73, 0x7B, 0x44, 0x45, 0x4D,
                                          0x46, 0x56, 0x5E, 0x47, 0x4F, 0x67, 0x6F, 0xA0, 0xA1, 0xA8, 0xA9, 0xB0, 0xB1, 0xB8, 0xB9 };
            int found = 0;
            for (unsigned k = 0; k < sizeof OK; k++) found |= OK[k] == seq[1];
            if (!found) seq[0] = 0x00;
        }
        uint16_t pc = (uint16_t)(rnd() & 0x7FFF) + 0x1000;
        uint16_t sp = (uint16_t)(rnd() | 0x8000);
        memcpy(mem + pc, seq, 4);
        memcpy(rmem, mem, sizeof mem);
        z80_reset();
        for (int i = 0; i < 8; i++) { cpu.m.b[i] = (uint8_t)rnd(); cpu.x.b[i] = (uint8_t)rnd(); }
        cpu.ix = (uint16_t)rnd(); cpu.iy = (uint16_t)rnd(); cpu.i = (uint8_t)rnd(); cpu.r = (uint8_t)rnd() & 0x7F;
        cpu.iff1 = cpu.iff2 = (uint8_t)(rnd() & 1); cpu.pc = pc; cpu.sp = sp; cpu.t = 0;
        z80_init(&ref);
        ref.read_byte = r_rd; ref.write_byte = r_wr; ref.port_in = r_in; ref.port_out = r_out;
        ref.a = cpu.Z_A; ref.b = cpu.m.b[1]; ref.c = cpu.m.b[0]; ref.d = cpu.m.b[3]; ref.e = cpu.m.b[2]; ref.h = cpu.m.b[5]; ref.l = cpu.m.b[4];
        uint8_t f = cpu.Z_F;
        ref.sf = f >> 7 & 1; ref.zf = f >> 6 & 1; ref.yf = f >> 5 & 1; ref.hf = f >> 4 & 1; ref.xf = f >> 3 & 1; ref.pf = f >> 2 & 1; ref.nf = f >> 1 & 1; ref.cf = f & 1;
        ref.a_ = cpu.x.b[6]; ref.f_ = cpu.x.b[7]; ref.b_ = cpu.x.b[1]; ref.c_ = cpu.x.b[0]; ref.d_ = cpu.x.b[3]; ref.e_ = cpu.x.b[2]; ref.h_ = cpu.x.b[5]; ref.l_ = cpu.x.b[4];
        ref.ix = cpu.ix; ref.iy = cpu.iy; ref.i = cpu.i; ref.r = cpu.r; ref.iff1 = cpu.iff1; ref.iff2 = cpu.iff2; ref.pc = pc; ref.sp = sp; ref.cyc = 0;
        r_out_p = 0xFFFF; last_out_p = 0xFFFF;
        z80_step(); z80_step_ref(&ref);
        uint8_t rf = (uint8_t)(ref.sf << 7 | ref.zf << 6 | ref.yf << 5 | ref.hf << 4 | ref.xf << 3 | ref.pf << 2 | ref.nf << 1 | ref.cf);
        int ok = cpu.Z_A == ref.a && cpu.Z_F == rf && cpu.m.b[1] == ref.b && cpu.m.b[0] == ref.c && cpu.m.b[3] == ref.d && cpu.m.b[2] == ref.e &&
                 cpu.m.b[5] == ref.h && cpu.m.b[4] == ref.l && cpu.x.b[6] == ref.a_ && cpu.x.b[7] == ref.f_ && cpu.x.b[1] == ref.b_ && cpu.x.b[0] == ref.c_ &&
                 cpu.x.b[3] == ref.d_ && cpu.x.b[2] == ref.e_ && cpu.x.b[5] == ref.h_ && cpu.x.b[4] == ref.l_ &&
                 cpu.ix == ref.ix && cpu.iy == ref.iy && cpu.sp == ref.sp && cpu.pc == ref.pc && cpu.i == ref.i && (cpu.r & 0x7F) == (ref.r & 0x7F) &&
                 cpu.iff1 == ref.iff1 && cpu.iff2 == ref.iff2 && (uint64_t)cpu.t == ref.cyc && !memcmp(mem, rmem, sizeof mem) &&
                 last_out_p == r_out_p && (last_out_p == 0xFFFF || last_out_v == r_out_v);
        if (!ok && bad++ < 25)
            printf("MISMATCH %02X %02X %02X %02X: A %02X/%02X F %02X/%02X pc %04X/%04X sp %04X/%04X t %d/%lu\n", seq[0], seq[1], seq[2], seq[3],
                   cpu.Z_A, ref.a, cpu.Z_F, rf, cpu.pc, ref.pc, cpu.sp, ref.sp, cpu.t, ref.cyc);
    }
    printf("z80 differential: %ld instructions, %ld mismatches\n", n, bad);
    return bad != 0;
}
