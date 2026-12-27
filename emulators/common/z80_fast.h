/* Common Z80 instructions, with registers in locals. Other instructions go to z80_step(). Waiting loops are skipped up to the next event. */
/* Define first: RD reads a byte. WR writes and clears idle. Z_IRQ: an interrupt waits. Z_FIXED(pc): a block op at pc cannot overwrite itself. */
#define IMM() (pc = (uint16_t)(pc + 1), RD(pc - 1))
#define B_ (bc >> 8)
#define C_ (bc & 255)
#define D_ (de >> 8)
#define E_ (de & 255)
#define H_ (hl >> 8)
#define L_ (hl & 255)
#define SET_B(v) bc = (bc & 255) | (uint32_t)(v) << 8
#define SET_C(v) bc = (bc & 0xFF00) | (v)
#define SET_D(v) de = (de & 255) | (uint32_t)(v) << 8
#define SET_E(v) de = (de & 0xFF00) | (v)
#define SET_H(v) hl = (hl & 255) | (uint32_t)(v) << 8
#define SET_L(v) hl = (hl & 0xFF00) | (v)
#define SET_A(v) a = (v)
#define SAVE() (cpu.Z_A = (uint8_t)a, cpu.Z_F = (uint8_t)f, cpu.Z_BC = (uint16_t)bc, cpu.Z_DE = (uint16_t)de, cpu.Z_HL = (uint16_t)hl, cpu.sp = (uint16_t)sp, cpu.pc = (uint16_t)pc, cpu.wz = (uint16_t)wz, cpu.t = t, cpu.r = (uint8_t)((cpu.r & 0x80) | ((cpu.r + r) & 0x7F)), r = 0)
#define LOAD() (a = cpu.Z_A, f = cpu.Z_F, bc = cpu.Z_BC, de = cpu.Z_DE, hl = cpu.Z_HL, sp = cpu.sp, pc = cpu.pc, wz = cpu.wz, t = cpu.t)
#define SLOW() do { pc = start; r = r0; SAVE(); return; } while (0)
#define ADD(v_, c_) do { const uint32_t v = (v_), n = a + v + (c_); f = (n & 0xA8) | ((n & 255) == 0) << 6 | ((a ^ v ^ n) & 16) | ((a ^ ~v) & (a ^ n) & 0x80) >> 5 | n >> 8; a = n & 255; } while (0)
#define SUBF(v_, c_, yx) const uint32_t v = (v_), n = a - v - (c_); f = ((yx) & 0x28) | (n & 0x80) | ((n & 255) == 0) << 6 | ((a ^ v ^ n) & 16) | ((a ^ v) & (a ^ n) & 0x80) >> 5 | 2 | (n >> 8 & 1)
#define SUB(v_, c_) do { SUBF(v_, c_, n); a = n & 255; } while (0)
#define CPA(v_) do { SUBF(v_, 0, v); } while (0)
#define ANDA(v_) (a &= (v_), f = z_szp[a] | 16)
#define XORA(v_) (a ^= (v_), f = z_szp[a])
#define ORA(v_) (a |= (v_), f = z_szp[a])
#define ADD_(v) ADD(v, 0)
#define ADC_(v) ADD(v, f & 1)
#define SUB_(v) SUB(v, 0)
#define SBC_(v) SUB(v, f & 1)
#define INC8(x, set) do { const uint32_t v = (x), n = (v + 1) & 255; f = (f & 1) | (n & 0xA8) | (n == 0) << 6 | ((v ^ n) & 16) | (v == 0x7F) << 2; set(n); } while (0)
#define DEC8(x, set) do { const uint32_t v = (x), n = (v - 1) & 255; f = (f & 1) | (n & 0xA8) | (n == 0) << 6 | ((v ^ n) & 16) | (v == 0x80) << 2 | 2; set(n); } while (0)
#define ADD16(d, s) do { const uint32_t x = (d), y = (s), n = x + y; wz = (x + 1) & 0xFFFF; f = (f & 0xC4) | (n >> 8 & 0x28) | ((x ^ y ^ n) >> 8 & 16) | n >> 16; d = n & 0xFFFF; t += 11; } while (0)
#define SBC16(s) do { const uint32_t x = hl, y = (s), n = x - y - (f & 1); wz = (x + 1) & 0xFFFF; f = (n >> 8 & 0xA8) | ((n & 0xFFFF) == 0) << 6 | ((x ^ y ^ n) >> 8 & 16) | ((x ^ y) & (x ^ n) & 0x8000) >> 13 | 2 | (n >> 16 & 1); hl = n & 0xFFFF; t += 15; } while (0)
#define ADC16(s) do { const uint32_t x = hl, y = (s), n = x + y + (f & 1); wz = (x + 1) & 0xFFFF; f = (n >> 8 & 0xA8) | ((n & 0xFFFF) == 0) << 6 | ((x ^ y ^ n) >> 8 & 16) | (~(x ^ y) & (x ^ n) & 0x8000) >> 13 | (n >> 16 & 1); hl = n & 0xFFFF; t += 15; } while (0)
#define PUSH(v_) do { const uint32_t q = (v_); sp = (sp - 1) & 0xFFFF; WR(sp, q >> 8); sp = (sp - 1) & 0xFFFF; WR(sp, q & 255); } while (0)
#define POP(d) do { d = RD(sp); d |= (uint32_t)RD(sp + 1) << 8; sp = (sp + 2) & 0xFFFF; } while (0)
#define IMM16(d) uint32_t d = IMM(); d |= (uint32_t)IMM() << 8
#define JUMP(to) do { const uint32_t to_ = (to) & 0xFFFF; const int back = to_ <= start && start - to_ < 24; pc = to_; if (back) goto looped; } while (0)
#define JR(c) do { const int32_t d = (int8_t)IMM(); if (c) { t += 12; wz = (pc + (uint32_t)d) & 0xFFFF; JUMP(wz); } else t += 7; } while (0)
#define JP(c) do { IMM16(q); wz = q; t += 10; if (c) JUMP(q); } while (0)
#define CALL(c) do { IMM16(q); wz = q; if (c) { t += 17; PUSH(pc); pc = q; } else t += 10; } while (0)
#define RET(c) do { if (c) { t += 11; POP(pc); wz = pc; } else t += 5; } while (0)
#define NZ (!(f & 0x40))
#define Z (f & 0x40)
#define NC (!(f & 1))
#define CY (f & 1)
#define PO (!(f & 4))
#define PE (f & 4)
#define PL (!(f & 0x80))
#define MI (f & 0x80)

