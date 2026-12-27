/* Checks that the processor with and without the fast instructions (TLCS_SLOW) behaves the same. Usage: fast_slow [programs] [seed] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../tlcs.h"
#include "fast_slow.h"

enum { ROM = 4 * PAGE, SLICES = 60 };
static uint8_t rom[ROM + 16], bios[PAGE + 16], ram[2][PAGE + 16];       /* 16 bytes past a page of code are read */
static uint64_t s = 88172645463325252ull;
static uint32_t rnd(void) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 16); }
static uint32_t sum[2], calls[2];
static int due[2];
static uint8_t in(int c, uint32_t a, int32_t t, int32_t *end) { calls[c]++; sum[c] = sum[c] * 31 + a; if ((a & 63) == 5) *end = t; return (uint8_t)(a * 7 + (uint32_t)t); }
static void out(int c, uint32_t a, uint8_t v, int32_t t, int32_t *end) { calls[c]++; sum[c] = (sum[c] * 31 + a) * 31 + v + (uint32_t)t; if ((a & 63) == 9) *end = t; }
uint8_t io_rd(uint32_t a) { return in(0, a, cpu_cycles, &cpu_end); }
void io_wr(uint32_t a, uint8_t v) { out(0, a, v, cpu_cycles, &cpu_end); }
int io_irq(void) { if (!due[0] || cpu9.iff > 4) return 0; due[0] = 0; tlcs_interrupt(44, 5); return 1; }
void io_swi1(void) { sum[0]++; }
const uint8_t *io_page(uint32_t page) { return rd_page[page]; }
uint8_t slow_io_rd(uint32_t a) { return in(1, a, slow_cpu_cycles, &slow_cpu_end); }
void slow_io_wr(uint32_t a, uint8_t v) { out(1, a, v, slow_cpu_cycles, &slow_cpu_end); }
int slow_io_irq(void) { if (!due[1] || slow_cpu9.iff > 4) return 0; due[1] = 0; slow_tlcs_interrupt(44, 5); return 1; }
void slow_io_swi1(void) { sum[1]++; }
const uint8_t *slow_io_page(uint32_t page) { return slow_rd_page[page]; }

