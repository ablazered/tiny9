/* TMP95C061 memory map, timers, interrupts, DMA, Z80, frame loop. Sources: Toshiba data sheet, NgpCraft Emulator (Tixul, MIT) */
#include "../common/z80_int.h"
#include "ngp.h"

uint8_t ng_io[256], ng_ram[PAGE + 16];
#define IO ng_io
static const char *err;
static const uint8_t *bios = ng_bios;
enum { I_INT0 = 8, I_ALARM = 10, I_VBLANK = 11, I_Z80 = 12, I_T0 = 16, I_RX = 24, I_TX = 25, I_AD = 28, I_DMA_END = 29, I_FIRST = 8, I_LAST = 32 };
static uint32_t pending;
static const uint8_t LEVEL[I_LAST - I_FIRST + 1] = {        /* Per interrupt: the level register minus 0x70, with bit 7 set for the high half. 0xFF: no such line. */
    0x00, 0xFF, 0x00, 0x01, 0x81, 0xFF, 0xFF, 0xFF, 0x03, 0x83, 0x04, 0x84, 0xFF, 0xFF, 0xFF, 0xFF, 0x07, 0x87, 0xFF, 0xFF, 0x80, 0x09, 0x89, 0x0A, 0x8A,
};
static uint8_t t_count[4], to3, vint_done;
static uint16_t t16[2];
static uint32_t prescaler;
static int32_t done;                                /* Cycles of the current line up to which the timers have run. */
static int line;
static uint8_t z_run, z_irq, z_nmi;
static int32_t z_base;                              /* Main processor cycles from the start of the frame to the start of the line. */
static uint8_t joy, frames;
static const int16_t *sound;
static int sound_n;

static void raise(int n) { pending |= 1u << (n - I_FIRST); irq_look = 1; }

static int32_t z_now(void) { return (z_base + cpu_cycles) >> 1; }
/* A Z80 loop that repeats with equal registers and no writes is a wait loop. Its time is skipped until a read byte changes or an IRQ comes. */
static struct { uint8_t n, open, asleep; uint16_t at[8]; uint8_t v[8]; int32_t t, turn; uint16_t pc; z80_t was; } nap;
static uint8_t z_byte(uint16_t a) { return a < 0x4000 ? ng_ram[0x3000 + (a & 0xFFF)] : a < 0x8000 ? 0xFF : a < 0xC000 ? IO[0xBC] : 0; }
static void z_back(void) {
    if (nap.open && nap.pc == cpu.pc && *(const uint64_t *)(const void *)&nap.was.m == *(const uint64_t *)(const void *)&cpu.m && *(const uint64_t *)(const void *)&nap.was.x == *(const uint64_t *)(const void *)&cpu.x
        && nap.was.ix == cpu.ix && nap.was.iy == cpu.iy && nap.was.sp == cpu.sp) { nap.asleep = 1; nap.turn = cpu.t - nap.t; return; }
    nap.was = cpu; nap.pc = cpu.pc; nap.t = cpu.t; nap.n = 0; nap.open = 1;
}
static void z_sleep(int32_t to) {
    for (int i = 0; i < nap.n; i++) if (z_byte(nap.at[i]) != nap.v[i]) { nap.asleep = nap.open = 0; return; }
    if (cpu.t < to) cpu.t += (to - cpu.t + nap.turn - 1) / nap.turn * nap.turn;
}
uint8_t zx_fetch(uint16_t a) { cpu.t += 4; return a < 0x4000 ? ng_ram[0x3000 + (a & 0xFFF)] : 0xFF; }
uint8_t zx_rd(uint16_t a) {
    const uint8_t v = z_byte(a);
    cpu.t += 3;
    if (nap.open && a != (uint16_t)(cpu.pc - 1)) { if (nap.n < 8) { nap.at[nap.n] = a; nap.v[nap.n++] = v; } else nap.open = 0; }
    return v;
}
void zx_wr(uint16_t a, uint8_t v) {
    cpu.t += 3; nap.open = 0;
    if (a < 0x4000) ng_ram[0x3000 + (a & 0xFFF)] = v;
    else if (a < 0x8000) psg_write(!(a & 1), v, cpu.t);      /* 0x4000 is the right channel, 0x4001 is the left channel. */
    else if (a < 0xC000) IO[0xBC] = v;
    else raise(I_Z80);
}
uint8_t zx_in(uint16_t port) { (void)port; cpu.t += 4; return 0xFF; }
void zx_out(uint16_t port, uint8_t v) { (void)port; (void)v; cpu.t += 4; z_irq = 0; nap.open = 0; }
static void z_sync(int32_t to) {
    if (!z_run) { cpu.t = to; return; }
    while (cpu.t < to) {
        if (nap.asleep) {
            if (z_nmi || (z_irq && cpu.iff1)) nap.asleep = nap.open = 0;
            else { z_sleep(to); continue; }
        }
        if (z_nmi) {
            z_nmi = nap.open = 0;
            if (cpu.halted) { cpu.halted = 0; cpu.pc++; }
            cpu.iff1 = 0;
            cpu.sp--; zx_wr(cpu.sp, (uint8_t)(cpu.pc >> 8)); cpu.sp--; zx_wr(cpu.sp, (uint8_t)cpu.pc);
            cpu.pc = 0x66; cpu.t += 5;
        } else if (z_irq && z80_irq()) z_irq = nap.open = 0;
        else if (cpu.halted && !(z_irq && cpu.iff1)) { cpu.t = to; break; }
        const uint16_t from = cpu.pc;
        z80_step();
        if ((uint16_t)(from - cpu.pc) < 64) z_back();
    }
}

