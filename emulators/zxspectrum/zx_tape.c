/* TAP files and fast loading: ROM LD-BYTES (0x0556) is replaced by a copy from the next block with the expected flag byte. */
#include "zx.h"
#include "plat.h"

static const uint8_t *tap;
static uint32_t tap_len, tap_pos;

void zx_tape_set(const uint8_t *t, uint32_t len) { tap = t; tap_len = len; tap_pos = 0; }
int zx_tape_left(void) {
    int n = 0;
    for (uint32_t p = tap_pos; tap && p + 2 <= tap_len; p += 2 + (tap[p] | tap[p + 1] << 8)) n++;
    return n;
}
int zx_tape_trap(void) {
    if (!tap) return 0;
    uint8_t flag = cpu.Z_A;
    int load = cpu.Z_F & 1, ok = 0;
    uint16_t addr = cpu.ix, want = cpu.Z_DE;
    while (tap_pos + 2 <= tap_len) {
        uint32_t bl = (uint32_t)(tap[tap_pos] | tap[tap_pos + 1] << 8);
        const uint8_t *b = tap + tap_pos + 2;
        if (tap_pos + 2 + bl > tap_len) bl = tap_len - tap_pos - 2;
        tap_pos += 2 + bl;
        if (bl < 2 || b[0] != flag) continue;
        uint32_t have = bl - 2, n = want < have ? want : have;
        for (uint32_t i = 0; load && i < n; i++) {
            uint16_t a = (uint16_t)(addr + i);
            if (a >= 0x4000) zx.mem[a] = b[1 + i];
        }
        zx.scr_dirty = 1;
        cpu.ix = (uint16_t)(addr + n); cpu.Z_DE = (uint16_t)(want - n);
        uint8_t parity = 0;
        for (uint32_t i = 0; i < bl; i++) parity ^= b[i];
        ok = want == have && parity == 0;
        break;
    }
    cpu.Z_F = (uint8_t)((cpu.Z_F & ~1) | ok);
    cpu.pc = (uint16_t)(zx.mem[cpu.sp] | zx.mem[(uint16_t)(cpu.sp + 1)] << 8);
    cpu.sp += 2;
    cpu.t += 10;
    return 1;
}
