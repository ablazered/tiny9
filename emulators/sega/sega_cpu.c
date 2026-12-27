/* Sega 8-bit core: Z80, memory map with Sega and Codemasters bank switching, ports and frame loop, based on Charles MacDonald, "Sega Master System technical information" and the "Development" pages of smspower.org (mappers, port 3F). */
#include "../common/z80_int.h"
#include "sega.h"

enum { MAP_NONE, MAP_SEGA, MAP_CODEMASTERS };
enum { PAGE = 10, PAGES = 64, BANK = 0x4000 };

static const uint8_t *page[PAGES];
static uint8_t ram[0x2000], sram[SG_SRAM], extra[0x2000];
static const uint8_t *rom;
static uint8_t blank[1 << PAGE];
static uint32_t rom_len, rom_id;
static uint16_t ram_mask;
static uint8_t slot[4];                         /* Mapper registers 0xFFFC..0xFFFF (Sega). Slots 0 to 2 are in [1..3]. */
static uint8_t map_kind, machine, sram_used, sram_dirty, sram_on;
static uint8_t pad, port3e, port3f, hlatch, gg_reg[7];
static int lines, nmi, pause_was, sound_n;
static const int16_t *sound;
static const char *err;
void (*sg_debug_putc)(int c);

static void map16(int at, const uint8_t *p) { for (int i = 0; i < 16; i++) page[at * 16 + i] = p + (i << PAGE); }
static void map_rom(int at, uint32_t bank) {
    const uint32_t banks = (rom_len + BANK - 1) / BANK;
    uint32_t full = 1;
    while (full < banks) full <<= 1;
    bank &= full - 1;
    if (bank >= banks) bank %= banks;
    for (int i = 0; i < 16; i++) {
        const uint32_t a = bank * BANK + ((uint32_t)i << PAGE);
        page[at * 16 + i] = a + (1 << PAGE) <= rom_len ? rom + a : blank;
    }
}
static void remap(void) {
    if (port3e & 0x40) { for (int i = 0; i < 48; i++) page[i] = blank; return; }
    map_rom(0, slot[1]); map_rom(1, slot[2]);
    if (map_kind == MAP_SEGA) page[0] = rom;        /* the first 1 KB (the interrupt vectors) is never switched */
    if (sram_on) map16(2, sram + (slot[0] & 4 ? 0x4000 : 0)); else map_rom(2, slot[3]);
}
static void write_low(uint16_t a, uint8_t v) {
    if (map_kind == MAP_SEGA) {
        if (sram_on && a >= 0x8000) {
            uint8_t *p = sram + (slot[0] & 4 ? 0x4000 : 0) + (a & 0x3FFF);
            if (*p != v) { *p = v; sram_dirty = 1; }
        }
    } else if (map_kind == MAP_CODEMASTERS) {
        if ((a & 0x3FFF) == 0) { slot[1 + (a >> 14)] = v; remap(); }
    } else if (machine == SG_1000 && page[a >> PAGE] == extra + (a & 0x1C00)) extra[a & 0x1FFF] = v;       /* cartridges with 8 KB of RAM at 0x8000 */
}
static void write_mapper(int r, uint8_t v) {
    slot[r] = v;
    if (r == 0) { sram_on = v >> 3 & 1; if (sram_on) sram_used = 1; }
    remap();
}
#define FAST inline __attribute__((always_inline))
FAST uint8_t zx_fetch(uint16_t a) { cpu.t += 4; return page[a >> PAGE][a & ((1 << PAGE) - 1)]; }
FAST uint8_t zx_rd(uint16_t a) { cpu.t += 3; return page[a >> PAGE][a & ((1 << PAGE) - 1)]; }
FAST void zx_wr(uint16_t a, uint8_t v) {
    cpu.t += 3;
    if (a >= 0xC000) {
        ram[a & ram_mask] = v;
        if (a >= 0xFFFC && map_kind == MAP_SEGA) write_mapper(a & 3, v);
    } else write_low(a, v);
}

