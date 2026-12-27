/* Behavior follows Octo (js/emulator.js) plus its quirk flags. */
#include "chip8.h"
#include "plat.h"

uint32_t *chip8_probe;   /* Optional counters for the key numbers tested by Ex9E and ExA1. */

static void fault(uint16_t op) { c8.halted = 2; c8.fault_op = op; c8.fault_pc = (uint16_t)(c8.pc - 2); }

static void skip(void) {
    int op = (c8.ram[c8.pc] << 8) | c8.ram[(c8.pc + 1) & 0xFFFF];
    c8.pc = (uint16_t)(c8.pc + (op == 0xF000 ? 4 : 2));
}

static void math(int x, int y, int op) {
    uint8_t *v = c8.v;
    int t, f;
    switch (op) {
    case 0x0: v[x] = v[y]; return;
    case 0x1: v[x] |= v[y]; if (c8.q.flags & C8_Q_LOGIC_VF0) v[15] = 0; return;
    case 0x2: v[x] &= v[y]; if (c8.q.flags & C8_Q_LOGIC_VF0) v[15] = 0; return;
    case 0x3: v[x] ^= v[y]; if (c8.q.flags & C8_Q_LOGIC_VF0) v[15] = 0; return;
    case 0x4: t = v[x] + v[y]; f = t > 0xFF; break;
    case 0x5: t = v[x] - v[y]; f = v[x] >= v[y]; break;
    case 0x7: t = v[y] - v[x]; f = v[y] >= v[x]; break;
    case 0x6: case 0xE:
        if (c8.q.flags & C8_Q_SHIFT_VX) y = x;
        t = op == 6 ? v[y] >> 1 : v[y] << 1;
        f = op == 6 ? v[y] & 1 : v[y] >> 7;
        break;
    default: fault((uint16_t)(0x8000 | x << 8 | y << 4 | op)); return;
    }
    v[x] = (uint8_t)t;            /* The flag is written last, so VF holds the flag when x == 15. */
    v[15] = (uint8_t)f;
}

static void range_io(int x, int y, int load) {
    int d = x <= y ? 1 : -1, n = (x <= y ? y - x : x - y) + 1;
    for (int z = 0; z < n; z++) {
        uint8_t *m = &c8.ram[(c8.i + z) & 0xFFFF];
        if (load) c8.v[x + z * d] = *m; else *m = c8.v[x + z * d];
    }
}

static void misc(int x, int nn, uint16_t op) {
    uint8_t *v = c8.v;
    switch (nn) {
    case 0x01: c8.plane = (uint8_t)(x & 3); c8.two_planes |= c8.plane & 2; break;
    case 0x02:
        for (int z = 0; z < 16; z++) c8.pattern[z] = c8.ram[(c8.i + z) & 0xFFFF];
        c8.audio_set = 1;
        break;
    case 0x07: v[x] = c8.dt; break;
    case 0x0A: c8.wait_reg = (uint8_t)x; break;
    case 0x15: c8.dt = v[x]; break;
    case 0x18: c8.st = v[x]; break;
    case 0x1E: c8.i = (uint16_t)(c8.i + v[x]); break;
    case 0x29: c8.i = (uint16_t)((v[x] & 15) * 5); break;
    case 0x30: c8.i = (uint16_t)(80 + (v[x] & 15) * 10); break;
    case 0x33:
        c8.ram[c8.i & 0xFFFF] = (uint8_t)(v[x] / 100 % 10);
        c8.ram[(c8.i + 1) & 0xFFFF] = (uint8_t)(v[x] / 10 % 10);
        c8.ram[(c8.i + 2) & 0xFFFF] = (uint8_t)(v[x] % 10);
        break;
    case 0x3A: c8.pitch = v[x]; break;
    case 0x55: case 0x65:
        for (int z = 0; z <= x; z++) {
            uint8_t *m = &c8.ram[(c8.i + z) & 0xFFFF];
            if (nn == 0x55) *m = v[z]; else v[z] = *m;
        }
        if (!(c8.q.flags & C8_Q_KEEP_I)) c8.i = (uint16_t)(c8.i + x + 1);
        break;
    case 0x75: p_copy(c8.rpl, v, (unsigned)x + 1); c8_rpl_store(); break;
    case 0x85: p_copy(v, c8.rpl, (unsigned)x + 1); break;
    default: fault(op);
    }
}

