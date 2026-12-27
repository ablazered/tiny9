/* Runs tlcs.c and the core of NgpCraft Emulator (Tixul, MIT) on random instructions and compares registers, flags, memory and time. Usage: diff_tlcs LIBNGPC.SO [tests] [seed] [shown] */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../tlcs.h"
#include "ngpc_core.h"

enum { ROM = 1 << 17, LO = 0x4000, HI = 0x6C00 };
static uint8_t rom[ROM + 16], ram[0x4000];
static int outside, n_wr;
static uint32_t wr_at[70000];
static uint64_t s = 88172645463325252ull;
static uint32_t rnd(void) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 16); }

uint8_t io_rd(uint32_t a) { if (a < LO || a >= HI) { outside = 1; return 0; } return ram[a - LO]; }
void io_wr(uint32_t a, uint8_t v) { if (a < LO || a >= HI) { outside = 1; return; } if (n_wr < 70000) wr_at[n_wr++] = a; ram[a - LO] = v; }
int io_irq(void) { return 0; }
void io_swi1(void) {}
const uint8_t *io_page(uint32_t page) { return rd_page[page]; }

#define FN(name) __typeof__(&name) f_##name
static FN(ngpc_create); static FN(ngpc_load_rom); static FN(ngpc_reset); static FN(ngpc_set_cpu); static FN(ngpc_get_cpu); static FN(ngpc_run); static FN(ngpc_read_mem); static FN(ngpc_write_mem);
#define GET(name) if (!(*(void **)&f_##name = dlsym(so, #name))) { puts("no " #name); return 2; }