static int dma(int n) {
    for (int c = 0; c < 4; c++) {
        if (IO[0x7C + c] != n) continue;
        const unsigned mode = cpu9.dmam[c], z = mode & 3, kind = mode >> 2;
        if (z == 3 || kind > 5) return 0;
        if (kind == 5) { cpu9.dmas[c]++; cpu_cycles += 5; }
        else {
            const uint32_t s = cpu9.dmas[c], d = cpu9.dmad[c], size = 1u << z;
            if (z == 0) tlcs_wr8(d, tlcs_rd8(s)); else if (z == 1) tlcs_wr16(d, tlcs_rd16(s)); else tlcs_wr32(d, tlcs_rd32(s));
            if (kind == 0) cpu9.dmad[c] += size; else if (kind == 1) cpu9.dmad[c] -= size; else if (kind == 2) cpu9.dmas[c] += size; else if (kind == 3) cpu9.dmas[c] -= size;
            cpu_cycles += z == 2 ? 24 : 16;
        }
        if (!--cpu9.dmac[c]) { IO[0x7C + c] = 0; raise(I_DMA_END + c); }
        return 1;
    }
    return 0;
}
static void timer_end(int t, uint32_t n) {
    while (n && cpu9.iff < 7 && !cpu9.halted && dma(I_T0 + t)) n--;
    if (n) raise(I_T0 + t);
}

