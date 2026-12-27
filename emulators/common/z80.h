/* Instruction-level Z80 emulation with T-state counting. The register unions assume little-endian byte order. */
#ifndef Z80_H
#define Z80_H
#include <stdint.h>

enum { ZF_C = 1, ZF_N = 2, ZF_P = 4, ZF_X = 8, ZF_H = 16, ZF_Y = 32, ZF_Z = 64, ZF_S = 128 };

typedef struct {
    union { uint8_t b[8]; uint16_t w[4]; } m; /* b: C B E D L H A F. w: BC DE HL (AF is not usable as a word). */
    union { uint8_t b[8]; uint16_t w[4]; } x; /* Shadow registers, same layout as m. */
    uint16_t ix, iy, sp, pc, wz;
    uint8_t i, r, iff1, iff2, im, halted, ei;   /* ei: the last instruction was EI (no interrupt is accepted directly after EI) */
    int32_t t;                                  /* T-states of the current frame */
} z80_t;

#define Z_A m.b[6]
#define Z_F m.b[7]
#define Z_BC m.w[0]
#define Z_DE m.w[1]
#define Z_HL m.w[2]

extern z80_t cpu;

uint8_t zx_rd(uint16_t a);            /* Memory read and write: each adds contention and 3 T-states to cpu.t. */
void zx_wr(uint16_t a, uint8_t v);
uint8_t zx_fetch(uint16_t a);         /* opcode fetch: contention and 4 T-states */
uint8_t zx_in(uint16_t port);         /* input: 4 T-states */
void zx_out(uint16_t port, uint8_t v);

void z80_reset(void);
void z80_step(void);
int z80_irq(void);                    /* Maskable interrupt. Returns 1 if the interrupt is accepted. */

#endif
