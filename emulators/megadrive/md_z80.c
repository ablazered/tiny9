#include "../common/z80_int.h"
#include "md.h"

uint8_t mz_ram[0x2000], mz_int, mz_stopped;
static uint32_t bank;                               /* Bank of the 68000 memory window: bits 15..23 of the address. */

#define FAST inline __attribute__((always_inline))
static uint8_t high_read(uint32_t a) {
    if (a >= 0x8000) {
        const uint32_t m = bank | (a & 0x7FFF), v = md_read16(m);
        return (uint8_t)(m & 1 ? v : v >> 8);
    }
    if (a < 0x6000) return ym_status(cpu.t);
    return 0xFF;
}
static void high_write(uint32_t a, uint8_t v) {
    if (a >= 0x8000) { bus_write8(bank | (a & 0x7FFF), v); return; }
    if (a < 0x6000) ym_write(a & 3, v, cpu.t);
    else if (a < 0x6100) bank = (bank >> 1 | (uint32_t)(v & 1) << 23) & 0xFF8000;
    else if (a >= 0x7F00 && a < 0x7F20) { if ((a & 0x19) == 0x11) psg_write(v, cpu.t); }
}
FAST uint8_t zx_fetch(uint16_t a) { cpu.t += 4; return a < 0x4000 ? mz_ram[a & 0x1FFF] : high_read(a); }
FAST uint8_t zx_rd(uint16_t a) { cpu.t += 3; return a < 0x4000 ? mz_ram[a & 0x1FFF] : high_read(a); }
FAST void zx_wr(uint16_t a, uint8_t v) { cpu.t += 3; if (a < 0x4000) mz_ram[a & 0x1FFF] = v; else high_write(a, v); }
uint8_t zx_in(uint16_t port) { (void)port; cpu.t += 4; return 0xFF; }
void zx_out(uint16_t port, uint8_t v) { (void)port; (void)v; cpu.t += 4; }
#include "../common/z80_main.c"
#include "../common/z80_cb.c"
#include "../common/z80_ed.c"
#define RD(a) ((uint16_t)(a) < 0x4000 ? mz_ram[(a) & 0x1FFF] : (idle = 0, cpu.t = t, high_read((uint16_t)(a))))
#define WR(a, v) do { const uint32_t a_ = (uint16_t)(a), v_ = (v); idle = 0; if (a_ < 0x4000) mz_ram[a_ & 0x1FFF] = (uint8_t)v_; else { cpu.t = t; high_write(a_, (uint8_t)v_); } } while (0)
#define Z_IRQ mz_int
#define Z_FIXED(pc) (((de) & 0x3FFF & ~1u) != ((pc) & 0x3FFF & ~1u) && ((de) & 0x3FFF & ~1u) != (((pc) + 1) & 0x3FFF & ~1u))
#include "../common/z80_fast.h"

int32_t mz_now(void) { return cpu.t; }
void mz_reset(void) { const int32_t t = cpu.t; z80_reset(); cpu.t = t; cpu.pc = 0; cpu.iff1 = cpu.iff2 = 0; cpu.im = 0; bank = 0; ym_reset_at(t); }        /* The Z80 reset line also resets the YM2612. */
void mz_power(void) {
    for (unsigned i = 0; i < sizeof mz_ram; i++) mz_ram[i] = 0;
    z80_reset(); cpu.t = 0; cpu.pc = 0; bank = 0; mz_int = 0; mz_stopped = 2;
}
void mz_run(int32_t until) {
    if (mz_stopped) { if (cpu.t < until) cpu.t = until; return; }
    while (cpu.t < until) {
        if (mz_int && cpu.iff1 && !cpu.ei) z80_irq();
        if (cpu.halted && !(mz_int && cpu.iff1)) {
            const int32_t n = (until - cpu.t + 3) / 4;
            cpu.t += n * 4; cpu.r = (uint8_t)((cpu.r & 0x80) | ((cpu.r + n) & 0x7F));
            return;
        }
        if (!cpu.ei) { z80_run(until); if (cpu.t >= until || (mz_int && cpu.iff1)) continue; }
        z80_step();
    }
}
void mz_end_frame(int32_t frame_t) { cpu.t -= frame_t; }
uint8_t mz_read(uint32_t a) {
    if (a < 0x4000) return mz_ram[a & 0x1FFF];
    if (a < 0x6000) return ym_status(cpu.t);
    return 0xFF;
}
void mz_write(uint32_t a, uint8_t v) {
    if (a < 0x4000) mz_ram[a & 0x1FFF] = v;
    else if (a < 0x8000) high_write(a, v);
}