static void make(void) {
    static const uint8_t ONE[] = { 0x20, 0x28, 0x30, 0x38, 0x40, 0x48, 0x58, 0x88, 0x98, 0xA8, 0xB8, 0xC8, 0xD8, 0xE8, 0xC8, 0xD8, 0xE8 };
    static const uint8_t SUB[] = { 0x20, 0x20, 0x30, 0x40, 0x50, 0x60, 0x68, 0x80, 0x88, 0x98, 0xA8, 0xC8, 0xD8, 0xF0, 0xF8, 0x10, 0x38, 0xE8 };
    for (int i = 0; i < ROM;) {
        const uint32_t r = rnd();
        uint8_t c[8];
        int n = 0;
        for (int k = 0; k < 8; k++) c[k] = (uint8_t)rnd();
        switch (r % 16) {
        case 0: n = 1 + (int)(r >> 8) % 5; break;
        case 1: c[0] = (uint8_t)(0x60 | (r >> 8 & 15)); c[1] = (uint8_t)((r >> 16) % 40 - 28); n = 2; break;
        case 2: c[0] = (uint8_t)(0x70 | (r >> 8 & 15)); c[1] = (uint8_t)(r >> 16); c[2] = r & 0x100000 ? 0 : 0xFF; n = 3; break;
        case 3: c[0] = r & 0x100 ? 0xC2 : 0xF2; c[1] = (uint8_t)(r >> 16); c[2] = r & 0x7000 ? 0x40 | (c[2] & 0x3F) : c[2] & 3; c[3] = 0; c[4] = (uint8_t)(SUB[(r >> 24) % sizeof SUB] | (c[4] & 7)); n = 5 + (c[4] >> 3 == 7); break;
        case 4: c[0] = r & 0x100 ? 0xC3 : 0xF3; c[1] = r & 0x200 ? 3 : 7; c[2] = 0xE0 | (c[2] & 0x1C); c[3] = 0xE0 | (c[3] & 0x1F); c[4] = (uint8_t)((r & 0x1000 ? 0x30 : 0x20) | (c[4] & 7)); n = 5; if (r & 0x2000) { c[0] = 0xC3; c[1] = 3; c[4] = 0x3F; n = 6; } break;
        case 5: c[0] = 0xC7; c[1] = r & 0x100 ? 0xE0 | (c[1] & 31) : c[1] & 0x3F; c[2] = (uint8_t)(SUB[(r >> 24) % sizeof SUB] | (c[2] & 7)); n = 3 + (c[2] >> 3 == 0xC8 >> 3); break;
        case 6: c[0] = r & 0x100 ? 0x1D : r & 0x200 ? 0x1E : r & 0x400 ? 0x0E : 0x0B; if (c[0] == 0x1D) { c[2] &= 0x7F; c[3] = 0x20; n = 4; c[2] &= 0xFF; } else if (c[0] == 0x1E) { c[2] = r & 0x800 ? 0 : 0xFF; n = 3; } else n = c[0] == 0x0B ? 3 : 1; break;
        case 7: c[0] = (uint8_t)(0x44 | (r >> 8 & 3)); c[2] = 0x40 | (c[2] & 0x3F); c[3] = c[4] = 0; n = 5; break;
        case 8: c[0] = (uint8_t)(0x40 | (r >> 8 & 3)); c[2] = 0x40 | (c[2] & 0x3F); c[3] = r & 0x7000 ? 0 : c[3]; c[4] = 0; n = 5; break;
        default:
            c[0] = (uint8_t)(ONE[(r >> 8) % sizeof ONE] | (c[0] & 7));
            if (c[0] >= 0xC8) { c[1] = (uint8_t)(SUB[(r >> 24) % sizeof SUB] | (c[1] & 7)); n = 2 + (c[1] >> 3 == 0xC8 >> 3 ? 1 << ((c[0] >> 4) - 0xC) : 0); }
            else if (c[0] >= 0x80) { c[2] = (uint8_t)(SUB[(r >> 24) % sizeof SUB] | (c[2] & 7)); n = 3 + (c[2] >> 3 == 7); }
            else n = c[0] < 0x28 ? 2 : c[0] >= 0x30 && c[0] < 0x38 ? 3 : c[0] >= 0x40 && c[0] < 0x48 ? 5 : 1;
        }
        for (int k = 0; k < n && i < ROM; k++) rom[i++] = c[k];
    }
    for (int i = 0; i < 16; i++) rom[ROM + i] = 0;
}
static int same(void) {
    tlcs_t a = cpu9, b = slow_cpu9;
    memset(a.bank[a.rfp], 0, 16); memset(b.bank[b.rfp], 0, 16);
    return !memcmp(a.r, b.r, sizeof a.r) && !memcmp(a.bank, b.bank, sizeof a.bank) && a.pc == b.pc && a.f == b.f && a.f2 == b.f2 && a.iff == b.iff && a.rfp == b.rfp && a.halted == b.halted
        && !memcmp(a.dmam, b.dmam, 4) && !memcmp(a.dmas, b.dmas, 16) && !memcmp(a.dmad, b.dmad, 16) && !memcmp(a.dmac, b.dmac, 8) && a.intnest == b.intnest
        && cpu_cycles == slow_cpu_cycles && cpu_end == slow_cpu_end && due[0] == due[1] && sum[0] == sum[1] && calls[0] == calls[1] && !memcmp(ram[0], ram[1], PAGE);
}
int main(int argc, char **argv) {
    const int programs = argc > 1 ? atoi(argv[1]) : 2000;
    if (argc > 2) s ^= strtoull(argv[2], 0, 0) * 0x9E3779B97F4A7C15ull;
    uint64_t fast_n = 0;
    uint32_t steps = 0, slow_steps = 0;
    int bad = 0;
    tlcs_reset(); slow_tlcs_reset();
    for (int p = 0; p < programs && bad < 5; p++) {
        if (p % 20 == 0) make();
        for (int i = 0; i < 4; i++) { rd_page[128 + i] = slow_rd_page[128 + i] = rom + i * PAGE; }
        for (int i = 0; i < 64; i++) { const uint32_t v = 0x200000 + rnd() % ROM; memcpy(bios + PAGE - 256 + i * 4, &v, 4); }
        rd_page[PAGES - 1] = slow_rd_page[PAGES - 1] = bios;
        rd_page[1] = wr_page[1] = ram[0]; slow_rd_page[1] = slow_wr_page[1] = ram[1];
        for (int i = 0; i < PAGE; i++) ram[0][i] = (uint8_t)rnd();
        for (int i = 0; i + 4 <= PAGE; i += 8) { const uint32_t v = 0x200000 + rnd() % ROM; memcpy(ram[0] + i, &v, 4); }
        memcpy(ram[1], ram[0], PAGE);
        memset(&cpu9, 0, sizeof cpu9);
        for (int i = 0; i < 8; i++) cpu9.r[i] = 0x4400 + rnd() % 0x3000;
        for (int i = 0; i < 16; i++) cpu9.bank[i / 4][i % 4] = 0x4400 + rnd() % 0x3000;
        cpu9.r[XSP] = (0x5000 + rnd() % 0x1000) & ~7u; cpu9.pc = 0x200000 + rnd() % ROM; cpu9.f = rnd() & TF_ALL; cpu9.iff = rnd() & 7; cpu9.rfp = rnd() & 3;
        slow_cpu9 = cpu9;
        cpu_cycles = slow_cpu_cycles = 0; due[0] = due[1] = 0; sum[0] = sum[1] = calls[0] = calls[1] = 0;
        for (int k = 0; k < SLICES; k++) {
            const int32_t end = cpu_cycles + 1 + (int32_t)(rnd() % (k & 1 ? 40 : 1200));
            const uint32_t pc = cpu9.pc;
            if (rnd() % 4 == 0) due[0] = due[1] = irq_look = slow_irq_look = 1;
            cpu_end = slow_cpu_end = end;
            const uint32_t n0 = tlcs_count, m0 = slow_tlcs_count;
            tlcs_run(); slow_tlcs_run();
            steps += tlcs_count - n0; slow_steps += slow_tlcs_count - m0;
            fast_n += tlcs_count - n0;
            if (same()) continue;
            for (int i = 0; i < 8; i++) if (cpu9.r[i] != slow_cpu9.r[i]) printf("  r%d %08X / %08X\n", i, cpu9.r[i], slow_cpu9.r[i]);
            printf("FAIL program %d slice %d from %06X: PC %06X / %06X, time %d / %d, F %02X / %02X, RAM %s, outside %u / %u, end %d / %d, at %02X %02X %02X %02X %02X\n", p, k, pc, cpu9.pc, slow_cpu9.pc, cpu_cycles, slow_cpu_cycles, cpu9.f, slow_cpu9.f, memcmp(ram[0], ram[1], PAGE) ? "differs" : "equal", calls[0], calls[1], cpu_end, slow_cpu_end, tlcs_rd8(cpu9.pc), tlcs_rd8(cpu9.pc + 1), tlcs_rd8(cpu9.pc + 2), tlcs_rd8(cpu9.pc + 3), tlcs_rd8(cpu9.pc + 4));
            bad++;
            break;
        }
    }
    printf("fast_slow: %d programs, %llu instructions, %u in the slow one, %d different\n", programs, (unsigned long long)fast_n, slow_steps, bad);
    return bad || steps != slow_steps;
}
