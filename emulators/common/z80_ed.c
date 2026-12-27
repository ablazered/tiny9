#include "z80_int.h"

static uint16_t adc_sbc16(int sub, uint16_t a, uint16_t b) {
    uint32_t c = cpu.Z_F & 1, r = sub ? (uint32_t)a - b - c : (uint32_t)a + b + c;
    cpu.wz = (uint16_t)(a + 1);
    uint32_t v = sub ? (a ^ b) & (a ^ r) & 0x8000 : ~(a ^ b) & (a ^ r) & 0x8000;
    cpu.Z_F = (uint8_t)(((r >> 8) & 0xA8) | ((r & 0xFFFF) ? 0 : ZF_Z) | (((a ^ b ^ r) >> 8) & ZF_H) | (v ? ZF_P : 0) | (sub ? ZF_N : 0) | ((r >> 16) & 1));
    cpu.t += 7;
    return (uint16_t)r;
}
static void neg(void) {
    uint8_t a = cpu.Z_A;
    cpu.Z_A = 0;
    alu8(2, a);
}
static void rrd_rld(int left) {
    uint8_t m = zx_rd(cpu.Z_HL), a = cpu.Z_A, n;
    cpu.t += 4;
    if (left) { n = (uint8_t)(m << 4 | (a & 15)); cpu.Z_A = (uint8_t)((a & 0xF0) | m >> 4); }
    else { n = (uint8_t)(m >> 4 | a << 4); cpu.Z_A = (uint8_t)((a & 0xF0) | (m & 15)); }
    zx_wr(cpu.Z_HL, n);
    cpu.wz = (uint16_t)(cpu.Z_HL + 1);
    cpu.Z_F = (uint8_t)((cpu.Z_F & 1) | z_szp[cpu.Z_A]);
}
static void ld_ir(int y) {
    cpu.t += 1;
    switch (y) {
    case 0: cpu.i = cpu.Z_A; break;
    case 1: cpu.r = cpu.Z_A; break;
    default: cpu.Z_A = y == 2 ? cpu.i : cpu.r; cpu.Z_F = (uint8_t)((cpu.Z_F & 1) | (z_szp[cpu.Z_A] & ~ZF_P) | (cpu.iff2 ? ZF_P : 0)); break;
    }
}
static void block(int g, int dir, int rep) {
    uint8_t v, k;
    switch (g) {
    case 0:
        v = zx_rd(cpu.Z_HL); zx_wr(cpu.Z_DE, v); cpu.t += 2;
        cpu.Z_HL = (uint16_t)(cpu.Z_HL + dir); cpu.Z_DE = (uint16_t)(cpu.Z_DE + dir); cpu.Z_BC--;
        k = (uint8_t)(v + cpu.Z_A);
        cpu.Z_F = (uint8_t)((cpu.Z_F & (ZF_S | ZF_Z | ZF_C)) | (k & 8) | (k << 4 & ZF_Y) | (cpu.Z_BC ? ZF_P : 0));
        break;
    case 1: {
        v = zx_rd(cpu.Z_HL); cpu.t += 5;
        uint8_t r = (uint8_t)(cpu.Z_A - v), h = (uint8_t)((cpu.Z_A ^ v ^ r) & ZF_H);
        cpu.Z_HL = (uint16_t)(cpu.Z_HL + dir); cpu.Z_BC--; cpu.wz = (uint16_t)(cpu.wz + dir);
        k = (uint8_t)(r - (h ? 1 : 0));
        cpu.Z_F = (uint8_t)((cpu.Z_F & 1) | (r & 0x80) | (r ? 0 : ZF_Z) | h | ZF_N | (cpu.Z_BC ? ZF_P : 0) | (k & 8) | (k << 4 & ZF_Y));
        break; }
    case 2:
        cpu.t += 1; v = zx_in(cpu.Z_BC); zx_wr(cpu.Z_HL, v);
        cpu.wz = (uint16_t)(cpu.Z_BC + dir); cpu.m.b[1]--;
        cpu.Z_HL = (uint16_t)(cpu.Z_HL + dir);
        k = (uint8_t)(cpu.m.b[0] + dir);
        goto io_flags;
    default:
        cpu.t += 1; v = zx_rd(cpu.Z_HL); cpu.m.b[1]--; zx_out(cpu.Z_BC, v);
        cpu.wz = (uint16_t)(cpu.Z_BC + dir);
        cpu.Z_HL = (uint16_t)(cpu.Z_HL + dir);
        k = cpu.m.b[4];
    io_flags: {
        unsigned s = v + k, p = (s & 7) ^ cpu.m.b[1];
        cpu.Z_F = (uint8_t)(z_szp[cpu.m.b[1]] & ~ZF_P) | (uint8_t)((v >> 6) & ZF_N) | (s > 255 ? ZF_H | ZF_C : 0) | (z_szp[p] & ZF_P);
        break; }
    }
    if (rep) {
        int again = g == 0 ? cpu.Z_BC != 0 : g == 1 ? cpu.Z_BC != 0 && !(cpu.Z_F & ZF_Z) : cpu.m.b[1] != 0;
        if (again) { cpu.pc = (uint16_t)(cpu.pc - 2); cpu.wz = (uint16_t)(cpu.pc + 1); cpu.t += 5; }
    }
}
void z80_ed(void) {
    int op = fetch_op(), x = op >> 6, y = op >> 3 & 7, z = op & 7, p = y >> 1;
    uint16_t a;
    if (x == 2) { if (y >= 4 && z < 4) block(z, y & 1 ? -1 : 1, y >= 6); return; }
    if (x != 1) return;
    switch (z) {
    case 0: { uint8_t v = zx_in(cpu.Z_BC); cpu.wz = (uint16_t)(cpu.Z_BC + 1); if (y != 6) cpu.m.b[y ^ 1] = v; cpu.Z_F = (uint8_t)((cpu.Z_F & 1) | z_szp[v]); break; }
    case 1: zx_out(cpu.Z_BC, y == 6 ? 0 : cpu.m.b[y ^ 1]); cpu.wz = (uint16_t)(cpu.Z_BC + 1); break;
    case 2: cpu.Z_HL = adc_sbc16(!(y & 1), cpu.Z_HL, *z_rp(p)); break;
    case 3:
        a = imm16(); cpu.wz = (uint16_t)(a + 1);
        if (y & 1) *z_rp(p) = rd16(a); else wr16(a, *z_rp(p));
        break;
    case 4: neg(); break;
    case 5: cpu.iff1 = cpu.iff2; cpu.pc = cpu.wz = pop16(); break;
    case 6: cpu.im = (uint8_t)((y & 3) == 2 ? 1 : (y & 3) == 3 ? 2 : 0); break;
    default: if (y < 4) ld_ir(y); else if (y < 6) rrd_rld(y == 5 ? 1 : 0); break;
    }
}
