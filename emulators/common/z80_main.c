/* Z80 unprefixed opcodes, DD/FD prefixes and interrupts. Timing follows the Zilog manual per access: zx_fetch takes 4 T, zx_rd and zx_wr take 3 T. Internal cycles are added to cpu.t. */
#include "z80_int.h"

z80_t cpu;
uint8_t z_szp[256];
uint16_t *z_hlp;
int z_pfx;

void z_init_tables(void) {
    for (int i = 0; i < 256; i++) {
        int p = 1;
        for (int b = 0; b < 8; b++) p ^= i >> b & 1;
        z_szp[i] = (uint8_t)((i & 0xA8) | (i ? 0 : ZF_Z) | (p ? ZF_P : 0));
    }
}
void z80_reset(void) {
    z_init_tables();
    uint8_t *c = (uint8_t *)&cpu;
    for (unsigned i = 0; i < sizeof cpu; i++) c[i] = 0;
    cpu.Z_A = cpu.Z_F = 0xFF; cpu.sp = 0xFFFF; cpu.m.w[0] = cpu.m.w[1] = cpu.m.w[2] = 0xFFFF;
}
uint16_t *z_rp(int p) { return p == 2 ? z_hlp : p == 3 ? &cpu.sp : &cpu.m.w[p]; }
static uint8_t *r8p(int i) { return z_pfx && (i == 4 || i == 5) ? (uint8_t *)z_hlp + ((i & 1) ^ 1) : &cpu.m.b[i ^ 1]; }
static uint8_t *r8plain(int i) { return &cpu.m.b[i ^ 1]; }
uint16_t z_ea(void) {
    if (!z_pfx) return cpu.Z_HL;
    int8_t d = (int8_t)imm8();
    cpu.t += 5;
    return cpu.wz = (uint16_t)(*z_hlp + d);
}
static int cond(int y) {
    static const uint8_t M[4] = { ZF_Z, ZF_C, ZF_P, ZF_S };
    return !!(cpu.Z_F & M[y >> 1]) == (y & 1);
}
static void jr(int taken) {
    int8_t d = (int8_t)imm8();
    if (taken) { cpu.pc = cpu.wz = (uint16_t)(cpu.pc + d); cpu.t += 5; }
}
static void daa(void) {
    unsigned a = cpu.Z_A, f = cpu.Z_F, corr = 0, c = f & 1, n = f & ZF_N, h;
    if ((f & ZF_H) || (a & 15) > 9) corr = 6;
    if (c || a > 0x99) { corr |= 0x60; c = 1; }
    h = n ? ((f & ZF_H) && (a & 15) < 6) : ((a & 15) > 9);
    a = (n ? a - corr : a + corr) & 0xFF;
    cpu.Z_A = (uint8_t)a;
    cpu.Z_F = (uint8_t)(z_szp[a] | n | (h ? ZF_H : 0) | c);
}
static void acc_ops(int y) {
    unsigned a = cpu.Z_A, f = cpu.Z_F, c = f & 1, k = f & (ZF_S | ZF_Z | ZF_P);
    switch (y) {
    case 0: cpu.Z_A = (uint8_t)(a << 1 | a >> 7); cpu.Z_F = (uint8_t)(k | (cpu.Z_A & 0x28) | (a >> 7)); break;
    case 1: cpu.Z_A = (uint8_t)(a >> 1 | a << 7); cpu.Z_F = (uint8_t)(k | (cpu.Z_A & 0x28) | (a & 1)); break;
    case 2: cpu.Z_A = (uint8_t)(a << 1 | c); cpu.Z_F = (uint8_t)(k | (cpu.Z_A & 0x28) | (a >> 7)); break;
    case 3: cpu.Z_A = (uint8_t)(a >> 1 | c << 7); cpu.Z_F = (uint8_t)(k | (cpu.Z_A & 0x28) | (a & 1)); break;
    case 4: daa(); break;
    case 5: cpu.Z_A = (uint8_t)~a; cpu.Z_F = (uint8_t)(k | (cpu.Z_A & 0x28) | ZF_H | ZF_N | c); break;
    case 6: cpu.Z_F = (uint8_t)(k | (a & 0x28) | 1); break;
    default: cpu.Z_F = (uint8_t)(k | (a & 0x28) | (c ? ZF_H : 0) | (c ^ 1)); break;
    }
}
static uint16_t wz_a(uint16_t a) { return (uint16_t)(((a + 1) & 0xFF) | cpu.Z_A << 8); }
static void ld_abs(int y) {
    uint16_t a;
    switch (y) {
    case 0: zx_wr(cpu.Z_BC, cpu.Z_A); cpu.wz = wz_a(cpu.Z_BC); break;
    case 1: cpu.wz = (uint16_t)(cpu.Z_BC + 1); cpu.Z_A = zx_rd(cpu.Z_BC); break;
    case 2: zx_wr(cpu.Z_DE, cpu.Z_A); cpu.wz = wz_a(cpu.Z_DE); break;
    case 3: cpu.wz = (uint16_t)(cpu.Z_DE + 1); cpu.Z_A = zx_rd(cpu.Z_DE); break;
    case 4: a = imm16(); wr16(a, *z_hlp); cpu.wz = (uint16_t)(a + 1); break;
    case 5: a = imm16(); *z_hlp = rd16(a); cpu.wz = (uint16_t)(a + 1); break;
    case 6: a = imm16(); zx_wr(a, cpu.Z_A); cpu.wz = wz_a(a); break;
    default: a = imm16(); cpu.Z_A = zx_rd(a); cpu.wz = (uint16_t)(a + 1); break;
    }
}
static void x3_z1(int y) {
    int p = y >> 1;
    if (!(y & 1)) {
        uint16_t v = pop16();
        if (p == 3) { cpu.Z_A = (uint8_t)(v >> 8); cpu.Z_F = (uint8_t)v; } else *z_rp(p) = v;
        return;
    }
    switch (p) {
    case 0: cpu.pc = cpu.wz = pop16(); break;
    case 1: for (int i = 0; i < 3; i++) { uint16_t t = cpu.m.w[i]; cpu.m.w[i] = cpu.x.w[i]; cpu.x.w[i] = t; } break;
    case 2: cpu.pc = *z_hlp; break;
    default: cpu.sp = *z_hlp; cpu.t += 2; break;
    }
}
static void x3_z3(int y) {
    uint16_t a, t;
    switch (y) {
    case 0: cpu.pc = cpu.wz = imm16(); break;
    case 2: a = imm8() | cpu.Z_A << 8; zx_out(a, cpu.Z_A); cpu.wz = (uint16_t)((a & 0xFF00) | ((a + 1) & 0xFF)); break;
    case 3: a = imm8() | cpu.Z_A << 8; cpu.wz = (uint16_t)(a + 1); cpu.Z_A = zx_in(a); break;
    case 4: t = rd16(cpu.sp); cpu.t += 1; wr16(cpu.sp, *z_hlp); *z_hlp = cpu.wz = t; cpu.t += 2; break;
    case 5: t = cpu.Z_DE; cpu.Z_DE = cpu.Z_HL; cpu.Z_HL = t; break;
    case 6: cpu.iff1 = cpu.iff2 = 0; break;
    default: cpu.iff1 = cpu.iff2 = 1; cpu.ei = 1; break;
    }
}
static void x3(int op) {
    int y = op >> 3 & 7, z = op & 7;
    uint16_t a;
    switch (z) {
    case 0: cpu.t += 1; if (cond(y)) cpu.pc = cpu.wz = pop16(); break;
    case 1: x3_z1(y); break;
    case 2: a = imm16(); cpu.wz = a; if (cond(y)) cpu.pc = a; break;
    case 3: x3_z3(y); break;
    case 4: a = imm16(); cpu.wz = a; if (cond(y)) { cpu.t += 1; push16(cpu.pc); cpu.pc = a; } break;
    case 5:
        if (!(y & 1)) { cpu.t += 1; uint16_t v = y == 6 ? (uint16_t)(cpu.Z_A << 8 | cpu.Z_F) : *z_rp(y >> 1); push16(v); }
        else { a = imm16(); cpu.wz = a; cpu.t += 1; push16(cpu.pc); cpu.pc = a; }
        break;
    case 6: alu8(y, imm8()); break;
    default: cpu.t += 1; push16(cpu.pc); cpu.pc = cpu.wz = (uint16_t)(y << 3); break;
    }
}
static void x0(int op) {
    int y = op >> 3 & 7, z = op & 7, p = y >> 1;
    uint8_t v;
    uint16_t a;
    switch (z) {
    case 0:
        if (y == 0) break;
        if (y == 1) { for (int i = 6; i < 8; i++) { uint8_t t = cpu.m.b[i]; cpu.m.b[i] = cpu.x.b[i]; cpu.x.b[i] = t; } }
        else if (y == 2) { cpu.t += 1; jr(--cpu.m.b[1] != 0); }
        else jr(y == 3 || cond(y - 4));
        break;
    case 1:
        if (!(y & 1)) *z_rp(p) = imm16(); else *z_hlp = add16(*z_hlp, *z_rp(p));
        break;
    case 2: ld_abs(y); break;
    case 3: a = *z_rp(p); *z_rp(p) = (uint16_t)(y & 1 ? a - 1 : a + 1); cpu.t += 2; break;
    case 4: case 5:
        if (y == 6) { a = z_ea(); v = zx_rd(a); cpu.t += 1; zx_wr(a, z == 4 ? inc8(v) : dec8(v)); }
        else { uint8_t *r = r8p(y); *r = z == 4 ? inc8(*r) : dec8(*r); }
        break;
    case 6:
        if (y == 6) {
            if (z_pfx) { int8_t d = (int8_t)imm8(); v = imm8(); cpu.t += 2; a = cpu.wz = (uint16_t)(*z_hlp + d); }
            else { a = cpu.Z_HL; v = imm8(); }
            zx_wr(a, v);
        }
        else *r8p(y) = imm8();
        break;
    default: acc_ops(y); break;
    }
}
void z80_step(void) {
    if (cpu.halted) { cpu.t += 4; cpu.r = (uint8_t)((cpu.r & 0x80) | ((cpu.r + 1) & 0x7F)); return; }
    cpu.ei = 0;
    z_pfx = 0; z_hlp = &cpu.Z_HL;
    int op = fetch_op();
    while (op == 0xDD || op == 0xFD) {
        z_pfx = op; z_hlp = op == 0xDD ? &cpu.ix : &cpu.iy;
        op = fetch_op();
    }
    int x = op >> 6, y = op >> 3 & 7, z = op & 7;
    switch (x) {
    case 0: x0(op); break;
    case 1:
        if (op == 0x76) { cpu.halted = 1; cpu.pc--; }
        else if (y == 6) { uint16_t a = z_ea(); zx_wr(a, *r8plain(z)); }
        else if (z == 6) { uint16_t a = z_ea(); *r8plain(y) = zx_rd(a); }
        else *r8p(y) = *r8p(z);
        break;
    case 2:
        if (z == 6) { uint16_t a = z_ea(); alu8(y, zx_rd(a)); } else alu8(y, *r8p(z));
        break;
    default:
        if (op == 0xCB) z80_cb();
        else if (op == 0xED) { z_pfx = 0; z_hlp = &cpu.Z_HL; z80_ed(); }
        else x3(op);
        break;
    }
}
int z80_irq(void) {
    if (!cpu.iff1 || cpu.ei) return 0;
    if (cpu.halted) { cpu.halted = 0; cpu.pc++; }
    cpu.iff1 = cpu.iff2 = 0;
    cpu.r = (uint8_t)((cpu.r & 0x80) | ((cpu.r + 1) & 0x7F));
    push16(cpu.pc);
    if (cpu.im == 2) { cpu.pc = cpu.wz = rd16((uint16_t)(cpu.i << 8 | 0xFF)); cpu.t += 7; }
    else { cpu.pc = cpu.wz = 0x38; cpu.t += 7; }
    return 1;
}