/* The prescaler gives an edge every 128 cycles (measured by SNK and on consoles, the data sheet of the chip gives 4). */
static const uint16_t EVEN[4] = { 0, 1, 4, 16 }, ODD[4] = { 0, 1, 16, 256 };       /* Input period in prescaler edges. 0: the input is the pin or the other timer. */
static unsigned timer_mode(int t) { return IO[t < 2 ? 0x24 : 0x28] >> (t & 1 ? 2 : 0) & 3; }
static int is_pair(int t) { return IO[t < 2 ? 0x24 : 0x28] >> 6 == 1; }
static unsigned limit(int t) { const unsigned v = IO[(t < 2 ? 0x22 : 0x26) + (t & 1)]; return v ? v : 256; }
static uint32_t limit16(int t) { const uint32_t v = (uint32_t)IO[(t < 2 ? 0x23 : 0x27)] << 8 | IO[t < 2 ? 0x22 : 0x26]; return v ? v : 65536; }
static void to3_turn(uint32_t n) {
    if (!(IO[0x25] & 0x20)) return;
    z_sync(z_now());
    to3 = (uint8_t)(to3 + n);
    if (n > 1 || !(to3 & 1)) z_irq = 1;
}
static void timers(uint32_t from, uint32_t to, uint32_t pin) {
    const unsigned run = IO[0x20];
    uint32_t carry = 0;
    for (int t = 0; t < 4; t++) {
        if (!(run >> t & 1)) { t_count[t] = 0; if (!(t & 1)) t16[t >> 1] = 0; carry = 0; continue; }
        const int pair = is_pair(t);
        if (pair && t & 1) continue;
        const uint32_t p = (t & 1 ? ODD : EVEN)[timer_mode(t)];
        const uint32_t ticks = p ? to / p - from / p : t & 1 ? carry : t ? 0 : pin;
        carry = 0;
        if (!ticks) continue;
        const uint32_t lim = pair ? limit16(t) : limit(t), total = (pair ? t16[t >> 1] : t_count[t]) + ticks, n = total / lim;
        if (pair) t16[t >> 1] = (uint16_t)(total % lim); else t_count[t] = (uint8_t)(total % lim);
        if (!n) continue;
        const int which = pair ? t + 1 : t;
        if (!pair) carry = n;
        timer_end(which, n);
        if (which == 3 || (which == 2 && !(IO[0x28] >> 6) && !(IO[0x25] & 0x10))) {
            const int from2 = !(IO[0x28] >> 6) && !(IO[0x25] & 0x10);
            if (which == (from2 ? 2 : 3)) to3_turn(n);
        }
    }
}
static void sync(void) {
    const int32_t d = cpu_cycles - done;
    if (d <= 0) return;
    done = cpu_cycles;
    if (!(IO[0x20] & 0x80)) { prescaler = 0; return; }
    const uint32_t a = prescaler, b = a + (uint32_t)d;
    prescaler = b & 0x7FFF;
    if (a >> 7 != b >> 7) timers(a >> 7, b >> 7, 0);
}
static int32_t next_event(void) {
    int32_t best = NG_LINE;
    if (!(IO[0x20] & 0x80)) return best;
    const uint32_t u = prescaler >> 7;
    for (int t = 0; t < 4; t++) {
        if (!(IO[0x20] >> t & 1)) continue;
        const int pair = is_pair(t);
        const uint32_t p = (t & 1 ? ODD : EVEN)[timer_mode(t)];
        if (!p || (pair && t & 1)) continue;
        const uint32_t left = pair ? limit16(t) - t16[t >> 1] : t_count[t] < limit(t) ? limit(t) - t_count[t] : 1;
        const int32_t at = done + (int32_t)(((u / p + left) * p - u) * 128 - (prescaler & 127));
        if (at < best) best = at;
    }
    return best;
}

static unsigned level_of(int i) {
    const unsigned w = LEVEL[i];
    if (w == 0xFF) return 0;
    const unsigned l = (w & 0x80 ? IO[0x70 + (w & 15)] >> 4 : IO[0x70 + w]) & 7;
    return l == 7 ? 0 : l;
}
int io_irq(void) {
    if (!pending) return 0;
    if (cpu9.iff < 7) for (int i = 0; i <= I_LAST - I_FIRST; i++) if (pending >> i & 1 && dma(I_FIRST + i)) { pending &= ~(1u << i); cpu9.halted = 0; }
    int best = -1;
    unsigned top = 0;
    for (int i = 0; i <= I_LAST - I_FIRST; i++) if (pending >> i & 1) {
        const unsigned l = level_of(i);
        if (l > top && l >= cpu9.iff) { top = l; best = i; }
    }
    if (best < 0) return 0;
    pending &= ~(1u << best);
    tlcs_interrupt((uint32_t)(I_FIRST + best) * 4, (int)top + 1);
    return 1;
}

