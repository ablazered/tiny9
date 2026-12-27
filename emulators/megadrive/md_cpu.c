/* Sources: Sega, "Genesis Software Manual" and Charles MacDonald, "Sega Genesis hardware notes". */
#include "md.h"
#include "m68k.h"
#include "m68kconf.h"

enum { PAGE = 1 << M68K_PAGE_BITS, PER_SLOT = MD_SLOT / PAGE, SLOTS = MD_BUFFER / MD_SLOT, BANKS = MD_ROM_MAX / MD_SLOT, LINE = 488 };
const uint8_t *m68k_rd[M68K_PAGES];
uint8_t *m68k_wr[M68K_PAGES];
uint8_t md_ram[0x10000] __attribute__((aligned(4)));
md_counts md_count;
static uint8_t slot[SLOTS][MD_SLOT] __attribute__((aligned(4)));
static uint8_t slot_of[BANKS];                      /* Per ROM piece: the number of its slot plus 1, or 0 for none. */
static uint8_t in_slot[SLOTS];
static int next_slot;
static uint8_t window[8];
static uint32_t rom_len;
static md_read_fn read_rom;
static int smd;                                     /* The file is a Super Magic Drive dump: 16 KB blocks with the odd bytes first. */
static uint8_t sram[MD_SRAM], sram_kind, sram_on, sram_used, sram_dirty;       /* sram_kind: 0 none, 1 even bytes, 2 odd bytes, 3 both. */
static uint32_t sram_from, sram_to, id;
static uint8_t pad, pad_ctrl[3], pad_data[3], version, pal;
static int lines, line, line_done, running, sliced, stuck, sound_n;
static const int16_t *sound;
static int16_t mixed[PSG_OUT_MAX];
static int32_t dc_x, dc_y;                          /* High-pass filter state. The filter removes the constant offset of the YM2612 output. */
static uint32_t lo_pc, hi_pc;
static const char *err;

static void unmap_bank(int bank) {
    for (int w = 0; w < 8; w++) for (int k = 0; k < 8; k++) if (window[w] * 8 + k == bank) for (int i = 0; i < PER_SLOT; i++) m68k_rd[(w * 8 + k) * PER_SLOT + i] = 0;
}
static void prepare(uint8_t *d) {
    static uint8_t half[0x2000];
    if (smd) for (uint8_t *b = d; b < d + MD_SLOT; b += 0x4000) {
        for (int i = 0; i < 0x2000; i++) half[i] = b[i];                                      /* Save the odd bytes first. The loop below reads each even byte before overwriting its position. */
        for (int i = 0; i < 0x2000; i++) { const uint8_t even = b[0x2000 + i]; b[i * 2 + 1] = even; b[i * 2] = half[i]; }
    } else {
        uint32_t *const w = (uint32_t *)(void *)d;
        for (int i = 0; i < MD_SLOT / 4; i++) { const uint32_t v = w[i]; w[i] = (v & 0x00FF00FFu) << 8 | (v >> 8 & 0x00FF00FFu); }
    }
}
uint8_t *md_buffer(void) { return slot[0]; }
static const uint8_t *bank_data(int bank) {
    if ((uint32_t)bank * MD_SLOT >= rom_len) return 0;
    if (slot_of[bank]) return slot[slot_of[bank] - 1];
    const int s = next_slot;
    next_slot = (next_slot + 1) % SLOTS;
    if (in_slot[s]) { unmap_bank(in_slot[s] - 1); slot_of[in_slot[s] - 1] = 0; }
    uint8_t *const d = slot[s];
    const uint32_t at = (uint32_t)bank * MD_SLOT, n = rom_len - at < MD_SLOT ? rom_len - at : MD_SLOT;
    const int got = read_rom(at, d, n);
    for (uint32_t i = got > 0 ? (uint32_t)got : 0; i < MD_SLOT; i++) d[i] = 0xFF;
    prepare(d);
    in_slot[s] = (uint8_t)(bank + 1); slot_of[bank] = (uint8_t)(s + 1);
    md_count.loads++;
    return d;
}
static int in_sram(uint32_t a) { return sram_kind && sram_on && a >= sram_from && a <= sram_to; }
static const uint8_t *rom_page(uint32_t a) {
    const uint32_t p = a >> M68K_PAGE_BITS;
    const uint8_t *d = bank_data(window[a >> 19] * 8 + (a >> 16 & 7));
    if (!d) return 0;
    d += (a & (MD_SLOT - 1)) & ~(uint32_t)(PAGE - 1);
    if (!(sram_kind && sram_on && (a | (PAGE - 1)) >= sram_from && (a & ~(uint32_t)(PAGE - 1)) <= sram_to)) m68k_rd[p] = d;
    return d;
}
static void remap_rom(void) { for (int i = 0; i < 0x400000 / PAGE; i++) m68k_rd[i] = 0; }
static uint32_t sram_index(uint32_t a) { return (sram_kind == 3 ? a - sram_from : (a - sram_from) >> 1) & (MD_SRAM - 1); }