/* Runs until time `end`, a pending interrupt or an instruction that is not handled here. The unhandled instruction is not executed. */
static void z80_run(int32_t end) {
    uint32_t a, f, bc, de, hl, sp, pc, wz, r = 0, r0, start;
    int32_t t;
    uint32_t idle = 0, i_af = 0, i_bc = 0, i_de = 0, i_hl = 0, i_sp = 0, i_r = 0; int32_t i_t = 0;      /* idle: target of the last short backward jump plus 1. The value is 0 after a write or a port access. */
    LOAD();
    while (t < end) {
        start = pc; r0 = r;
        const uint32_t op = IMM();
        r++;
        if (op - 0x40 < 0x80) {                     /* LD r,r and arithmetic on A are decoded separately. A module can nest only 256 blocks, and every switch case is a block. */
            uint32_t x;
            switch (op & 7) {
            case 0: x = B_; break; case 1: x = C_; break; case 2: x = D_; break; case 3: x = E_; break; case 4: x = H_; break; case 5: x = L_; break; case 7: x = a; break;
            default: if (op == 0x76) SLOW(); x = RD(hl); t += 3; break;
            }
            t += 4;
            switch ((op - 0x40) >> 3) {
            case 0: SET_B(x); break; case 1: SET_C(x); break; case 2: SET_D(x); break; case 3: SET_E(x); break; case 4: SET_H(x); break; case 5: SET_L(x); break;
            case 6: WR(hl, x); t += 3; break; case 7: a = x; break;
            case 8: ADD_(x); break; case 9: ADC_(x); break; case 10: SUB_(x); break; case 11: SBC_(x); break; case 12: ANDA(x); break; case 13: XORA(x); break; case 14: ORA(x); break;
            default: CPA(x); break;
            }
            continue;
        }
        switch (op) {
        case 0x00: t += 4; break;
        case 0x01: { IMM16(q); bc = q; t += 10; break; }
        case 0x11: { IMM16(q); de = q; t += 10; break; }
        case 0x21: { IMM16(q); hl = q; t += 10; break; }
        case 0x31: { IMM16(q); sp = q; t += 10; break; }
        case 0x02: WR(bc, a); wz = ((bc + 1) & 255) | a << 8; t += 7; break;
        case 0x12: WR(de, a); wz = ((de + 1) & 255) | a << 8; t += 7; break;
        case 0x0A: a = RD(bc); wz = (bc + 1) & 0xFFFF; t += 7; break;
        case 0x1A: a = RD(de); wz = (de + 1) & 0xFFFF; t += 7; break;
        case 0x22: { IMM16(q); WR(q, L_); WR(q + 1, H_); wz = (q + 1) & 0xFFFF; t += 16; break; }
        case 0x2A: { IMM16(q); hl = RD(q); hl |= (uint32_t)RD(q + 1) << 8; wz = (q + 1) & 0xFFFF; t += 16; break; }
        case 0x32: { IMM16(q); WR(q, a); wz = ((q + 1) & 255) | a << 8; t += 13; break; }
        case 0x3A: { IMM16(q); a = RD(q); wz = (q + 1) & 0xFFFF; t += 13; break; }
        case 0x03: bc = (bc + 1) & 0xFFFF; t += 6; break;
        case 0x13: de = (de + 1) & 0xFFFF; t += 6; break;
        case 0x23: hl = (hl + 1) & 0xFFFF; t += 6; break;
        case 0x33: sp = (sp + 1) & 0xFFFF; t += 6; break;
        case 0x0B: bc = (bc - 1) & 0xFFFF; t += 6; break;
        case 0x1B: de = (de - 1) & 0xFFFF; t += 6; break;
        case 0x2B: hl = (hl - 1) & 0xFFFF; t += 6; break;
        case 0x3B: sp = (sp - 1) & 0xFFFF; t += 6; break;
        case 0x09: ADD16(hl, bc); break;
        case 0x19: ADD16(hl, de); break;
        case 0x29: ADD16(hl, hl); break;
        case 0x39: ADD16(hl, sp); break;
        case 0x04: INC8(B_, SET_B); t += 4; break;
        case 0x0C: INC8(C_, SET_C); t += 4; break;
        case 0x14: INC8(D_, SET_D); t += 4; break;
        case 0x1C: INC8(E_, SET_E); t += 4; break;
        case 0x24: INC8(H_, SET_H); t += 4; break;
        case 0x2C: INC8(L_, SET_L); t += 4; break;
        case 0x3C: INC8(a, SET_A); t += 4; break;
        case 0x05: DEC8(B_, SET_B); t += 4; break;
        case 0x0D: DEC8(C_, SET_C); t += 4; break;
        case 0x15: DEC8(D_, SET_D); t += 4; break;
        case 0x1D: DEC8(E_, SET_E); t += 4; break;
        case 0x25: DEC8(H_, SET_H); t += 4; break;
        case 0x2D: DEC8(L_, SET_L); t += 4; break;
        case 0x3D: DEC8(a, SET_A); t += 4; break;
#define WR_HL(n) WR(hl, n)
        case 0x34: INC8(RD(hl), WR_HL); t += 11; break;
        case 0x35: DEC8(RD(hl), WR_HL); t += 11; break;
        case 0x06: SET_B(IMM()); t += 7; break;
        case 0x0E: SET_C(IMM()); t += 7; break;
        case 0x16: SET_D(IMM()); t += 7; break;
        case 0x1E: SET_E(IMM()); t += 7; break;
        case 0x26: SET_H(IMM()); t += 7; break;
        case 0x2E: SET_L(IMM()); t += 7; break;
        case 0x36: { const uint32_t n = IMM(); WR(hl, n); t += 10; break; }
        case 0x3E: a = IMM(); t += 7; break;
        case 0x07: a = (a << 1 | a >> 7) & 255; f = (f & 0xC4) | (a & 0x29); t += 4; break;
        case 0x0F: { const uint32_t c = a & 1; a = a >> 1 | c << 7; f = (f & 0xC4) | (a & 0x28) | c; t += 4; break; }
        case 0x17: { const uint32_t c = a >> 7; a = (a << 1 | (f & 1)) & 255; f = (f & 0xC4) | (a & 0x28) | c; t += 4; break; }
        case 0x1F: { const uint32_t c = a & 1; a = a >> 1 | (f & 1) << 7; f = (f & 0xC4) | (a & 0x28) | c; t += 4; break; }
        case 0x2F: a ^= 255; f = (f & 0xC5) | (a & 0x28) | 0x12; t += 4; break;
        case 0x37: f = (f & 0xC4) | (a & 0x28) | 1; t += 4; break;
        case 0x3F: f = (f & 0xC4) | (a & 0x28) | (f & 1 ? 16 : 1); t += 4; break;
        case 0x10: { const int32_t d = (int8_t)IMM(); bc = (bc - 0x100) & 0xFFFF; if (B_) { t += 13; pc = wz = (pc + (uint32_t)d) & 0xFFFF; } else t += 8; break; }
        case 0x18: JR(1); break;
        case 0x20: JR(NZ); break;
        case 0x28: JR(Z); break;
        case 0x30: JR(NC); break;
        case 0x38: JR(CY); break;
        case 0xC6: { const uint32_t n8 = IMM(); ADD_(n8); t += 7; break; }
        case 0xCE: { const uint32_t n8 = IMM(); ADC_(n8); t += 7; break; }
        case 0xD6: { const uint32_t n8 = IMM(); SUB_(n8); t += 7; break; }
        case 0xDE: { const uint32_t n8 = IMM(); SBC_(n8); t += 7; break; }
        case 0xE6: { const uint32_t n8 = IMM(); ANDA(n8); t += 7; break; }
        case 0xEE: { const uint32_t n8 = IMM(); XORA(n8); t += 7; break; }
        case 0xF6: { const uint32_t n8 = IMM(); ORA(n8); t += 7; break; }
        case 0xFE: { const uint32_t n8 = IMM(); CPA(n8); t += 7; break; }
        case 0xC3: JP(1); break;
        case 0xC2: JP(NZ); break;
        case 0xCA: JP(Z); break;
        case 0xD2: JP(NC); break;
        case 0xDA: JP(CY); break;
        case 0xE2: JP(PO); break;
        case 0xEA: JP(PE); break;
        case 0xF2: JP(PL); break;
        case 0xFA: JP(MI); break;
        case 0xE9: pc = hl; t += 4; break;
        case 0xCD: CALL(1); break;
        case 0xC4: CALL(NZ); break;
        case 0xCC: CALL(Z); break;
        case 0xD4: CALL(NC); break;
        case 0xDC: CALL(CY); break;
        case 0xC9: t += 10; POP(pc); wz = pc; break;
        case 0xC0: RET(NZ); break;
        case 0xC8: RET(Z); break;
        case 0xD0: RET(NC); break;
        case 0xD8: RET(CY); break;
        case 0xC7: case 0xCF: case 0xD7: case 0xDF: case 0xE7: case 0xEF: case 0xF7: case 0xFF: t += 11; PUSH(pc); pc = wz = op & 0x38; break;
        case 0xC5: PUSH(bc); t += 11; break;
        case 0xD5: PUSH(de); t += 11; break;
        case 0xE5: PUSH(hl); t += 11; break;
        case 0xF5: PUSH(a << 8 | f); t += 11; break;
        case 0xC1: POP(bc); t += 10; break;
        case 0xD1: POP(de); t += 10; break;
        case 0xE1: POP(hl); t += 10; break;
        case 0xF1: { uint32_t q; POP(q); a = q >> 8; f = q & 255; t += 10; break; }
        case 0xEB: { const uint32_t q = de; de = hl; hl = q; t += 4; break; }
        case 0xF9: sp = hl; t += 6; break;
        case 0xE3: { uint32_t q = RD(sp); q |= (uint32_t)RD(sp + 1) << 8; WR(sp, L_); WR(sp + 1, H_); hl = wz = q; t += 19; break; }
        case 0xD3: case 0xDB: {                     /* Port handlers read cpu.t and can raise or clear the interrupt. */
            const uint32_t n8 = IMM(), p = n8 | a << 8;
            idle = 0; t += 11; cpu.t = t - 4;
            if (op == 0xD3) { zx_out((uint16_t)p, (uint8_t)a); wz = (p & 0xFF00) | ((p + 1) & 255); } else { a = zx_in((uint16_t)p); wz = (p + 1) & 0xFFFF; }
            if (Z_IRQ && cpu.iff1) { SAVE(); return; }
            break; }
        case 0xCB: {
            const uint32_t o = IMM(), z = o & 7, y = o >> 3 & 7;
            uint32_t v = z == 0 ? B_ : z == 1 ? C_ : z == 2 ? D_ : z == 3 ? E_ : z == 4 ? H_ : z == 5 ? L_ : z == 6 ? RD(hl) : a;
            r++; t += 8;
            if (o >> 6 == 1) {
                const uint32_t b = v & 1u << y;
                f = (f & 1) | 16 | (b ? 0 : 0x44) | ((z == 6 ? wz >> 8 : v) & 0x28) | (y == 7 ? b : 0);
                if (z == 6) t += 4;
                break;
            }
            if (o >> 6 == 2) v &= ~(1u << y); else if (o >> 6 == 3) v |= 1u << y;
            else {
                uint32_t c;
                switch (y) {
                case 0: c = v >> 7; v = v << 1 | c; break;
                case 1: c = v & 1; v = v >> 1 | c << 7; break;
                case 2: c = v >> 7; v = v << 1 | (f & 1); break;
                case 3: c = v & 1; v = v >> 1 | (f & 1) << 7; break;
                case 4: c = v >> 7; v <<= 1; break;
                case 5: c = v & 1; v = v >> 1 | (v & 0x80); break;
                case 6: c = v >> 7; v = v << 1 | 1; break;
                default: c = v & 1; v >>= 1; break;
                }
                v &= 255; f = z_szp[v] | c;
            }
            switch (z) {
            case 0: SET_B(v); break; case 1: SET_C(v); break; case 2: SET_D(v); break; case 3: SET_E(v); break; case 4: SET_H(v); break; case 5: SET_L(v); break;
            case 6: WR(hl, v); t += 7; break; default: a = v; break;
            }
            break; }
        case 0xED: {
            const uint32_t o = IMM();
            r++;
            switch (o) {
            case 0x42: SBC16(bc); break;
            case 0x52: SBC16(de); break;
            case 0x62: SBC16(hl); break;
            case 0x72: SBC16(sp); break;
            case 0x4A: ADC16(bc); break;
            case 0x5A: ADC16(de); break;
            case 0x6A: ADC16(hl); break;
            case 0x44: { const uint32_t q = a; a = 0; SUB_(q); t += 8; break; }
            case 0x43: { IMM16(q); WR(q, C_); WR(q + 1, B_); wz = (q + 1) & 0xFFFF; t += 20; break; }
            case 0x53: { IMM16(q); WR(q, E_); WR(q + 1, D_); wz = (q + 1) & 0xFFFF; t += 20; break; }
            case 0x73: { IMM16(q); WR(q, sp & 255); WR(q + 1, sp >> 8); wz = (q + 1) & 0xFFFF; t += 20; break; }
            case 0x4B: { IMM16(q); bc = RD(q); bc |= (uint32_t)RD(q + 1) << 8; wz = (q + 1) & 0xFFFF; t += 20; break; }
            case 0x5B: { IMM16(q); de = RD(q); de |= (uint32_t)RD(q + 1) << 8; wz = (q + 1) & 0xFFFF; t += 20; break; }
            case 0x7B: { IMM16(q); sp = RD(q); sp |= (uint32_t)RD(q + 1) << 8; wz = (q + 1) & 0xFFFF; t += 20; break; }
            case 0xA0: case 0xB0:
                for (;;) {
                    const uint32_t v = RD(hl), k = v + a;
                    WR(de, v);
                    hl = (hl + 1) & 0xFFFF; de = (de + 1) & 0xFFFF; bc = (bc - 1) & 0xFFFF;
                    f = (f & 0xC1) | (k & 8) | (k << 4 & 32) | (bc ? 4 : 0);
                    t += 16;
                    if (o == 0xA0 || !bc) break;
                    t += 5; wz = (start + 1) & 0xFFFF;
                    if (t >= end || !Z_FIXED(start)) { pc = start; break; }
                    r += 2;
                }
                break;
            case 0xA3: case 0xB3:
                for (;;) {
                    const uint32_t v = RD(hl);
                    idle = 0;
                    bc = (bc - 0x100) & 0xFFFF; cpu.t = t + 12;
                    zx_out((uint16_t)bc, (uint8_t)v);
                    wz = (bc + 1) & 0xFFFF; hl = (hl + 1) & 0xFFFF; t += 16;
                    const uint32_t s = v + L_;
                    f = (z_szp[B_] & ~4u) | (v >> 6 & 2) | (s > 255 ? 17 : 0) | (z_szp[(s & 7) ^ B_] & 4);
                    if (o == 0xA3 || !B_) break;
                    t += 5; wz = (start + 1) & 0xFFFF;
                    if (t >= end || (Z_IRQ && cpu.iff1)) { pc = start; break; }
                    r += 2;
                }
                if (Z_IRQ && cpu.iff1) { SAVE(); return; }
                break;
            default: SLOW();
            }
            break; }
        case 0xDD: case 0xFD: {
            uint16_t *const ix = op == 0xDD ? &cpu.ix : &cpu.iy;
            const uint32_t o = IMM();
            r++;
            if (o < 0x40 || o >= 0xC0) idle = 0;    /* IX and IY are not compared at the end of a loop, so these instructions clear idle. */
#define EA() const uint32_t ea = (*ix + (uint32_t)(int32_t)(int8_t)IMM()) & 0xFFFF; wz = ea; t += 19
            switch (o) {
            case 0x21: { IMM16(q); *ix = (uint16_t)q; t += 14; break; }
            case 0x23: ++*ix; t += 10; break;
            case 0x2B: --*ix; t += 10; break;
            case 0x09: { uint32_t i16 = *ix; ADD16(i16, bc); *ix = (uint16_t)i16; t += 4; break; }
            case 0x19: { uint32_t i16 = *ix; ADD16(i16, de); *ix = (uint16_t)i16; t += 4; break; }
            case 0x39: { uint32_t i16 = *ix; ADD16(i16, sp); *ix = (uint16_t)i16; t += 4; break; }
            case 0xE5: PUSH(*ix); t += 15; break;
            case 0xE1: { uint32_t q; POP(q); *ix = (uint16_t)q; t += 14; break; }
            case 0xE9: pc = *ix; t += 8; break;
            case 0xF9: sp = *ix; t += 10; break;
            case 0x36: { EA(); const uint32_t n = IMM(); WR(ea, n); break; }
#define WR_EA(n) WR(ea, n)
            case 0x34: { EA(); INC8(RD(ea), WR_EA); t += 4; break; }
            case 0x35: { EA(); DEC8(RD(ea), WR_EA); t += 4; break; }
            case 0x46: { EA(); SET_B(RD(ea)); break; }
            case 0x4E: { EA(); SET_C(RD(ea)); break; }
            case 0x56: { EA(); SET_D(RD(ea)); break; }
            case 0x5E: { EA(); SET_E(RD(ea)); break; }
            case 0x66: { EA(); SET_H(RD(ea)); break; }
            case 0x6E: { EA(); SET_L(RD(ea)); break; }
            case 0x7E: { EA(); a = RD(ea); break; }
            case 0x70: { EA(); WR(ea, B_); break; }
            case 0x71: { EA(); WR(ea, C_); break; }
            case 0x72: { EA(); WR(ea, D_); break; }
            case 0x73: { EA(); WR(ea, E_); break; }
            case 0x74: { EA(); WR(ea, H_); break; }
            case 0x75: { EA(); WR(ea, L_); break; }
            case 0x77: { EA(); WR(ea, a); break; }
            case 0x86: { EA(); ADD_(RD(ea)); break; }
            case 0x8E: { EA(); ADC_(RD(ea)); break; }
            case 0x96: { EA(); SUB_(RD(ea)); break; }
            case 0x9E: { EA(); SBC_(RD(ea)); break; }
            case 0xA6: { EA(); ANDA(RD(ea)); break; }
            case 0xAE: { EA(); XORA(RD(ea)); break; }
            case 0xB6: { EA(); ORA(RD(ea)); break; }
            case 0xBE: { EA(); CPA(RD(ea)); break; }
            default: SLOW();
            }
            break; }
        default: SLOW();
        }
        continue;
    looped:
        if (idle == pc + 1 && i_af == (a << 8 | f) && i_bc == bc && i_de == de && i_hl == hl && i_sp == sp) {
            const int32_t turn = t - i_t, n = t < end ? (end - t) / turn : 0;
            t += n * turn; r += (uint32_t)n * (r - i_r);
        }
        idle = pc + 1; i_af = a << 8 | f; i_bc = bc; i_de = de; i_hl = hl; i_sp = sp; i_t = t; i_r = r;
    }
    SAVE();
}