static uint8_t requests(uint32_t r) {
    uint8_t v = 0;
    for (int i = 0; i <= I_LAST - I_FIRST; i++) if (pending >> i & 1 && LEVEL[i] != 0xFF && (LEVEL[i] & 15) == r) v |= LEVEL[i] & 0x80 ? 0x80 : 8;
    return v;
}
static uint8_t io_reg(uint32_t a) {
    if (a >= 0x70 && a <= 0x7A) return 0x77 | requests(a - 0x70);
    switch (a) {
    case 0x20: return IO[a] | 0x70;
    case 0x22: case 0x23: case 0x26: case 0x27: return 0xFF;
    case 0x25: return IO[a] | 0xCC;
    case 0x29: return IO[a] | 0xFC;
    case 0x3A: return 0x7F;
    case 0x50: pending &= ~(1u << (I_RX - I_FIRST)); return 0;
    case 0x61: IO[0x6D] &= 0x7F; pending &= ~(1u << (I_AD - I_FIRST)); return IO[a];
    case 0xB0: return joy;
    case 0xB1: return IO[a] | 6;                    /* The small battery is good and no console is connected to the cable. */
    case 0xBC: z_sync(z_now()); return IO[a];
    default: return (a >= 0x30 && a <= 0x49 && (a & 15) <= 9) || (a >= 0x54 && a <= 0x57) || (a >= 0x68 && a <= 0x6C) || a == 0x5A || a == 0x5B ? 0xFF : IO[a];
    }
}
static void io_reg_wr(uint32_t a, uint8_t v) {
    if (a >= 0x20 && a <= 0x28) { sync(); IO[a] = v; if (a == 0x20 && !(v & 0x80)) prescaler = 0; timers(0, 0, 0); cpu_end = cpu_cycles; return; }
    if (a >= 0x70 && a <= 0x7A) {
        IO[a] = v;
        for (int i = 0; i <= I_LAST - I_FIRST; i++) if (i != I_AD - I_FIRST && i != I_RX - I_FIRST && LEVEL[i] != 0xFF && (LEVEL[i] & 15u) == a - 0x70 && !(v & (LEVEL[i] & 0x80 ? 0x80 : 8))) pending &= ~(1u << i);
        irq_look = 1;
        return;
    }
    switch (a) {
    case 0x60: case 0x61: case 0x62: case 0x63: case 0x64: case 0x65: case 0x66: case 0x67: return;
    case 0x6D: IO[a] = (uint8_t)((v & 0x3B) | (IO[a] & 0xC0)); if (v & 4) { IO[a] |= 0x80; raise(I_AD); } return;      /* The battery measurement finishes at once and reads as full. */
    case 0x50: return;
    case 0xA0: case 0xA1: if (!z_run) psg_write(a == 0xA0, v, z_now()); return;
    case 0xA2: case 0xA3: IO[a] = v; psg_dac(a == 0xA3, v, z_now()); return;
    case 0xB9:
        z_sync(z_now()); IO[a] = v;
        if (v == 0x55) { if (!z_run) { const int32_t t = cpu.t; z80_reset(); cpu.t = t; z_irq = z_nmi = 0; z_run = 1; nap.open = nap.asleep = 0; } } else z_run = 0;
        return;
    case 0xBA: z_sync(z_now()); if (z_run) z_nmi = 1; return;
    case 0xBC: z_sync(z_now()); IO[a] = v; return;
    default: IO[a] = v;
    }
}
uint8_t io_rd(uint32_t a) {
    if (a < 0x100) return io_reg(a);
    if (a >= 0x8000 && a < 0xC000) return a == 0x8008 ? (uint8_t)((NG_LINE - (cpu_cycles < NG_LINE ? cpu_cycles : NG_LINE)) >> 2) : vid_rd(a);
    if ((a >= 0x200000 && a < 0x400000) || (a >= 0x800000 && a < 0xA00000)) return flash_rd(a);
    return 0;
}
void io_wr(uint32_t a, uint8_t v) {
    if (a < 0x100) io_reg_wr(a, v);
    else if (a >= 0x8000 && a < 0xC000) vid_wr(a, v);
    else if ((a >= 0x200000 && a < 0x400000) || (a >= 0x800000 && a < 0xA00000)) flash_wr(a, v);
}
const uint8_t *io_page(uint32_t page) { return (page >= 128 && page < 256) || (page >= 512 && page < 640) ? flash_page(page) : rd_page[page]; }