static void strange(uint32_t a) { if (!md_count.strange++) md_count.strange_at = a; }
static int32_t z_time(void) { return (line * 3420 + (line_done + (running ? m68k_cycles_run() : 0)) * 7) / 15; }
int md_line_cycle(void) { const int c = line_done + (running ? m68k_cycles_run() : 0); return c < 0 ? 0 : c > LINE - 1 ? LINE - 1 : c; }
static void slice_end(void) { if (running) { sliced = 1; m68k_end_timeslice(); } }
void md_irq_changed(void) { slice_end(); }
void md_steal(void) { slice_end(); }
static uint8_t pad_port(int n) {
    uint8_t v = 0x7F;
    if (n == 0) {                                   /* Only a three-button pad is emulated. TH selects which half of the buttons is read. */
        const int th = pad_ctrl[0] & 0x40 ? pad_data[0] & 0x40 : 0x40;
        v = th ? (uint8_t)(0x40 | (~pad & 0x3F)) : (uint8_t)((~pad & 3) | (~pad >> 2 & 0x30));
    }
    return (uint8_t)((pad_data[n] & (pad_ctrl[n] | 0x80)) | (v & ~pad_ctrl[n] & 0x7F));
}
static uint8_t io_read(uint32_t a) {
    switch (a >> 1 & 15) {
    case 0: return version;
    case 1: case 2: case 3: return pad_port((int)(a >> 1 & 15) - 1);
    case 4: case 5: case 6: return pad_ctrl[(a >> 1 & 15) - 4];
    case 7: case 10: case 13: return 0xFF;
    default: return 0;
    }
}
static void io_write(uint32_t a, uint8_t v) {
    const int r = (int)(a >> 1 & 15);
    if (r >= 1 && r <= 3) pad_data[r - 1] = v; else if (r >= 4 && r <= 6) pad_ctrl[r - 4] = v;
}
unsigned bus_read16(unsigned a) {
    a &= 0xFFFFFE;
    if (a < 0x400000) {
        if (in_sram(a)) {
            if (sram_kind == 3) return (unsigned)sram[sram_index(a)] << 8 | sram[sram_index(a + 1)];
            const unsigned v = sram[sram_index(a)];
            return v << 8 | v;
        }
        const uint8_t *p = rom_page(a);
        return p ? *(const uint16_t *)(const void *)(p + (a & (PAGE - 1))) : 0xFFFF;
    }
    if (a >= 0xE00000) return *(const uint16_t *)(const void *)(md_ram + (a & 0xFFFE));
    if (a >= 0xC00000 && (a & 0xE700E0) == 0xC00000) return mv_read(a & 31);
    if (a >= 0xA00000 && a < 0xA10000) { mz_run(z_time()); const unsigned v = mz_read(a & 0x7FFF); return v << 8 | v; }
    if (a >= 0xA10000 && a < 0xA10020) { const unsigned v = io_read(a); return v << 8 | v; }
    if (a >= 0xA11100 && a < 0xA11200) return mz_stopped == 1 ? 0x0000 : 0x0100;                /* 0 means that the Z80 bus is free for the 68000. */
    if (a >= 0xA13000 && a < 0xA14004) return 0xFFFF;
    if (a >= 0xA11200 && a < 0xA11300) return 0;
    strange(a);
    return 0;
}
unsigned bus_read8(unsigned a) {
    a &= 0xFFFFFF;
    if (a >= 0xA00000 && a < 0xA10000) { mz_run(z_time()); return mz_read(a & 0x7FFF); }
    if (in_sram(a) && sram_kind != 3 && (a & 1) != (sram_kind == 2)) return 0xFF;
    const unsigned v = bus_read16(a);
    return a & 1 ? v & 255 : v >> 8;
}
static void z80_lines(uint32_t a, unsigned v) {
    mz_run(z_time());
    if (a < 0xA11200) mz_stopped = (uint8_t)((mz_stopped & 2) | (v & 1));
    else {
        if (!(v & 1) && !(mz_stopped & 2)) mz_reset();
        mz_stopped = (uint8_t)((mz_stopped & 1) | (v & 1 ? 0 : 2));
    }
}
static void sram_write(uint32_t a, uint8_t v) {
    if (sram_kind != 3 && (a & 1) != (sram_kind == 2)) return;
    uint8_t *p = &sram[sram_index(a)];
    if (*p != v) { *p = v; sram_dirty = 1; }
    sram_used = 1;
}
void bus_write8(unsigned a, unsigned v) {
    a &= 0xFFFFFF;
    if (a >= 0xE00000) { md_ram[(a & 0xFFFF) ^ 1] = (uint8_t)v; return; }
    if (a < 0x400000) { if (in_sram(a)) sram_write(a, (uint8_t)v); return; }
    if (a >= 0xC00000 && (a & 0xE700E0) == 0xC00000) {
        if ((a & 0x18) == 0x10) { if (a & 1) psg_write((uint8_t)v, z_time()); } else mv_write(a & 31, v << 8 | v);
        return;
    }
    if (a >= 0xA00000 && a < 0xA10000) { mz_run(z_time()); mz_write(a & 0x7FFF, (uint8_t)v); return; }
    if (a >= 0xA10000 && a < 0xA10020) { io_write(a, (uint8_t)v); return; }
    if (a >= 0xA11100 && a < 0xA11300) { if (!(a & 1)) z80_lines(a, v); return; }
    if (a >= 0xA13000 && a < 0xA13100) {
        if (a == 0xA130F1) { sram_on = v & 1; remap_rom(); }
        else if (a > 0xA130F2 && a & 1) {
            const int w = (int)(a >> 1 & 7);
            const uint32_t banks = (rom_len + 0x7FFFF) >> 19;
            window[w] = (uint8_t)(banks ? (v & 63) % banks : 0);
            for (int i = 0; i < 0x80000 / PAGE; i++) m68k_rd[w * (0x80000 / PAGE) + i] = 0;
        }
        return;
    }
    if (a >= 0xA14000 && a < 0xA14104) return;
    strange(a);
}
void bus_write16(unsigned a, unsigned v) {
    a &= 0xFFFFFE;
    if (a >= 0xE00000) { *(uint16_t *)(void *)(md_ram + (a & 0xFFFE)) = (uint16_t)v; return; }
    if (a >= 0xC00000 && (a & 0xE700E0) == 0xC00000) { if ((a & 0x18) == 0x10) psg_write((uint8_t)v, z_time()); else mv_write(a & 31, v); return; }
    if (a >= 0xA11100 && a < 0xA11300) { z80_lines(a, v >> 8); return; }
    if (a >= 0xA00000 && a < 0xA10000) { bus_write8(a, v >> 8); return; }
    if (a >= 0xA10000 && a < 0xA10020) { io_write(a, (uint8_t)v); return; }
    if (a < 0x400000 && in_sram(a) && sram_kind == 3) { sram_write(a, (uint8_t)(v >> 8)); sram_write(a + 1, (uint8_t)v); return; }
    bus_write8(a | 1, v & 255);
}
uint32_t md_read16(uint32_t a) { a &= 0xFFFFFE; const uint8_t *p = m68k_rd[a >> M68K_PAGE_BITS]; return p ? *(const uint16_t *)(const void *)(p + (a & (PAGE - 1))) : bus_read16(a); }