static struct { int n, bad, badcyc, skip, ref_stop; int cyc_ref, cyc_me; } stat[256][257];
static int kind(const uint8_t *c) {
    const unsigned op = c[0], n = op & 7;
    if (op < 0x80 || op >= 0xF8 || op == 0xF7) return 256;
    if (op < 0xC0) return op & 8 ? c[2] : c[1];
    if (op & 8 && op < 0xF0) return c[1];
    static const uint8_t len[] = { 2, 3, 4 };
    if (n < 3) return c[len[n]];
    if (n == 3) return (c[1] & 3) == 0 ? c[2] : (c[1] & 3) == 1 ? c[4] : c[4];
    return c[2];
}
static int odd_code(unsigned c, unsigned align) { return (c >= 0x40 && c < 0xD0) || (c & align); }
static int no_control(unsigned op, unsigned c) { const unsigned z = (op >> 4) - 0xC; return c < 0x20 ? c & 3 || z != 2 : c < 0x30 ? c & 1 || z != (c & 2 ? 0 : 1) : c != 0x3C || z != 1; }
static int undefined(const uint8_t *c) {
    const unsigned n = c[0] & 7, p = c[0] & 0xF8;
    if ((c[0] & 8 && c[0] >= 0xC8 && c[0] < 0xF0 && (c[1] == 0x2E || c[1] == 0x2F) && no_control(c[0], c[2])) || ((c[0] & 0xCF) == 0xC7 && (c[2] == 0x2E || c[2] == 0x2F) && no_control(c[0], c[3]))) return 1;
    if ((n == 4 || n == 5) && c[0] >= 0xC0 && !(c[0] & 8)) {
        const unsigned reg = c[1] >= 0xE0 ? c[1] >> 2 & 7 : c[1] >> 2 & 3;
        if (reg == (c[2] & 7) || reg == (c[2] & 7) >> 1 || reg == XWA || reg == XSP) return 1;
    }
    if (c[0] == 0xC7) return odd_code(c[1], 0);
    if (c[0] == 0xD7) return odd_code(c[1], 1);
    if (c[0] == 0xE7) return odd_code(c[1], 3);
    if (p != 0xC0 && p != 0xD0 && p != 0xE0 && p != 0xF0) return 0;
    if (n == 3) {
        if (c[1] == 0x13) return 0;
        if ((c[1] & 3) < 2) return odd_code(c[1] & 0xFC, 0);
        return (c[1] != 3 && c[1] != 7) || odd_code(c[2], 3) || odd_code(c[3], c[1] == 7);
    }
    return (n == 4 || n == 5) && (odd_code(c[1] & 0xFC, 0) || (c[1] & 3) == 3);
}
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    void *so = dlopen(argv[1], RTLD_NOW);
    if (!so) { puts(dlerror()); return 2; }
    GET(ngpc_create) GET(ngpc_load_rom) GET(ngpc_reset) GET(ngpc_set_cpu) GET(ngpc_get_cpu) GET(ngpc_run) GET(ngpc_read_mem) GET(ngpc_write_mem)
    const long tests = argc > 2 ? atol(argv[2]) : 1000000;
    if (argc > 3) s ^= strtoull(argv[3], 0, 0) * 0x9E3779B97F4A7C15ull;
    int shown = argc > 4 ? atoi(argv[4]) : 40;
    const int only = argc > 5 ? (int)strtol(argv[5], 0, 16) : -1, only2 = argc > 6 ? (int)strtol(argv[6], 0, 16) : -1;
    tlcs_reset();
    for (int i = 0; i < ROM; i++) rom[i] = (uint8_t)rnd();
    memcpy(rom, " LICENSED BY SNK CORPORATION\x40\0\x20\0", 32);
    for (int p = 0; p < ROM / PAGE; p++) rd_page[(0x200000 >> PAGE_BITS) + p] = rom + p * PAGE;
    ngpc_t *m = f_ngpc_create();
    f_ngpc_load_rom(m, rom, ROM); f_ngpc_reset(m, NGPC_RESET_RAW);
    for (int i = 0; i < HI - LO; i++) ram[i] = (uint8_t)rnd();
    f_ngpc_write_mem(m, LO, ram, HI - LO);
    long bad = 0, compared = 0, badcyc = 0;
    for (long t = 0; t < tests; t++) {
        const uint32_t at = 64 + rnd() % (ROM - 128);
        const uint8_t *c = rom + at;
        const int k = kind(c);
        if (only >= 0 && (c[0] != only || (only2 >= 0 && k != only2))) continue;
        if (undefined(c)) continue;
        ngpc_cpu_t a, b;
        memset(&a, 0, sizeof a);
        const unsigned rfp = rnd() & 3;
        for (int i = 0; i < 8; i++) a.regs[i] = rnd() % 8 ? 0x4400 + rnd() % 0x2000 : rnd();
        if (rnd() % 4 == 0) a.regs[rnd() & 3] = rnd();
        if (rnd() % 4 == 0) a.regs[rnd() & 3] = rnd() & 0xFF;
        a.regs[XSP] = 0x5000 + rnd() % 0x1000;
        a.regs[XBC] = (a.regs[XBC] & 0xFFFF0000) | (rnd() % 2 ? rnd() % 20 : a.regs[XBC] & 0xFFFF);
        for (int i = 0; i < 4; i++) for (int j = 0; j < 8; j++) a.banks[i][j] = j > 3 ? a.regs[j] : 0x4400 + rnd() % 0x2000;
        for (int j = 0; j < 4; j++) a.banks[rfp][j] = a.regs[j];
        a.pc = 0x200000 + at; a.flags = rnd() & TF_ALL; a.alt_flags = rnd() & TF_ALL; a.iff_level = 7; a.rfp = (uint8_t)rfp;
        a.sr_raw = (uint16_t)(0x8800 | 7 << 12 | rfp << 8 | a.flags);
        for (int i = 0; i < 4; i++) { a.cregs[i * 4] = rnd() & 0xFFFFFF; a.cregs[0x10 + i * 4] = rnd() & 0xFFFFFF; a.cregs[0x20 + i * 4] = rnd() & 0xFFFF; a.cregs[0x22 + i * 4] = rnd() & 0xFF; }
        tlcs_t *q = &cpu9;
        memset(q, 0, sizeof *q);
        memcpy(q->r, a.regs, 32);
        for (int i = 0; i < 4; i++) { memcpy(q->bank[i], a.banks[i], 16); q->dmas[i] = a.cregs[i * 4]; q->dmad[i] = a.cregs[0x10 + i * 4]; q->dmac[i] = (uint16_t)a.cregs[0x20 + i * 4]; q->dmam[i] = (uint8_t)a.cregs[0x22 + i * 4]; }
        q->pc = a.pc; q->f = a.flags; q->f2 = a.alt_flags; q->iff = 7; q->rfp = (uint8_t)rfp;
        outside = 0; n_wr = 0; cpu_cycles = 0; irq_look = 0;
        static uint8_t before[0x4000];
        memcpy(before, ram, HI - LO);
        cpu_end = 1; tlcs_run();
        if (k >= 0x10 && k < 0x18 && c[0] >= 0x80 && c[0] < 0xA0 && !(c[0] & 8)) {      /* A repeat instruction stops at the end of the time slice, so the test runs it to completion. Only XHL and XIY are tested as sources. */
            if ((c[0] & 7) != 3 && (c[0] & 7) != 5) { memcpy(ram, before, HI - LO); f_ngpc_write_mem(m, LO, ram, HI - LO); continue; }
            while (q->pc == a.pc && !outside) { cpu_cycles -= 2; cpu_end = cpu_cycles + 1; tlcs_run(); }
        }
        const int cyc = cpu_cycles;
        stat[c[0]][k].n++;
        if (outside) { memcpy(ram, before, HI - LO); stat[c[0]][k].skip++; continue; }
        ngpc_record_t rec; ngpc_summary_t sum;
        memset(&rec, 0, sizeof rec);
        f_ngpc_set_cpu(m, &a);
        f_ngpc_run(m, 1, &rec, 1, &sum);
        f_ngpc_get_cpu(m, &b);
        if (sum.executed != 1 || (rec.status != NGPC_OK && rec.status != NGPC_HALTED)) {
            stat[c[0]][k].ref_stop++;
            memcpy(ram, before, HI - LO); f_ngpc_write_mem(m, LO, ram, HI - LO); f_ngpc_reset(m, NGPC_RESET_RAW); f_ngpc_write_mem(m, LO, ram, HI - LO);
            continue;
        }
        compared++;
        char why[600]; int w = 0; why[0] = 0;
#define DIFF(name, x, y) if ((x) != (y)) w += snprintf(why + w, sizeof why - (size_t)w - 1, " %s %X(ref %X)", name, (unsigned)(x), (unsigned)(y))
        static const char *const rn[8] = { "XWA", "XBC", "XDE", "XHL", "XIX", "XIY", "XIZ", "XSP" };
        for (int i = 0; i < 8; i++) DIFF(rn[i], q->r[i], b.regs[i]);
        DIFF("rfp", q->rfp, b.rfp);
        for (int i = 0; i < 4; i++) if (i != q->rfp) for (int j = 0; j < 4; j++) if (q->bank[i][j] != b.banks[i][j] && w < 400) DIFF("bank", q->bank[i][j], b.banks[i][j]);
        DIFF("PC", q->pc, b.pc); { const unsigned no = k == 0x10 && a.flags & TF_N ? TF_H : 0; DIFF("F", q->f & ~no, b.flags & TF_ALL & ~no); }     /* For DAA after a subtraction, H in tlcs.c is the borrow, so H is not compared. */
         DIFF("F'", q->f2, b.alt_flags & TF_ALL); DIFF("IFF", q->iff, b.iff_level);
        for (int i = 0; i < 4 && w < 400; i++) { DIFF("DMAS", q->dmas[i] & 0xFFFFFF, b.cregs[i * 4] & 0xFFFFFF); DIFF("DMAD", q->dmad[i] & 0xFFFFFF, b.cregs[0x10 + i * 4] & 0xFFFFFF); DIFF("DMAC", q->dmac[i], b.cregs[0x20 + i * 4] & 0xFFFF); DIFF("DMAM", q->dmam[i], b.cregs[0x22 + i * 4] & 0xFF); }
        for (int i = 0; i < n_wr && w < 400; i++) { uint8_t v; f_ngpc_read_mem(m, wr_at[i], &v, 1); if (v != ram[wr_at[i] - LO]) { DIFF("mem", ram[wr_at[i] - LO], v); break; } }
        int resync = w != 0;
        for (int i = 0; i < rec.n_writes && i < NGPC_MAX_ACCESS && w < 400; i++) for (int j = 0; j < rec.writes[i].size && j < 4; j++) {
            const uint32_t x = rec.writes[i].address + (uint32_t)j;
            if (x < LO || x >= HI) { w += snprintf(why + w, 40, " ref wrote %X", x); break; }
            uint8_t v; f_ngpc_read_mem(m, x, &v, 1);
            if (v != ram[x - LO]) { w += snprintf(why + w, 60, " mem[%X] %X(ref %X)", x, ram[x - LO], v); resync = 1; break; }
        }
        /* The reference core counts table states, except for MUL/DIV. The time of a repeat instruction is not compared. */
        const int muldiv = c[0] >= 0xC0 && c[0] < 0xF0 && k >= 0x40 && k < 0x60, repeat = k >= 0x10 && k < 0x18 && k & 1, di = c[0] == 6 && c[1] != 7;
        const int dc = cyc != 2 * rec.cycles && !(muldiv && (cyc == rec.cycles || (k >= 0x50 && b.flags & TF_V))) && !repeat && !di;
        if (dc) { badcyc++; stat[c[0]][k].badcyc++; stat[c[0]][k].cyc_me = cyc; stat[c[0]][k].cyc_ref = rec.cycles; }
        if (w) {
            bad++;
            if (stat[c[0]][k].bad++ == 0 && shown-- > 0) printf("%02X %02X %02X %02X %02X %02X F=%02X A=%08X B=%08X D=%08X H=%08X :%s\n", c[0], c[1], c[2], c[3], c[4], c[5], a.flags, a.regs[0], a.regs[1], a.regs[2], a.regs[3], why);
        }
        if (resync) f_ngpc_write_mem(m, LO, ram, HI - LO);
    }
    printf("compared %ld, different %ld, different time %ld\n", compared, bad, badcyc);
    static const struct { const char *name; int lo, hi, mask; } cl[] = { { "one byte", 0, 0x7F, 0 }, { "mem.b", 0x80, 0x8F, 0 }, { "mem.w", 0x90, 0x9F, 0 }, { "mem.l", 0xA0, 0xAF, 0 }, { "dst", 0xB0, 0xBF, 0 }, { "ea.b", 0xC0, 0xC5, 0 }, { "ea.w", 0xD0, 0xD5, 0 }, { "ea.l", 0xE0, 0xE5, 0 }, { "ea.dst", 0xF0, 0xF5, 0 }, { "code.b", 0xC7, 0xC7, 0 }, { "code.w", 0xD7, 0xD7, 0 }, { "code.l", 0xE7, 0xE7, 0 }, { "reg.b", 0xC8, 0xCF, 0 }, { "reg.w", 0xD8, 0xDF, 0 }, { "reg.l", 0xE8, 0xEF, 0 }, { "swi", 0xF7, 0xFF, 0 } };
    for (unsigned i = 0; i < sizeof cl / sizeof *cl; i++) {
        printf("%s:", cl[i].name);
        for (int k2 = 0; k2 <= 256; k2++) {
            int n = 0, b2 = 0, bc = 0, rs = 0, me = 0, rf = 0;
            for (int o = cl[i].lo; o <= cl[i].hi; o++) {
                if (k2 == 256 && (stat[o][256].bad || stat[o][256].badcyc || stat[o][256].ref_stop)) printf(" [%02X n%d bad%d cyc%d %d/%d stop%d]", o, stat[o][256].n, stat[o][256].bad, stat[o][256].badcyc, stat[o][256].cyc_me, stat[o][256].cyc_ref, stat[o][256].ref_stop);
                n += stat[o][k2].n; b2 += stat[o][k2].bad; bc += stat[o][k2].badcyc; rs += stat[o][k2].ref_stop; if (stat[o][k2].badcyc) { me = stat[o][k2].cyc_me; rf = stat[o][k2].cyc_ref; }
            }
            if (k2 < 256 && (b2 || bc)) printf(" [%02X n%d bad%d cyc%d %d/%d stop%d]", k2, n, b2, bc, me, rf, rs);
        }
        puts("");
    }
    return bad || badcyc || compared < tests / 2;
}