/* BIOS call with the number in RW3. Call 8 erases block RB3 of chip RA3. The chip number shows which chip the game is made for. */
void io_swi1(void) {
    const uint32_t *b3 = cpu9.rfp == 3 ? cpu9.r : cpu9.bank[3];
    if ((b3[XWA] >> 8 & 0xFF) == 8 && !(b3[XWA] & 0xFF)) flash_hint(b3[XBC] >> 8 & 0xFF);
}

static void line_starts(void) {
    if (line == 0) vint_done = 0;
    int at = vid[3] + vid[5] + 1;                   /* The vertical interrupt comes after the last line of the window. */
    if (at > NG_H) at = NG_H;
    if (!vint_done && line == at) { vint_done = 1; if (vid[0] & 0x80) raise(I_VBLANK); }
    vid[9] = (uint8_t)((line + 1) % NG_LINES);
    vid[0x10] = line >= NG_H ? 0x40 : 0;
    vid_latch();
    if (vid[0] & 0x40 && (line == NG_LINES - 1 || line <= NG_H - 2) && IO[0x20] & 0x80) timers(0, 0, 1);      /* Horizontal blank is the input pin of timer 0. Writes by a handler or by micro-DMA at this point apply to the next line. */
}
static void bcd(uint8_t *p, uint8_t top, uint8_t first, uint8_t *carry) {
    if (!*carry) return;
    *p = (*p & 15) == 9 ? (uint8_t)((*p & 0xF0) + 16) : (uint8_t)(*p + 1);
    if (*p == top) *p = first; else *carry = 0;
}
static void clock_second(void) {                    /* Calendar: year, month, day, hour, minute, second in 0x91..0x96, day of the week in 0x97. */
    static const uint8_t DAYS[19] = { 0, 0x32, 0x29, 0x32, 0x31, 0x32, 0x31, 0x32, 0x32, 0x31, 0, 0, 0, 0, 0, 0, 0x32, 0x31, 0x32 };
    uint8_t c = 1, *r = IO + 0x90;
    if (!(r[0] & 1)) return;
    bcd(r + 6, 0x60, 0, &c); bcd(r + 5, 0x60, 0, &c); bcd(r + 4, 0x24, 0, &c);
    if (c) r[7] = (uint8_t)(((r[7] & 15) + 1) % 7);
    const int leap = ((r[1] & 15) + (r[1] >> 4) * 10) % 4 == 0;
    bcd(r + 3, r[2] < 19 && DAYS[r[2]] ? r[2] == 2 && leap ? 0x30 : DAYS[r[2]] : 0x32, 1, &c); bcd(r + 2, 0x13, 1, &c); bcd(r + 1, 0xA0, 0, &c);
    r[7] = (uint8_t)((r[7] & 15) | (r[1] & 3) << 4);
}
static void run_line(void) {
    while (cpu_cycles < NG_LINE) {
        cpu_end = next_event();
        if (cpu_end <= cpu_cycles) cpu_end = cpu_cycles + 1;
        tlcs_run();
        sync();
    }
    z_sync((z_base + NG_LINE) >> 1);
}
void ng_frame(uint8_t pad, int draw) {
    joy = pad;
    for (int i = 0; i < NG_LINES; i++) {
        run_line();
        if (draw && line < NG_H) { if (ng_colors) vid_line_colors(line); vid_line(line); }
        cpu_cycles -= NG_LINE; done -= NG_LINE; z_base += NG_LINE;
        if (++line == NG_LINES) line = 0;
        line_starts();
    }
    const int32_t t = z_base >> 1;
    sound_n = psg_end_frame(t, t, &sound);
    cpu.t -= t; z_base -= t * 2;
    if (++frames == 60) { frames = 0; clock_second(); }
}
int ng_sound(const int16_t **s) { *s = sound; return sound_n; }