int md_int_ack(int level) { mv_irq_taken(level); slice_end(); return (int)M68K_INT_ACK_AUTOVECTOR; }
int md_illegal(int opcode) { (void)opcode; if (!md_count.unknown_ops++) md_count.unknown_at = m68k_get_reg(0, M68K_REG_PPC); return 0; }
static void run_68k(int until) {
    while (line_done < until) {
        m68k_set_irq((unsigned)mv_irq());
        m68k_set_irq((unsigned)mv_irq());           /* The first call may take the interrupt. The second call updates the level after that. */
        running = 1; sliced = 0;
        line_done += m68k_execute(until - line_done);
        running = 0;
        if (sliced && line_done < LINE) line_done += mv_debt_now(LINE - line_done);
    }
}
void md_frame(int buttons, int render) {
    pad = (uint8_t)buttons;
    const uint32_t frame_t = (uint32_t)lines * MD_LINE_T;
    for (line = 0; line < lines; line++) {
        const int taken = mv_line(line, render);
        if (taken > line_done) line_done = taken > LINE ? LINE : taken;
        if (line == mv_height()) {
            run_68k(108);
            mv_frame_irq();
            mz_run(line * MD_LINE_T + 50);
            mz_int = 1;
            run_68k(LINE);
            mz_run(line * MD_LINE_T + 50 + 171);
            mz_int = 0;
        } else run_68k(LINE);
        mz_run((line + 1) * MD_LINE_T);
        line_done -= LINE;
        const uint32_t pc = m68k_get_reg(0, M68K_REG_PC);
        if (pc < lo_pc) lo_pc = pc;
        if (pc > hi_pc) hi_pc = pc;
    }
    stuck = hi_pc - lo_pc < 8 && (m68k_get_reg(0, M68K_REG_SR) & 0x700) == 0x700 ? stuck + 1 : 0;
    lo_pc = 0xFFFFFFFF; hi_pc = 0;
    const int16_t *fm, *psg;
    const int32_t t = (int32_t)frame_t;
    const int n = ym_end_frame(t, t, &fm), k = psg_end_frame(t, t, &psg);
    sound_n = n < k ? n : k;
    for (int i = 0; i < sound_n; i++) {
        const int32_t x = (int32_t)fm[i] + psg[i] * 11 / 32, v = x - dc_x + dc_y - (dc_y >> 8);
        dc_x = x; dc_y = v;
        mixed[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    sound = mixed;
    mz_end_frame(t);
}
int md_sound(const int16_t **o) { *o = sound; return sound_n; }
void md_sound_rate(int32_t s) { psg_rate(s); ym_rate(s); }
int md_stuck(void) { return stuck; }
int md_pal(void) { return pal; }
int md_lines(void) { return lines; }
uint32_t md_id(void) { return id; }
uint8_t *md_sram(uint32_t *len) { *len = sram_used ? MD_SRAM : 0; return sram; }
int md_sram_dirty(void) { const int d = sram_dirty; sram_dirty = 0; return d; }
const char *md_error(void) { return err; }

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void header(void) {
    uint8_t h[0x200];
    const uint8_t *d = bank_data(0);
    for (int i = 0; i < 0x200; i++) h[i] = d[i ^ 1];
    id = 2166136261u ^ rom_len;
    for (int i = 0x100; i < 0x200; i++) id = (id ^ h[i]) * 16777619u;
    /* The region field holds letters or one hexadecimal digit of bit flags (1 Japan, 4 America, 8 Europe). */
    int jp = 0, us = 0, eu = 0;
    for (int i = 0x1F0; i < 0x1F3; i++) { jp |= h[i] == 'J'; us |= h[i] == 'U'; eu |= h[i] == 'E'; }
    if (!jp && !us && !eu) {
        const int c = h[0x1F0], v = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 4;
        jp = v & 1; us = v & 4; eu = v & 8;
    }
    pal = eu && !us && !jp;
    version = (uint8_t)(us || eu || !jp ? pal ? 0xE0 : 0xA0 : 0x20);
    sram_kind = 0; sram_on = 0; sram_from = sram_to = 0;
    if (h[0x1B0] == 'R' && h[0x1B1] == 'A') {
        const uint32_t from = be32(h + 0x1B4), to = be32(h + 0x1B8);
        if (from >= 0x200000 && from < 0x400000 && to >= from) {
            sram_kind = (h[0x1B2] & 0x18) == 0x18 ? 2 : (h[0x1B2] & 0x18) == 0x10 ? 1 : 3;
            sram_from = from & ~1u; sram_to = to | 1;
            sram_on = rom_len <= sram_from;
        }
    }
}
int md_is_rom(void) {
    static const char NAME[] = "SEGA";
    for (uint32_t at = 0x100; at < 0x102; at++) {
        int same = 1;
        for (uint32_t i = 0; i < 4; i++) { const uint32_t w = md_read16(at + i); same &= ((at + i) & 1 ? w & 255 : w >> 8) == (uint32_t)NAME[i]; }
        if (same) return 1;
    }
    return 0;
}
int md_load(md_read_fn read, uint32_t len, int interleaved, int at) {
    err = 0;
    if (len < 0x200) { err = "the file is too short for a ROM"; return -1; }
    if (len > MD_ROM_MAX) { err = "the ROM is larger than 5 MB"; return -1; }
    read_rom = read; rom_len = len; smd = interleaved;
    for (int i = 0; i < BANKS; i++) slot_of[i] = 0;
    for (int i = 0; i < SLOTS; i++) in_slot[i] = 0;
    for (int i = 0; i < 8; i++) window[i] = (uint8_t)i;
    next_slot = 0;
    if (!read) for (int b = 0; (uint32_t)b * MD_SLOT < len; b++) {            /* Without a read function, the file is already in md_buffer(). Each piece moves down to its slot. */
        uint8_t *const d = slot[b];
        const uint32_t from = (uint32_t)b * MD_SLOT, n = len - from < MD_SLOT ? len - from : MD_SLOT;
        for (uint32_t i = 0; i < n; i++) d[i] = d[i + (uint32_t)at];
        if (n < MD_SLOT) for (uint32_t i = n; i < MD_SLOT; i++) d[i] = 0xFF;
        prepare(d);
        in_slot[b] = slot_of[b] = (uint8_t)(b + 1);
    }
    for (int i = 0; i < M68K_PAGES; i++) { m68k_rd[i] = 0; m68k_wr[i] = 0; }
    for (int i = 0xE00000 / PAGE; i < M68K_PAGES; i++) m68k_rd[i] = m68k_wr[i] = md_ram + (i % (0x10000 / PAGE)) * PAGE;
    for (unsigned i = 0; i < sizeof md_ram; i++) md_ram[i] = 0;
    for (unsigned i = 0; i < sizeof sram; i++) sram[i] = 0xFF;
    sram_used = sram_dirty = 0;
    header();
    md_count = (md_counts){ 0, 0, 0, 0, 0 };
    lines = pal ? 313 : 262;
    pad = 0; for (int i = 0; i < 3; i++) { pad_ctrl[i] = 0; pad_data[i] = 0; }
    line = line_done = running = sliced = stuck = sound_n = 0;
    lo_pc = 0xFFFFFFFF; hi_pc = 0;
    mv_reset(pal); ym_reset(); psg_reset(0); mz_power();
    static int made;
    if (!made) { m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68000); made = 1; }
    m68k_pulse_reset();
    return 0;
}
void md_state_hash(uint32_t *h) {
    for (unsigned i = 0; i < sizeof md_ram; i++) *h = (*h ^ md_ram[i]) * 16777619u;
    for (int r = M68K_REG_D0; r <= M68K_REG_SR; r++) *h = (*h ^ m68k_get_reg(0, (m68k_register_t)r)) * 16777619u;
}