static void sys_op(uint16_t op, int n) {
    switch (op & 0xFFF0) {
    case 0x00C0: c8_scroll(0, n); return;
    case 0x00D0: c8_scroll(0, -n); return;
    default: break;
    }
    switch (op) {
    case 0x00E0: c8_clear(); break;
    case 0x00EE:
        if (!c8.sp) { fault(op); break; }
        c8.pc = c8.stack[--c8.sp];
        break;
    case 0x00FB: c8_scroll(4, 0); break;
    case 0x00FC: c8_scroll(-4, 0); break;
    case 0x00FD: case 0x0000: c8.halted = 1; break;
    case 0x00FE: c8_set_hires(0); break;
    case 0x00FF: c8_set_hires(1); break;
    default: fault(op);
    }
}

void chip8_step(void) {
    if (c8.halted || c8.wait_reg != 0xFF) return;
    uint16_t op = (uint16_t)((c8.ram[c8.pc] << 8) | c8.ram[(c8.pc + 1) & 0xFFFF]);
    int x = (op >> 8) & 15, y = (op >> 4) & 15, n = op & 15, nn = op & 255, nnn = op & 0xFFF;
    uint8_t *v = c8.v;
    c8.pc = (uint16_t)(c8.pc + 2);
    switch (op >> 12) {
    case 0x0: sys_op(op, n); break;
    case 0x1: c8.pc = (uint16_t)nnn; break;
    case 0x2:
        if (c8.sp >= 16) { fault(op); break; }
        c8.stack[c8.sp++] = c8.pc;
        c8.pc = (uint16_t)nnn;
        break;
    case 0x3: if (v[x] == nn) skip(); break;
    case 0x4: if (v[x] != nn) skip(); break;
    case 0x5:
        if (n == 0) { if (v[x] == v[y]) skip(); }
        else if (n == 2 || n == 3) range_io(x, y, n == 3);
        else fault(op);
        break;
    case 0x6: v[x] = (uint8_t)nn; break;
    case 0x7: v[x] = (uint8_t)(v[x] + nn); break;
    case 0x8: math(x, y, n); break;
    case 0x9: if (n) fault(op); else if (v[x] != v[y]) skip(); break;
    case 0xA: c8.i = (uint16_t)nnn; break;
    case 0xB: c8.pc = (uint16_t)(nnn + v[(c8.q.flags & C8_Q_JUMP_VX) ? x : 0]); break;
    case 0xC: v[x] = (uint8_t)(p_rnd(256) & nn); break;
    case 0xD: c8_sprite(v[x], v[y], n); break;
    case 0xE:
        if (nn != 0x9E && nn != 0xA1) { fault(op); break; }
        if (chip8_probe) chip8_probe[v[x] & 15]++;
        if (((c8.keys >> (v[x] & 15)) & 1) == (nn == 0x9E)) skip();
        break;
    default:
        if (op == 0xF000) { c8.i = (uint16_t)((c8.ram[c8.pc] << 8) | c8.ram[(c8.pc + 1) & 0xFFFF]); c8.pc = (uint16_t)(c8.pc + 2); }
        else misc(x, nn, op);
    }
}

void chip8_set_keys(uint16_t held) {
    uint16_t up = (uint16_t)(c8.keys & ~held);
    c8.keys = held;
    if (c8.wait_reg == 0xFF || !up) return;
    for (int k = 0; k < 16; k++)
        if (up >> k & 1) { c8.v[c8.wait_reg] = (uint8_t)k; c8.wait_reg = 0xFF; return; }
}

void chip8_frame(void) {
    for (int z = 0; z < c8.q.tps && !c8.halted && c8.wait_reg == 0xFF; z++) {
        int draw = (c8.q.flags & C8_Q_VBLANK) && (c8.ram[c8.pc] & 0xF0) == 0xD0;
        chip8_step();
        if (draw) break;
    }
    if (c8.dt) c8.dt--;
    if (c8.st) c8.st--;
}
