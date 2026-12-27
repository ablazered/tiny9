/* Z80 CB, DD CB and FD CB opcodes. The indexed forms also copy the result to a register. */
#include "z80_int.h"

static uint8_t shift_op(int y, uint8_t v) {
    unsigned c = cpu.Z_F & 1, r = 0, co = 0;
    switch (y) {
    case 0: r = v << 1 | v >> 7; co = v >> 7; break;
    case 1: r = v >> 1 | v << 7; co = v & 1; break;
    case 2: r = v << 1 | c; co = v >> 7; break;
    case 3: r = v >> 1 | c << 7; co = v & 1; break;
    case 4: r = v << 1; co = v >> 7; break;
    case 5: r = (v >> 1) | (v & 0x80); co = v & 1; break;
    case 6: r = v << 1 | 1; co = v >> 7; break;
    default: r = v >> 1; co = v & 1; break;
    }
    r &= 0xFF;
    cpu.Z_F = (uint8_t)(z_szp[r] | co);
    return (uint8_t)r;
}
static uint8_t cb_op(int op, uint8_t v, uint8_t yx) {
    int x = op >> 6, y = op >> 3 & 7;
    if (x == 0) return shift_op(y, v);
    if (x == 1) {
        unsigned z = v & (1 << y);
        cpu.Z_F = (uint8_t)((cpu.Z_F & 1) | ZF_H | (z ? 0 : ZF_Z | ZF_P) | (yx & 0x28) | (y == 7 ? z : 0));
        return v;
    }
    return x == 2 ? (uint8_t)(v & ~(1 << y)) : (uint8_t)(v | (1 << y));
}
void z80_cb(void) {
    uint16_t a = 0;
    int op, z;
    if (z_pfx) {
        int8_t d = (int8_t)imm8();
        op = imm8();
        cpu.t += 2;
        a = cpu.wz = (uint16_t)(*z_hlp + d);
        z = op & 7;
        uint8_t v = zx_rd(a);
        cpu.t += 1;
        uint8_t r = cb_op(op, v, (uint8_t)(a >> 8));
        if (op >> 6 == 1) return;
        zx_wr(a, r);
        if (z != 6) cpu.m.b[z ^ 1] = r;
        return;
    }
    op = fetch_op();
    z = op & 7;
    if (z == 6) {
        a = cpu.Z_HL;
        uint8_t v = zx_rd(a);
        cpu.t += 1;
        uint8_t r = cb_op(op, v, (uint8_t)(cpu.wz >> 8));
        if (op >> 6 != 1) zx_wr(a, r);
        return;
    }
    uint8_t *reg = &cpu.m.b[z ^ 1];
    uint8_t r = cb_op(op, *reg, *reg);
    if (op >> 6 != 1) *reg = r;
}