/* Ports are decoded by A7, A6 and A0. */
enum { H_START = 46 };                              /* where a line of the frame starts on the scan line of 342 pixels, in half pixels */
static uint8_t hcount(void) {
    int px = ((cpu.t % SG_LINE_T) * 3 + H_START) / 2;
    if (px >= 342) px -= 342;
    return (uint8_t)((px - 46) >> 1);
}
static uint8_t port_dd(void) {
    uint8_t v = 0xFF;
    if (machine != SG_GG) {                         /* The TH pins read back the levels set by port 3F (export machines). */
        if (!(port3f & 2)) v = (uint8_t)((v & ~0x40) | (port3f & 0x20) << 1);
        if (!(port3f & 8)) v = (uint8_t)((v & ~0x80) | (port3f & 0x80));
    }
    return v;
}
uint8_t zx_in(uint16_t port) {
    cpu.t += 4;
    const uint8_t p = (uint8_t)port;
    switch (p >> 6) {
    case 0:
        if (machine == SG_GG && p < 7) return p == 0 ? (uint8_t)((pad & SG_PAUSE ? 0 : 0x80) | 0x40) : gg_reg[p];
        return 0xFF;
    case 1: return p & 1 ? hlatch : vdp_vcount(cpu.t / SG_LINE_T % lines);
    case 2: return p & 1 ? vdp_status(cpu.t) : vdp_read();
    default:
        if (machine == SG_GG && p != 0xC0 && p != 0xC1 && p != 0xDC && p != 0xDD) return 0xFF;
        if (machine == SG_SMS && port3e & 4) return 0xFF;      /* the I/O chip is switched off */
        return p & 1 ? port_dd() : (uint8_t)~(pad & 0x3F);
    }
}
void zx_out(uint16_t port, uint8_t v) {
    cpu.t += 4;
    const uint8_t p = (uint8_t)port;
    switch (p >> 6) {
    case 0:
        if (machine == SG_GG && p < 7) { gg_reg[p] = v; if (p == 6) psg_stereo(v, cpu.t); return; }
        if (machine == SG_1000) return;
        if (!(p & 1)) { if (machine == SG_SMS && port3e != v) { port3e = v; remap(); } return; }
        else {
            /* TH going from 0 to 1 (an output pin, or an input pin, which is pulled up) latches the H counter */
            if (((v & 0x22) && !(port3f & 0x22)) || ((v & 0x88) && !(port3f & 0x88))) hlatch = hcount();
            port3f = v;
        }
        return;
    case 1: psg_write(v, cpu.t); return;
    case 2: if (p & 1) vdp_ctrl(v, cpu.t); else vdp_data(v); return;
    default: if (sg_debug_putc && p == 0xFD) sg_debug_putc(v);
    }
}
#include "../common/z80_main.c"
#include "../common/z80_cb.c"
#include "../common/z80_ed.c"
#ifndef SEGA_SLOW
#define RD(a) (page[(uint16_t)(a) >> PAGE][(a) & 1023])
#define WR(a, v) do { const uint32_t a_ = (uint16_t)(a), v_ = (v); idle = 0; if (a_ >= 0xC000) { ram[a_ & ram_mask] = (uint8_t)v_; if (a_ >= 0xFFFC && map_kind == MAP_SEGA) write_mapper((int)a_ & 3, (uint8_t)v_); } else write_low((uint16_t)a_, (uint8_t)v_); } while (0)
#define Z_IRQ vdp_irq
#define Z_FIXED(pc) ((pc) < 0xBFFE)
#include "../common/z80_fast.h"
#endif

#ifdef SEGA_TRACE
uint32_t sg_unknown, sg_unknown_at, sg_stuck;        /* Undefined ED opcodes, the address of the first such opcode, and consecutive frames with the Z80 stuck at one address. */
static uint16_t lo_pc, hi_pc;
static void trace(void) {
    const uint8_t op = page[cpu.pc >> PAGE][cpu.pc & 1023], o2 = page[(uint16_t)(cpu.pc + 1) >> PAGE][(cpu.pc + 1) & 1023];
    if (!cpu.halted && op == 0xED && !((o2 >> 6 == 1 && o2 != 0x77 && o2 != 0x7F) || (o2 >= 0xA0 && o2 < 0xC0 && (o2 & 7) < 4))) if (!sg_unknown++) sg_unknown_at = cpu.pc;
}
#else
#define trace() ((void)0)
#endif

