#ifndef Z80_INT_H
#define Z80_INT_H
#include "z80.h"

extern uint8_t z_szp[256];            /* S, Y, X, Z, P of a byte */
void z_init_tables(void);

static inline uint8_t fetch_op(void) { cpu.r = (uint8_t)((cpu.r & 0x80) | ((cpu.r + 1) & 0x7F)); return zx_fetch(cpu.pc++); }
static inline uint8_t imm8(void) { return zx_rd(cpu.pc++); }
static inline uint16_t rd16(uint16_t a) { uint8_t l = zx_rd(a); return (uint16_t)(l | zx_rd((uint16_t)(a + 1)) << 8); }
static inline uint16_t imm16(void) { uint8_t l = zx_rd(cpu.pc++); return (uint16_t)(l | zx_rd(cpu.pc++) << 8); }
static inline void wr16(uint16_t a, uint16_t v) { zx_wr(a, (uint8_t)v); zx_wr((uint16_t)(a + 1), (uint8_t)(v >> 8)); }
static inline void push16(uint16_t v) { zx_wr(--cpu.sp, (uint8_t)(v >> 8)); zx_wr(--cpu.sp, (uint8_t)v); }
static inline uint16_t pop16(void) { uint8_t l = zx_rd(cpu.sp++); return (uint16_t)(l | zx_rd(cpu.sp++) << 8); }

static inline void alu8(int op, uint8_t v) {
    unsigned a = cpu.Z_A, c = cpu.Z_F & 1, r;
    switch (op) {
    case 0: case 1:
        r = a + v + (op & c);
        cpu.Z_F = (uint8_t)((r & 0xA8) | (r & 0xFF ? 0 : ZF_Z) | ((a ^ v ^ r) & ZF_H) | (((a ^ ~v) & (a ^ r) & 0x80) ? ZF_P : 0) | ((r >> 8) & 1));
        cpu.Z_A = (uint8_t)r; return;
    case 2: case 3: case 7:
        r = a - v - (op == 3 ? c : 0);
        cpu.Z_F = (uint8_t)((op == 7 ? (v & 0x28) : (r & 0x28)) | (r & 0x80) | (r & 0xFF ? 0 : ZF_Z) | ((a ^ v ^ r) & ZF_H) | (((a ^ v) & (a ^ r) & 0x80) ? ZF_P : 0) | ZF_N | ((r >> 8) & 1));
        if (op != 7) cpu.Z_A = (uint8_t)r;
        return;
    case 4: cpu.Z_A = (uint8_t)(a & v); cpu.Z_F = (uint8_t)(z_szp[cpu.Z_A] | ZF_H); return;
    case 5: cpu.Z_A = (uint8_t)(a ^ v); cpu.Z_F = z_szp[cpu.Z_A]; return;
    default: cpu.Z_A = (uint8_t)(a | v); cpu.Z_F = z_szp[cpu.Z_A]; return;
    }
}
static inline uint8_t inc8(uint8_t v) {
    uint8_t r = (uint8_t)(v + 1);
    cpu.Z_F = (uint8_t)((cpu.Z_F & 1) | (r & 0xA8) | (r ? 0 : ZF_Z) | ((v ^ r) & ZF_H) | (v == 0x7F ? ZF_P : 0));
    return r;
}
static inline uint8_t dec8(uint8_t v) {
    uint8_t r = (uint8_t)(v - 1);
    cpu.Z_F = (uint8_t)((cpu.Z_F & 1) | (r & 0xA8) | (r ? 0 : ZF_Z) | ((v ^ r) & ZF_H) | (v == 0x80 ? ZF_P : 0) | ZF_N);
    return r;
}
static inline uint16_t add16(uint16_t a, uint16_t b) {
    uint32_t r = (uint32_t)a + b;
    cpu.wz = (uint16_t)(a + 1);
    cpu.Z_F = (uint8_t)((cpu.Z_F & (ZF_S | ZF_Z | ZF_P)) | ((r >> 8) & 0x28) | (((a ^ b ^ r) >> 8) & ZF_H) | ((r >> 16) & 1));
    cpu.t += 7;
    return (uint16_t)r;
}
extern uint16_t *z_hlp;               /* &HL, &IX or &IY */
extern int z_pfx;
uint16_t *z_rp(int p);                /* Register pair p: BC, DE, HL/IX/IY or SP. */
uint16_t z_ea(void);                  /* Address of the (HL) operand: HL, IX+d or IY+d. Reading d takes 3 + 5 T-states. */
void z80_cb(void);
void z80_ed(void);
#endif