/* The BIOS (hle_bios of NgpCraft Emulator) runs from its reset vector until it stops. Then the cartridge gets the machine as a console BIOS leaves it (values read on a console, ibid.). */
static const uint8_t IO_START[128] = {
    0x00,0x00,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x00,0x08,0xFF,0xFF, 0x34,0x3C,0xFF,0xFF,0xFF,0x3F,0x00,0x00,0x3F,0xFF,0x2D,0x01,0xFF,0xFF,0x03,0xB2,
    0x80,0xFF,0x01,0x90,0x03,0xB0,0x90,0x62,0x05,0x00,0xFF,0xFF,0x0C,0x0C,0x4C,0x4C, 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x30,0x00,0x00,0xFF,0x20,0xFF,0x80,0x7F,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x30,0x00,0xFF,0xFF,0x00,0x00,0x00,0xFF, 0x00,0xA0,0x69,0x15,0x00,0x00,0x00,0x00,0x00,0xFF,0x00,0x00,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0x00,0x00,0x00,0x00,0x00,0x00,0x17,0x17,0x03,0x03,0x02,0x00,0xF0,0x4E, 0x02,0xDC,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x00,
};
static void set(uint32_t a, const char *s, int n) { for (int i = 0; i < n; i++) ng_ram[a - 0x4000 + (uint32_t)i] = (uint8_t)s[i]; }
static void machine_start(void) {
    for (int i = 0; i < 256; i++) IO[i] = i < 128 ? IO_START[i] : 0;
    IO[0xB2] = 1; IO[0xB4] = 0x0A; IO[0xB6] = 5; IO[0xB8] = IO[0xB9] = 0xAA; IO[0xBC] = 0xFC;
    IO[0x90] = 1; IO[0x91] = 0x26; IO[0x92] = 1; IO[0x93] = 1; IO[0x97] = 4 | 2 << 4;
    for (int i = 0; i < 4; i++) t_count[i] = 0;
    t16[0] = t16[1] = 0; prescaler = 0; pending = 0; to3 = vint_done = 0; line = 0; done = cpu_cycles = 0; z_base = 0;
    z_run = z_irq = z_nmi = nap.open = nap.asleep = 0; z80_reset(); cpu.t = 0;
    psg_reset(); vid_reset(); tlcs_reset();
}
void ng_use_bios(const uint8_t *b) { bios = b; }
static int boot_left;
static uint8_t h[64];
int ng_load(uint32_t at, uint32_t len) {
    err = 0;
    if (flash_open(at, len)) { err = "the cartridge is larger than 4 MB or cannot be read"; return -1; }
    for (int i = 0; i < PAGES; i++) if (i < 128 || (i >= 256 && i < 512) || i >= 640) { rd_page[i] = 0; wr_page[i] = 0; }
    rd_page[1] = wr_page[1] = ng_ram;
    for (int i = 0; i < 4; i++) rd_page[PAGES - 4 + i] = bios + i * PAGE;
    for (int i = 0; i < PAGE; i++) ng_ram[i] = 0;
    for (uint32_t i = 0; i < 64; i++) h[i] = flash_rd(0x200000 + i);
    if (h[0x23] != 0 && h[0x23] != 0x10) { err = "not a Neo Geo Pocket cartridge"; return -1; }
    machine_start();
    cpu9.pc = tlcs_rd32(0xFFFF00) & 0xFFFFFF;
    boot_left = 64;
    return 0;
}
int ng_boot(void) {
    for (int i = 0; i < NG_LINES / 2 && !cpu9.halted; i++) { run_line(); cpu_cycles -= NG_LINE; done -= NG_LINE; z_base = 0; cpu.t = 0; if (++line == NG_LINES) line = 0; line_starts(); }
    if (!cpu9.halted && --boot_left) return 0;
    static uint8_t font[0x2000];
    for (int i = 0; i < 0x2000; i++) font[i] = vid[0x2000 + i];
    for (int i = 0; i < PAGE; i++) ng_ram[i] = 0;
    machine_start();
    for (uint32_t i = 0; i < 0x2000; i++) vid_wr(0xA000 + i, font[i]);
    if (h[0x23] < 0x10) {                           /* Cartridge for the original monochrome console: its 8 levels are shown as grays. */
        static const uint16_t GRAY[8] = { 0xFFF, 0xDDD, 0xBBB, 0x999, 0x777, 0x444, 0x333, 0 };
        vid_wr(0x87E2, 0x80);
        for (uint32_t i = 0; i < 64; i++) { vid_wr(0x8380 + i * 2, (uint8_t)GRAY[i & 7]); vid_wr(0x8381 + i * 2, (uint8_t)(GRAY[i & 7] >> 8)); }
    }
    /* Every entry of the game's handler table is the BIOS RETI. The address comes from the BIOS code that fills the table. */
    for (uint32_t i = 5; i < 0xFFFB; i++) if (bios[i - 5] == 0x45 && bios[i] == 0x44 && bios[i + 1] == 0xB8 && bios[i + 2] == 0x6F && !bios[i + 3] && !bios[i + 4]) {
        for (uint32_t k = 0; k < 18; k++) for (uint32_t b = 0; b < 4; b++) ng_ram[0x2FB8 + k * 4 + b] = bios[i - 4 + b];
        break;
    }
    for (int i = 0; i < 7; i++) ng_ram[0x2C00 + i] = h[0x1C + i];
    for (int i = 0; i < 12; i++) ng_ram[0x2C08 + i] = h[0x24 + i];
    const uint8_t size = flash_size_code(0);
    set(0x6C18, "\xC1\x01\x58\x02", 4); set(0x6C24, "\x0A\xDC", 2); set(0x6C55, "\x01", 1); set(0x6C7A, "\xA5\xA5\xA5\x5A", 4);
    set(0x6D80, "\x03", 1); set(0x6DA0, "\x01\x01", 2); set(0x6DA4, "\xFC", 1); set(0x6E85, "\x01", 1); set(0x6E87, "\x01", 1); set(0x6E95, "\x50\x4E", 2);
    set(0x6F80, "\xFF\x03", 2); set(0x6F83, "\x40\x40", 2); set(0x6F87, "\x01", 1);     /* 0x6F87 = 1: English. */
    ng_ram[0x2C58] = size; ng_ram[0x2C59] = flash_size_code(1); ng_ram[0x2F92] = size; ng_ram[0x2E86] = size ? (uint8_t)(2 + (4 << size)) : 0;
    ng_ram[0x2F90] = h[0x23]; ng_ram[0x2F91] = 0x10;
    cpu9.r[XWA] = 0xDD; cpu9.r[XBC] = 0x200018; cpu9.r[XIX] = 0xFF23C3; cpu9.r[XIY] = 0xFF23DF; cpu9.r[XIZ] = 0x6480; cpu9.r[XSP] = 0x6C00;
    cpu9.f = TF_Z;
    cpu9.pc = (h[0x1C] | (uint32_t)h[0x1D] << 8 | (uint32_t)h[0x1E] << 16) & 0xFFFFFF;
    line_starts();
    return 1;
}
const char *ng_error(void) { return err; }