static void run_to(int32_t end) {
    while (cpu.t < end) {
        if (nmi && !cpu.ei) {
            nmi = 0;
            if (cpu.halted) { cpu.halted = 0; cpu.pc++; }
            cpu.iff1 = 0;
            push16(cpu.pc);
            cpu.pc = cpu.wz = 0x66; cpu.t += 5;
        }
        if (vdp_irq && cpu.iff1 && !cpu.ei) z80_irq();
        if (cpu.halted && !vdp_irq) {
            const int32_t n = (end - cpu.t + 3) / 4;
            cpu.t += n * 4; cpu.r = (uint8_t)((cpu.r & 0x80) | ((cpu.r + n) & 0x7F));
            return;
        }
#ifndef SEGA_SLOW
        if (!cpu.ei) { z80_run(end); if (cpu.t >= end || (vdp_irq && cpu.iff1)) continue; }     /* z80_step() runs the instructions that z80_run() lacks and the instruction after EI. */
#endif
        trace();
        z80_step();
    }
}
void sg_frame(int buttons, int render) {
    pad = (uint8_t)buttons;
    const int pause = buttons & SG_PAUSE;
    if (pause && !pause_was && machine != SG_GG) nmi = 1;
    pause_was = pause;
#ifdef SEGA_TRACE
    sg_stuck = !cpu.iff1 && (cpu.halted || hi_pc - lo_pc < 4) ? sg_stuck + 1 : 0;
    lo_pc = hi_pc = cpu.pc;
#endif
    for (int l = 0; l < lines; l++) {
        const int due = vdp_line(l, lines, render);
        if (due >= 0) { run_to(l * SG_LINE_T + due); vdp_due(); }
        run_to((l + 1) * SG_LINE_T);
#ifdef SEGA_TRACE
        if (cpu.pc < lo_pc) lo_pc = cpu.pc;
        if (cpu.pc > hi_pc) hi_pc = cpu.pc;
#endif
    }
    sound_n = psg_end_frame(cpu.t, lines * SG_LINE_T, &sound);
    cpu.t -= lines * SG_LINE_T;
}
static uint32_t crc32(const uint8_t *p, uint32_t n) {
    static uint32_t tab[256];
    if (!tab[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; tab[i] = c; }
    uint32_t c = 0xFFFFFFFFu, i = 0;
    for (; i + 8 <= n; i += 8)
        for (int k = 0; k < 8; k += 4) {
            c = tab[(c ^ p[i + (uint32_t)k]) & 255] ^ c >> 8; c = tab[(c ^ p[i + (uint32_t)k + 1]) & 255] ^ c >> 8;
            c = tab[(c ^ p[i + (uint32_t)k + 2]) & 255] ^ c >> 8; c = tab[(c ^ p[i + (uint32_t)k + 3]) & 255] ^ c >> 8;
        }
    for (; i < n; i++) c = tab[(c ^ p[i]) & 255] ^ c >> 8;
    return ~c;
}
static int is_codemasters(void) {
    if (rom_len < 0x10000) return 0;
    const uint32_t sum = (uint32_t)rom[0x7FE6] | (uint32_t)rom[0x7FE7] << 8, neg = (uint32_t)rom[0x7FE8] | (uint32_t)rom[0x7FE9] << 8;
    return sum && sum + neg == 0x10000;
}
int sg_load(const uint8_t *data, uint32_t len, int kind, int pal) {
    err = 0;
    if (kind < SG_SMS || kind > SG_1000) { err = "unknown machine"; return -1; }
    if (len >= 0x4200 && len % 0x4000 == 512) { data += 512; len -= 512; }        /* the header some copiers put before the ROM */
    if (len < 0x400) { err = "the file is too short for a ROM"; return -1; }
    if (len > SG_ROM_MAX) { err = "the ROM is larger than 1 MB"; return -1; }
    rom = data; rom_len = len; machine = (uint8_t)kind; lines = pal ? 313 : 262;
    rom_id = crc32(rom, rom_len);
    for (unsigned i = 0; i < sizeof ram; i++) ram[i] = 0;
    for (unsigned i = 0; i < sizeof extra; i++) extra[i] = 0;
    for (unsigned i = 0; i < sizeof sram; i++) sram[i] = 0;
    for (unsigned i = 0; i < sizeof blank; i++) blank[i] = 0xFF;
    ram_mask = kind == SG_1000 ? 0x3FF : 0x1FFF;
    map_kind = kind == SG_1000 ? MAP_NONE : is_codemasters() ? MAP_CODEMASTERS : MAP_SEGA;
    slot[0] = 0; slot[1] = 0; slot[2] = 1; slot[3] = map_kind == MAP_CODEMASTERS ? 0 : 2;
    sram_on = sram_used = sram_dirty = 0; port3e = kind == SG_1000 ? 0 : 0xAB;
    remap();
    if (kind == SG_1000 && rom_len <= 0x8000) for (int i = 0; i < 16; i++) page[32 + i] = extra + ((i & 7) << PAGE);
    for (int i = 0; i < 16; i++) page[48 + i] = ram + ((i << PAGE) & ram_mask);
    if (kind != SG_1000) { ram[0] = 0xAB; ram[0x1FFC] = 0; ram[0x1FFD] = 0; ram[0x1FFE] = 1; ram[0x1FFF] = 2; }     /* RAM values left by the BIOS. */
    pad = 0; port3f = 0xFF; hlatch = 0; nmi = pause_was = sound_n = 0;
    static const uint8_t GG[7] = { 0xC0, 0x7F, 0xFF, 0x00, 0xFF, 0x00, 0xFF };
    for (int i = 0; i < 7; i++) gg_reg[i] = GG[i];
    z80_reset();
    cpu.pc = 0; cpu.sp = 0xDFF0; cpu.im = 1; cpu.iff1 = cpu.iff2 = 0;
    vdp_reset(kind, pal);
    psg_reset(kind == SG_1000);
    return 0;
}
const char *sg_error(void) { return err; }
int sg_sound(const int16_t **o) { *o = sound; return sound_n; }
int sg_machine(void) { return machine; }
int sg_lines(void) { return lines; }
uint32_t sg_id(void) { return rom_id; }
uint8_t *sg_sram(uint32_t *len) { *len = sram_used ? SG_SRAM : 0; return sram; }
int sg_sram_dirty(void) { const int d = sram_dirty; sram_dirty = 0; return d; }
void sg_state_hash(uint32_t *h) { for (unsigned i = 0; i < sizeof ram; i++) *h = (*h ^ ram[i]) * 16777619u; *h = (*h ^ cpu.pc) * 16777619u; }
