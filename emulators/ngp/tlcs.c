/* Toshiba TLCS-900/H CPU, 2 cycles per state. Written from Toshiba's instruction tables (TMP95C061 data book, appendix B). References: MAME tlcs900 (Wilbert Pol, BSD-3-Clause), NgpCraft Emulator (Tixul, MIT). */
#include "tlcs.h"

tlcs_t cpu9;
const uint8_t *rd_page[PAGES];
uint8_t *wr_page[PAGES];
uint8_t irq_look;
int32_t cpu_cycles, cpu_end;
#ifdef TLCS_COUNT
uint32_t tlcs_count, tlcs_unknown, tlcs_unknown_at;
#endif

#define F cpu9.f
#define R cpu9.r
#define SP cpu9.r[XSP]
#ifndef BYTE_WAIT
#define BYTE_WAIT 2
#endif
static uint8_t touched;                 /* Set by a memory write or by a read of a value that changes by itself. The running loop is then not idle. */
static uint8_t even[256];

uint8_t tlcs_rd8(uint32_t a) {
    a &= 0xFFFFFF;
    const uint8_t *p = rd_page[a >> PAGE_BITS];
    if (p) return p[a & (PAGE - 1)];
    touched = 1;
    return io_rd(a);
}
typedef struct __attribute__((packed)) { uint16_t v; } un16;
typedef struct __attribute__((packed)) { uint32_t v; } un32;
uint16_t tlcs_rd16(uint32_t a) {
    a &= 0xFFFFFF;
    const uint8_t *p = rd_page[a >> PAGE_BITS];
    const uint32_t o = a & (PAGE - 1);
    if (p && o < PAGE - 1) return ((const un16 *)(p + o))->v;
    const unsigned l = tlcs_rd8(a);
    return (uint16_t)(l | tlcs_rd8(a + 1) << 8);
}
uint32_t tlcs_rd32(uint32_t a) {
    a &= 0xFFFFFF;
    const uint8_t *p = rd_page[a >> PAGE_BITS];
    const uint32_t o = a & (PAGE - 1);
    if (p && o < PAGE - 3) return ((const un32 *)(p + o))->v;
    const uint32_t l = tlcs_rd16(a);
    return l | (uint32_t)tlcs_rd16(a + 2) << 16;
}
void tlcs_wr8(uint32_t a, uint8_t v) {
    a &= 0xFFFFFF; touched = 1;
    uint8_t *p = wr_page[a >> PAGE_BITS];
    if (p) p[a & (PAGE - 1)] = v; else io_wr(a, v);
}
void tlcs_wr16(uint32_t a, uint16_t v) {
    a &= 0xFFFFFF; touched = 1;
    uint8_t *p = wr_page[a >> PAGE_BITS];
    const uint32_t o = a & (PAGE - 1);
    if (p && o < PAGE - 1) { ((un16 *)(p + o))->v = v; return; }
    tlcs_wr8(a, (uint8_t)v); tlcs_wr8(a + 1, (uint8_t)(v >> 8));
}
void tlcs_wr32(uint32_t a, uint32_t v) {
    a &= 0xFFFFFF; touched = 1;
    uint8_t *p = wr_page[a >> PAGE_BITS];
    const uint32_t o = a & (PAGE - 1);
    if (p && o < PAGE - 3) { ((un32 *)(p + o))->v = v; return; }
    tlcs_wr16(a, (uint16_t)v); tlcs_wr16(a + 2, (uint16_t)(v >> 16));
}
static uint32_t rdz(unsigned z, uint32_t a) { return z == 0 ? tlcs_rd8(a) : z == 1 ? tlcs_rd16(a) : tlcs_rd32(a); }
static void wrz(unsigned z, uint32_t a, uint32_t v) { if (z == 0) tlcs_wr8(a, (uint8_t)v); else if (z == 1) tlcs_wr16(a, (uint16_t)v); else tlcs_wr32(a, v); }

static inline uint8_t *reg8(unsigned n) { return (uint8_t *)R + ((n & 6) << 1 | ((n & 1) ^ 1)); }
static inline uint16_t *reg16(unsigned n) { return (uint16_t *)&R[n]; }
/* Register code of a byte. Bits 7-4: bank (0..3, D previous, E current, F index registers). Bits 3-2: register. Bits 1-0: byte. */
static uint8_t *reg_code(unsigned code) {
    static uint32_t none[8];
    if (code >= 0xE0) return (uint8_t *)R + (code - 0xE0);
    const unsigned hi = code >> 4, b = hi == 0xD ? (cpu9.rfp + 3u) & 3 : hi;
    if (b > 3) return (uint8_t *)none + (code & 15);
    if (b != cpu9.rfp) touched = 1;                 /* loop_back does not compare the other banks, so an access to another bank marks the loop as not idle. */
    return (uint8_t *)(b == cpu9.rfp ? R : cpu9.bank[b]) + (code & 15);
}
static inline uint32_t getz(unsigned z, const uint8_t *p) { return z == 0 ? *p : z == 1 ? *(const uint16_t *)(const void *)p : *(const uint32_t *)(const void *)p; }
static inline void setz(unsigned z, uint8_t *p, uint32_t v) { if (z == 0) *p = (uint8_t)v; else if (z == 1) *(uint16_t *)(void *)p = (uint16_t)v; else *(uint32_t *)(void *)p = v; }
static inline uint8_t *regz(unsigned z, unsigned n) { return z == 0 ? reg8(n) : (uint8_t *)&R[n]; }
static void set_bank(unsigned b) {
    b &= 3;
    if (b == cpu9.rfp) return;
    for (int i = 0; i < 4; i++) { cpu9.bank[cpu9.rfp][i] = R[i]; R[i] = cpu9.bank[b][i]; }
    cpu9.rfp = (uint8_t)b;
}
static uint16_t get_sr(void) { return (uint16_t)(0x8800 | cpu9.iff << 12 | cpu9.rfp << 8 | F); }
static void set_sr(unsigned v) { F = v & TF_ALL; cpu9.iff = v >> 12 & 7; set_bank(v >> 8); irq_look = 1; }

static const uint32_t MASK[3] = { 0xFF, 0xFFFF, 0xFFFFFFFF };
static uint32_t logic_flags(unsigned z, uint32_t r, unsigned h) {
    const unsigned top = z == 0 ? r : z == 1 ? r >> 8 : r >> 24;
    F = (uint8_t)((top & TF_S) | (r ? 0 : TF_Z) | h | even[(r ^ r >> 8 ^ r >> 16 ^ r >> 24) & 0xFF]);
    return r;
}
static uint32_t add_flags(unsigned z, uint32_t a, uint32_t b, unsigned c) {
    const uint32_t r = (a + b + c) & MASK[z];
    const unsigned sh = 8u << z, carry = r < a || (c && r == a);
    F = (uint8_t)((r >> (sh - 8) & TF_S) | (r ? 0 : TF_Z) | ((a ^ b ^ r) & TF_H) | (((a ^ r) & (b ^ r)) >> (sh - 1) & 1) << 2 | carry);
    return r;
}
static uint32_t sub_flags(unsigned z, uint32_t a, uint32_t b, unsigned c) {
    const uint32_t r = (a - b - c) & MASK[z];
    const unsigned sh = 8u << z, borrow = a < b || (c && a == b);
    F = (uint8_t)((r >> (sh - 8) & TF_S) | (r ? 0 : TF_Z) | ((a ^ b ^ r) & TF_H) | (((a ^ b) & (a ^ r)) >> (sh - 1) & 1) << 2 | TF_N | borrow);
    return r;
}
static uint32_t alu(unsigned op, unsigned z, uint32_t a, uint32_t b) {
    switch (op) {
    case 0: return add_flags(z, a, b, 0);
    case 1: return add_flags(z, a, b, F & 1);
    case 2: return sub_flags(z, a, b, 0);
    case 3: return sub_flags(z, a, b, F & 1);
    case 4: return logic_flags(z, a & b, TF_H);
    case 5: return logic_flags(z, a ^ b, 0);
    case 6: return logic_flags(z, a | b, 0);
    default: sub_flags(z, a, b, 0); return a;
    }
}
static uint32_t inc_flags(unsigned z, uint32_t a, unsigned n) { const unsigned c = F & TF_C; a = add_flags(z, a, n, 0); F = (uint8_t)((F & ~TF_C) | c); return a; }
static uint32_t dec_flags(unsigned z, uint32_t a, unsigned n) { const unsigned c = F & TF_C; a = sub_flags(z, a, n, 0); F = (uint8_t)((F & ~TF_C) | c); return a; }
static uint32_t shift(unsigned op, unsigned z, uint32_t v, unsigned n) {
    const unsigned top = (8u << z) - 1;
    unsigned c = F & 1;
    while (n--) {
        const unsigned hi = v >> top & 1, lo = v & 1;
        switch (op) {
        case 0: v = v << 1 | hi; c = hi; break;
        case 1: v = v >> 1 | lo << top; c = lo; break;
        case 2: v = v << 1 | c; c = hi; break;
        case 3: v = v >> 1 | c << top; c = lo; break;
        case 4: case 6: v <<= 1; c = hi; break;
        case 5: v = v >> 1 | hi << top; c = lo; break;
        default: v >>= 1; c = lo; break;
        }
        v &= MASK[z];
    }
    logic_flags(z, v, 0);
    F |= (uint8_t)c;
    return v;
}
static int cond(unsigned cc) {
    const unsigned f = F;
    int t;
    switch (cc & 7) {
    case 0: t = 0; break;
    case 1: t = (f >> 7 ^ f >> 2) & 1; break;
    case 2: t = ((f >> 7 ^ f >> 2) & 1) | (f >> 6 & 1); break;
    case 3: t = (f & (TF_C | TF_Z)) != 0; break;
    case 4: t = f >> 2 & 1; break;
    case 5: t = f >> 7; break;
    case 6: t = f >> 6 & 1; break;
    default: t = f & 1; break;
    }
    return t ^ (int)(cc >> 3 & 1);
}
/* Divider result on quotient overflow, read by programs that check V. Steps as in NgpCraft Emulator (Tixul, MIT). */
static uint32_t divide_over(uint32_t a, uint32_t d, unsigned n) {
    const uint32_t m = (1u << n) - 1, wide = m * 2 + 1;
    uint32_t r = a >> n & m, q = 0;
    if (r >= d) r = (r - d) & m;
    for (unsigned i = n; i--; ) {
        const uint32_t s = r << 1 | (a >> i & 1);
        r = (r >> n & 1 ? s + d : s - d) & wide;
        q = q << 1 | (~r >> n & 1);
    }
    if (r >> n & 1) r += d;
    return (r & m) << n | (q & m);
}
static int32_t low_signed(uint32_t v, unsigned n) { return n == 8 ? (int8_t)v : (int16_t)v; }
static uint32_t divide_over_signed(uint32_t a, int32_t d, unsigned n) {
    const uint32_t m = (1u << n) - 1;
    const int a_neg = a >> (2 * n - 1) & 1, d_neg = d < 0;
    const int32_t hi = low_signed(a >> n, n);
    int32_t r = low_signed((uint32_t)((hi < 0) == d_neg ? hi - d : hi + d), n), q = 0;
    for (unsigned i = n; i--; ) {
        const int32_t s = r * 2 + (int32_t)(a >> i & 1);
        const int same = (r < 0) == d_neg;
        r = low_signed((uint32_t)(same ? s - d : s + d), n);
        q = q * 2 + same;
    }
    q = q * 2 - (int32_t)m;
    if (r && (r < 0) != a_neg) { if ((r < 0) == d_neg) { r -= d; q++; } else { r += d; q--; } }
    r = low_signed((uint32_t)r, n);
    if ((r < 0 ? -r : r) >= (d < 0 ? -d : d)) { if (a_neg == d_neg) { r -= d; q++; } else { r += d; q--; } }
    return ((uint32_t)r & m) << n | ((uint32_t)q & m);
}
static uint32_t divide(unsigned z, uint32_t a, uint32_t b, int is_signed) {
    const unsigned n = 8u << z;
    const uint32_t m = MASK[z];
    if (z == 0) a &= 0xFFFF;
    b &= m;
    F |= TF_V;
    if (!b) return (a & m) << n | (~(a >> n) & m);
    if (!is_signed) {
        if (a >> n >= b) return divide_over(a, b, n);
        F &= (uint8_t)~TF_V;
        return a % b << n | a / b;
    }
    const int32_t x = z == 0 ? (int16_t)a : (int32_t)a, y = low_signed(b, n), top = (int32_t)(m >> 1);
    if (y == -1 ? x < -top || x > top + 1 : x / y > top || x / y < -top - 1) return divide_over_signed(a, y, n);
    F &= (uint8_t)~TF_V;
    if (y == -1) return (uint32_t)-x & m;
    return ((uint32_t)(x % y) & m) << n | ((uint32_t)(x / y) & m);
}
static void unknown(void);
static uint8_t daa(uint8_t v) {
    unsigned fix = 0, c = F & TF_C;
    const unsigned h = F & TF_H, n = F & TF_N;
    if (h || (!n && (v & 15) > 9)) fix = 6;
    if (c || (!n && v > 0x99)) { fix |= 0x60; c = 1; }
    const uint8_t r = (uint8_t)(n ? v - fix : v + fix);
    F = (uint8_t)((r & TF_S) | (r ? 0 : TF_Z) | ((v ^ fix ^ r) & TF_H) | even[r] | n | c);
    return r;
}

void tlcs_reset(void) {
    uint8_t *b = (uint8_t *)&cpu9;
    for (unsigned i = 0; i < sizeof cpu9; i++) b[i] = 0;
    for (int i = 0; i < 256; i++) { int p = i ^ i >> 4; p ^= p >> 2; p ^= p >> 1; even[i] = p & 1 ? 0 : TF_V; }
    cpu9.iff = 7;
    cpu9.r[XSP] = 0x100;
    irq_look = 1;
}

static const uint8_t *ip, *lo;
static uint32_t page_at;
static int32_t byte_wait;
static uint8_t blank[PAGE + 16];
static void jump(uint32_t a) {
    a &= 0xFFFFFF;
    const uint8_t *p = rd_page[a >> PAGE_BITS];
    if (!p || p != lo) { p = io_page(a >> PAGE_BITS); lo = p ? p : blank; }        /* The page from io_page stays in memory while code runs in the page. */
    page_at = a & ~(uint32_t)(PAGE - 1);
    ip = lo + (a - page_at);
    byte_wait = a >= 0x200000 && a < 0xFF0000 ? BYTE_WAIT : 0;
}
static inline uint32_t here(void) { return page_at + (uint32_t)(ip - lo); }
void tlcs_interrupt(uint32_t vector, int level) {
    const uint16_t sr = get_sr();
    SP -= 4; tlcs_wr32(SP, cpu9.pc);
    SP -= 2; tlcs_wr16(SP, sr);
    cpu9.iff = (uint8_t)(level > 7 ? 7 : level);
    cpu9.intnest++;
    cpu9.halted = 0;
    cpu9.pc = tlcs_rd32(0xFFFF00 + vector) & 0xFFFFFF;
    cpu_cycles += 36;
}
#define IMM8 (*ip++)
static inline unsigned imm16(void) { const unsigned v = ((const un16 *)ip)->v; ip += 2; return v; }
static inline uint32_t imm24(void) { const uint32_t v = ip[0] | (uint32_t)ip[1] << 8 | (uint32_t)ip[2] << 16; ip += 3; return v; }
static inline uint32_t imm32(void) { const uint32_t v = ((const un32 *)ip)->v; ip += 4; return v; }
static uint32_t immz(unsigned z) { return z == 0 ? IMM8 : z == 1 ? imm16() : imm32(); }
#define T(n) (cpu_cycles += 2 * (n))
static void unknown(void) {
#ifdef TLCS_COUNT
    if (!tlcs_unknown++) tlcs_unknown_at = here();
#endif
}
static void software_interrupt(unsigned n) {
    if (n == 1) io_swi1();
    const uint16_t sr = get_sr();
    T(19);
    SP -= 4; tlcs_wr32(SP, here());
    SP -= 2; tlcs_wr16(SP, sr);
    cpu9.intnest++;
    jump(tlcs_rd32(0xFFFF00 + 4 * n));
}
static void push32(uint32_t v) { SP -= 4; tlcs_wr32(SP, v); }
static uint32_t pop32(void) { const uint32_t v = tlcs_rd32(SP); SP += 4; return v; }

static uint32_t ea_long(unsigned mode) {
    unsigned c;
    uint32_t a;
    switch (mode) {
    case 0: T(1); return IMM8;
    case 1: T(2); return imm16();
    case 2: T(3); return imm24();
    case 3:
        c = IMM8;
        switch (c & 3) {
        case 0: T(1); return getz(2, reg_code(c));
        case 1: T(3); a = getz(2, reg_code(c & ~3u)); return a + (uint32_t)(int16_t)imm16();
        case 3:
            T(3);
            if (c == 0x13) { const int16_t d = (int16_t)imm16(); return here() + (uint32_t)d; }
            a = getz(2, reg_code(IMM8 & ~3u));
            if (c == 3) return a + (uint32_t)(int8_t)*reg_code(IMM8);
            return a + (uint32_t)(int16_t)getz(1, reg_code(IMM8 & ~1u));
        default: return 0;
        }
    case 4: { c = IMM8; T(1); uint32_t *p = (uint32_t *)(void *)reg_code(c & ~3u); *p -= 1u << (c & 3); return *p; }
    default: { c = IMM8; T(1); uint32_t *p = (uint32_t *)(void *)reg_code(c & ~3u); a = *p; *p += 1u << (c & 3); return a; }
    }
}
/* reg: register of the prefix (3: HL to DE, 5: IY to IX). A repeat runs to its end or to the end of the slice. */
static void block(unsigned op, unsigned z, unsigned reg) {
    const uint32_t step = (op & 2 ? (uint32_t)-1 : 1u) << z;
    uint16_t *bc = reg16(XBC);
    if (op < 0x14) {
        uint32_t *src = &R[reg], *dst = &R[(reg - 1) & 7];
        T(op & 1 ? 1 : 8);
        for (;;) {
            wrz(z, *dst, rdz(z, *src));
            *src += step; *dst += step;
            --*bc;
            if (!(op & 1)) break;
            T(7);
            if (!*bc) break;
            if (irq_look || cpu_cycles >= cpu_end) { ip -= 2; break; }
        }
        F = (uint8_t)((F & ~(TF_H | TF_V | TF_N)) | (*bc ? TF_V : 0));
        return;
    }
    T(op & 1 ? 0 : 6);
    for (;;) {
        const unsigned c = F & TF_C;
        sub_flags(z, getz(z, reg8(1)), rdz(z, R[reg]), 0);
        R[reg] += step;
        --*bc;
        F = (uint8_t)((F & ~(TF_C | TF_V)) | c | (*bc ? TF_V : 0));
        if (!(op & 1)) break;
        T(7);
        if (!*bc || (F & TF_Z)) break;
        if (irq_look || cpu_cycles >= cpu_end) { ip -= 2; break; }
    }
}
static void mem_source(unsigned z, uint32_t a, unsigned reg) {
    const unsigned op = IMM8, n = op & 7;
    uint32_t v;
    if (op >= 0x80) {
        uint8_t *r = regz(z, n);
        const unsigned k = op >> 4 & 7;
        if (op & 8) { T(k == 7 ? (z == 2 ? 6 : 4) : z == 2 ? 10 : 6); v = alu(k, z, rdz(z, a), getz(z, r)); if (k != 7) wrz(z, a, v); }
        else { T(z == 2 ? 6 : 4); setz(z, r, alu(k, z, getz(z, r), rdz(z, a))); }
        return;
    }
    switch (op >> 3) {
    case 0x20 >> 3: T(z == 2 ? 6 : 4); setz(z, regz(z, n), rdz(z, a)); return;
    case 0x30 >> 3: { T(6); uint8_t *r = regz(z, n); v = rdz(z, a); wrz(z, a, getz(z, r)); setz(z, r, v); return; }
    case 0x38 >> 3: { T(n == 7 ? 5 + z : 7 + z); const uint32_t i = immz(z); v = alu(n, z, rdz(z, a), i); if (n != 7) wrz(z, a, v); return; }
    case 0x40 >> 3: T(z ? 16 : 13); if (z) R[n] = (R[n] & 0xFFFF) * rdz(1, a); else *reg16(n >> 1) = (uint16_t)((*reg16(n >> 1) & 0xFF) * tlcs_rd8(a)); return;
    case 0x48 >> 3: T(z ? 14 : 11); if (z) R[n] = (uint32_t)((int16_t)R[n] * (int16_t)rdz(1, a)); else *reg16(n >> 1) = (uint16_t)((int8_t)*reg16(n >> 1) * (int8_t)tlcs_rd8(a)); return;
    case 0x50 >> 3: T(z ? 24 : 16); if (z) R[n] = divide(1, R[n], rdz(1, a), 0); else *reg16(n >> 1) = (uint16_t)divide(0, *reg16(n >> 1), tlcs_rd8(a), 0); return;
    case 0x58 >> 3: T(z ? 27 : 19); if (z) R[n] = divide(1, R[n], rdz(1, a), 1); else *reg16(n >> 1) = (uint16_t)divide(0, *reg16(n >> 1), tlcs_rd8(a), 1); return;
    case 0x60 >> 3: T(6); wrz(z, a, inc_flags(z, rdz(z, a), n ? n : 8)); return;
    case 0x68 >> 3: T(6); wrz(z, a, dec_flags(z, rdz(z, a), n ? n : 8)); return;
    case 0x78 >> 3: T(6); wrz(z, a, shift(n, z, rdz(z, a), 1)); return;
    case 0x10 >> 3: T(0); block(op, z, reg); return;
    default: break;
    }
    if (op == 0x04) { T(6); v = rdz(z, a); SP -= 1u << z; wrz(z, SP, v); }
    else if (op == 0x19) { T(8); const uint32_t to = imm16(); wrz(z, to, rdz(z, a)); }
    else if (op == 0x06 || op == 0x07) {
        T(14);
        uint8_t *A = reg8(1);
        v = tlcs_rd8(a);
        tlcs_wr8(a, (uint8_t)(op == 6 ? v << 4 | (*A & 15) : v >> 4 | *A << 4));
        *A = (uint8_t)((*A & 0xF0) | (op == 6 ? v >> 4 : v & 15));
        const unsigned c = F & TF_C;
        logic_flags(0, *A, 0); F |= (uint8_t)c;
    }
}
static void carry_bit(unsigned k, unsigned bit) {
    const unsigned c = F & 1;
    F = (uint8_t)((F & ~1) | (k == 0 ? c & bit : k == 1 ? c | bit : k == 2 ? c ^ bit : bit));
}
static void bit_flags(unsigned bit) { F = (uint8_t)((F & ~(TF_Z | TF_N)) | TF_H | (bit ? 0 : TF_Z)); }
static int mem_dest(uint32_t a, unsigned prefix) {
    const unsigned op = IMM8, n = op & 7;
    uint8_t v;
    if (op >= 0xF0) { if (prefix != 0xB0) return 0; if (!cond(op & 15)) { T(4); return 0; } T(12); jump(pop32()); return 1; }
    if (op >= 0xE0) { if (!cond(op & 15)) { T(4); return 0; } T(12); push32(here()); jump(a); return 1; }
    if (op >= 0xD0) { if (!cond(op & 15)) { T(4); return 0; } T(7); jump(a); return 1; }
    if (op >= 0x80) {
        const unsigned bit = 1u << n;
        v = tlcs_rd8(a);
        switch (op >> 3 & 15) {
        case 0: case 1: case 2: case 3: T(6); carry_bit(op >> 3 & 3, (v & bit) != 0); return 0;
        case 4: T(7); tlcs_wr8(a, (uint8_t)(F & 1 ? v | bit : v & ~bit)); return 0;
        case 5: T(7); bit_flags(v & bit); tlcs_wr8(a, (uint8_t)(v | bit)); return 0;
        case 6: T(7); tlcs_wr8(a, (uint8_t)(v & ~bit)); return 0;
        case 7: T(7); tlcs_wr8(a, (uint8_t)(v | bit)); return 0;
        case 8: T(7); tlcs_wr8(a, (uint8_t)(v ^ bit)); return 0;
        default: T(6); bit_flags(v & bit); return 0;
        }
    }
    switch (op >> 3) {
    case 0x20 >> 3: T(4); *reg16(n) = (uint16_t)a; return 0;
    case 0x30 >> 3: T(4); R[n] = a; return 0;
    case 0x40 >> 3: T(4); tlcs_wr8(a, *reg8(n)); return 0;
    case 0x50 >> 3: T(4); tlcs_wr16(a, *reg16(n)); return 0;
    case 0x60 >> 3: T(6); tlcs_wr32(a, R[n]); return 0;
    case 0x28 >> 3: {
        const unsigned bit = 1u << (*reg8(1) & 15);          /* A bit number above 7 reads as 0 and is not written. */
        v = tlcs_rd8(a);
        if (n < 4) { T(6); carry_bit(n, (v & bit) != 0); }
        else if (n == 4) { T(7); tlcs_wr8(a, (uint8_t)(F & 1 ? v | bit : v & ~bit)); }
        return 0;
    }
    default: break;
    }
    switch (op) {
    case 0x00: T(5); v = IMM8; tlcs_wr8(a, v); break;
    case 0x02: T(6); { const unsigned w = imm16(); tlcs_wr16(a, (uint16_t)w); } break;
    case 0x04: T(7); v = tlcs_rd8(SP); SP += 1; tlcs_wr8(a, v); break;
    case 0x06: T(7); { const uint16_t w = tlcs_rd16(SP); SP += 2; tlcs_wr16(a, w); } break;
    case 0x14: T(8); { const unsigned from = imm16(); tlcs_wr8(a, tlcs_rd8(from)); } break;
    case 0x16: T(8); { const unsigned from = imm16(); tlcs_wr16(a, tlcs_rd16(from)); } break;
    default: break;
    }
    return 0;
}
/* LDC. The operand size comes from the control register, not from the prefix. */
static void control(unsigned code, uint8_t *p, int write) {
    const unsigned ch = code >> 2 & 3;
    uint8_t *c;
    unsigned z = 1;
    code &= 0x3F;
    if (code < 0x20) { c = (uint8_t *)(code & 0x10 ? &cpu9.dmad[ch] : &cpu9.dmas[ch]); z = 2; }
    else if (code == 0x3C) c = (uint8_t *)&cpu9.intnest;
    else if (code >= 0x30) return;
    else if (code & 2) { c = &cpu9.dmam[ch]; z = 0; }
    else c = (uint8_t *)&cpu9.dmac[ch];
    touched = 1;
    if (write) setz(z, c, getz(z, p)); else setz(z, p, getz(z, c));
}
static int reg_op(unsigned z, uint8_t *p) {
    const unsigned op = IMM8, n = op & 7;
    uint32_t v;
    if (op >= 0x80) {
        const unsigned k = op >> 4 & 7;
        if (!(op & 8)) { T(2); uint8_t *r = regz(z, n); setz(z, r, alu(k, z, getz(z, r), getz(z, p))); return 0; }
        switch (k) {
        case 0: T(2); setz(z, regz(z, n), getz(z, p)); return 0;
        case 1: T(2); setz(z, p, getz(z, regz(z, n))); return 0;
        case 2: T(2); setz(z, p, n); return 0;
        case 3: { T(3); uint8_t *r = regz(z, n); v = getz(z, r); setz(z, r, getz(z, p)); setz(z, p, v); return 0; }
        case 4: T(z == 2 ? 6 : 3 + z); v = immz(z); setz(z, p, alu(n, z, getz(z, p), v)); return 0;
        case 5: T(2); sub_flags(z, getz(z, p), n, 0); return 0;
        case 6: { unsigned c = IMM8 & 15; if (!c) c = 16; T(3 + c / 4); setz(z, p, shift(n, z, getz(z, p), c)); return 0; }
        default: { unsigned c = *reg8(1) & 15; if (!c) c = 16; T(3 + c / 4); setz(z, p, shift(n, z, getz(z, p), c)); return 0; }
        }
    }
    if (op >= 0x70) { T(2); setz(z, p, (uint32_t)cond(op & 15)); return 0; }
    if (op >= 0x60) {
        const unsigned d = n ? n : 8;
        T(2);
        if (z == 0) *p = (uint8_t)(op & 8 ? dec_flags(0, *p, d) : inc_flags(0, *p, d));
        else setz(z, p, op & 8 ? getz(z, p) - d : getz(z, p) + d);
        return 0;
    }
    if (z == 2 && (op >= 0x40 || (op & 0xFC) == 8)) return 0;               /* MUL and DIV have no long forms. */
    if (op >= 0x40) {
        uint8_t *to = z ? (uint8_t *)&R[n] : (uint8_t *)reg16(n >> 1);
        const uint32_t w = getz(z + 1, to);
        v = getz(z, p);
        switch (op >> 3 & 3) {                                              /* MUL, MULS, DIV and DIVS take longer on real hardware than documented, with times measured on a console (NgpCraft). */
        case 0: cpu_cycles += z ? 38 : 24; setz(z + 1, to, z ? (w & 0xFFFF) * v : (w & 0xFF) * v); break;
        case 1: cpu_cycles += z ? 32 : 20; setz(z + 1, to, z ? (uint32_t)((int16_t)w * (int16_t)v) : (uint32_t)((int8_t)w * (int8_t)v)); break;
        case 2: cpu_cycles += z ? 58 : 32; setz(z + 1, to, divide(z, w, v, 0)); break;
        default: cpu_cycles += z ? 64 : 39; setz(z + 1, to, divide(z, w, v, 1)); break;
        }
        return 0;
    }
    if (op >= 0x20 && op < 0x35 && op != 0x2E && op != 0x2F) {
        const unsigned nb = (op & 0xF8) == 0x28 ? *reg8(1) : IMM8, bit = 1u << (nb & 15);
        v = getz(z, p);
        T(op == 0x34 ? 4 : 3);
        if (op < 0x30) {
            if (n < 4) carry_bit(n, (v & bit) != 0);
            else if (n == 4) setz(z, p, F & 1 ? v | bit : v & ~bit);
        } else switch (n) {
            case 0: setz(z, p, v & ~bit); break;
            case 1: setz(z, p, v | bit); break;
            case 2: setz(z, p, v ^ bit); break;
            case 3: bit_flags(v & bit); break;
            default: bit_flags(v & bit); setz(z, p, v | bit); break;
        }
        return 0;
    }
    switch (op) {
    case 0x03: T(z == 2 ? 6 : 3 + z); setz(z, p, immz(z)); break;
    case 0x04: T(z == 2 ? 6 : 4); v = getz(z, p); SP -= 1u << z; wrz(z, SP, v); break;
    case 0x05: T(z == 2 ? 7 : 5); v = rdz(z, SP); SP += 1u << z; setz(z, p, v); break;
    case 0x06: T(2); setz(z, p, ~getz(z, p)); F |= TF_H | TF_N; break;
    case 0x07: T(2); setz(z, p, sub_flags(z, 0, getz(z, p), 0)); break;
    case 0x08: case 0x09: case 0x0A: case 0x0B: {
        uint8_t *to = z ? (uint8_t *)((uintptr_t)p & ~(uintptr_t)3) : (uint8_t *)((uintptr_t)p & ~(uintptr_t)1);
        const uint32_t w = getz(z + 1, to);
        v = immz(z);
        switch (op & 3) {
        case 0: T(z ? 15 : 12); setz(z + 1, to, z ? (w & 0xFFFF) * v : (w & 0xFF) * v); break;
        case 1: T(z ? 13 : 10); setz(z + 1, to, z ? (uint32_t)((int16_t)w * (int16_t)v) : (uint32_t)((int8_t)w * (int8_t)v)); break;
        case 2: T(z ? 23 : 15); setz(z + 1, to, divide(z, w, v, 0)); break;
        default: T(z ? 26 : 18); setz(z + 1, to, divide(z, w, v, 1)); break;
        }
        break;
    }
    case 0x0C: T(8); { const int16_t d = (int16_t)imm16(); push32(getz(2, p)); setz(2, p, SP); SP += (uint32_t)d; } break;
    case 0x0D: T(7); SP = getz(2, p); v = pop32(); setz(2, p, v); break;
    case 0x0E: case 0x0F: {
        T(3);
        v = getz(1, p);
        if (!v) { F |= TF_V; break; }
        F &= (uint8_t)~TF_V;
        unsigned i = op == 0x0E ? 0 : 15;
        while (!(v >> i & 1)) i += op == 0x0E ? 1u : -1u;
        *reg8(1) = (uint8_t)i;
        break;
    }
    case 0x10: T(4); *p = daa(*p); break;
    case 0x12: T(3); setz(z, p, getz(z - 1, p)); break;
    case 0x13: T(3); setz(z, p, z == 1 ? (uint32_t)(int8_t)*p : (uint32_t)(int16_t)getz(1, p)); break;
    case 0x14: T(4); v = getz(z, p); setz(z, p, v + (v & 1)); break;
    case 0x16: { T(3); v = getz(1, p); uint32_t m = 0; for (int i = 0; i < 16; i++) m |= (v >> i & 1) << (15 - i); setz(1, p, m); break; }
    case 0x19: {
        T(19);
        uint8_t *to = (uint8_t *)((uintptr_t)p & ~(uintptr_t)3);
        const int32_t a = (int32_t)getz(2, to), m = (int16_t)tlcs_rd16(R[XDE]) * (int16_t)tlcs_rd16(R[XHL]);
        v = (uint32_t)a + (uint32_t)m;
        F = (uint8_t)((F & ~(TF_S | TF_Z | TF_V)) | (v >> 24 & TF_S) | (v ? 0 : TF_Z) | (((uint32_t)a ^ v) & ((uint32_t)m ^ v)) >> 31 << 2);
        setz(2, to, v);
        R[XHL] -= 2;
        break;
    }
    case 0x1A: case 0x1B: case 0x3B: case 0x3F: unknown(); software_interrupt(2); return 1;
    case 0x1C: {
        const int8_t d = (int8_t)IMM8;
        v = (getz(z, p) - 1) & MASK[z];
        setz(z, p, v);
        if (!v) { T(4); break; }
        T(6);
        if (d == -3) {                              /* DJNZ to itself (3-byte forms) is a delay loop. Run all turns that fit before the next event at once. */
            const uint32_t one = 12 + 3 * (uint32_t)byte_wait, room = cpu_cycles < cpu_end ? (uint32_t)(cpu_end - cpu_cycles) / one : 0, n = room < v - 1 ? room : v - 1;
            setz(z, p, v - n); cpu_cycles += (int32_t)(n * one);
        }
        jump(here() + (uint32_t)d);
        return 1;
    }
    case 0x2E: T(3); control(IMM8, p, 1); break;
    case 0x2F: T(3); control(IMM8, p, 0); break;
    case 0x38: case 0x39: case 0x3A: case 0x3C: case 0x3D: case 0x3E: {
        const unsigned step = 1u << (op & 3), ring = imm16() + step;
        v = getz(1, p);
        if (op < 0x3C) { T(5); v = (v & (ring - 1)) == ring - step ? v - (ring - step) : v + step; }
        else { T(4); v = (v & (ring - 1)) == 0 ? v + (ring - step) : v - step; }
        setz(1, p, v);
        break;
    }
    default: unknown(); break;
    }
    return 0;
}

/* Only an interrupt can end a loop that repeats with the same registers and no writes. Skip the time up to the next event. */
static void loop_back(const uint8_t *to) {
    static uint32_t was[8];
    static const uint8_t *start;
    static uint8_t was_f;
    if (to == start && !touched && was_f == F && R[0] == was[0] && R[1] == was[1] && R[2] == was[2] && R[3] == was[3] && R[4] == was[4] && R[5] == was[5] && R[6] == was[6] && SP == was[7]) {
        if (cpu_cycles < cpu_end) cpu_cycles = cpu_end;
        return;
    }
    start = to; was_f = F; touched = 0;
    for (int i = 0; i < 8; i++) was[i] = R[i];
}

static void step(void) {
#ifdef TLCS_COUNT
    tlcs_count++;
#endif
    const uint8_t *const from = ip;
    const unsigned op = IMM8, n = op & 7;
    uint32_t a;
    switch (op >> 3) {
    case 0x20 >> 3: T(2); *reg8(n) = IMM8; break;
    case 0x28 >> 3: T(3); a = *reg16(n); SP -= 2; tlcs_wr16(SP, (uint16_t)a); break;
    case 0x30 >> 3: T(3); *reg16(n) = (uint16_t)imm16(); break;
    case 0x38 >> 3: T(5); a = R[n]; push32(a); break;
    case 0x40 >> 3: T(5); R[n] = imm32(); break;
    case 0x48 >> 3: T(4); a = tlcs_rd16(SP); SP += 2; *reg16(n) = (uint16_t)a; break;
    case 0x58 >> 3: T(6); a = pop32(); R[n] = a; break;
    case 0x60 >> 3: case 0x68 >> 3: {
        const int8_t d = (int8_t)IMM8;
        if (!cond(op & 15)) { T(2); break; }
        T(5); cpu_cycles += 2 * byte_wait;
        jump(here() + (uint32_t)d);
        if (d < 0 && d > -32) loop_back(ip);
        return;
    }
    case 0x70 >> 3: case 0x78 >> 3: {
        const int16_t d = (int16_t)imm16();
        if (!cond(op & 15)) { T(2); break; }
        T(5); cpu_cycles += 3 * byte_wait;
        jump(here() + (uint32_t)d);
        return;
    }
    case 0x80 >> 3: mem_source(0, R[n], n); break;
    case 0x88 >> 3: T(1); a = R[n] + (uint32_t)(int8_t)IMM8; mem_source(0, a, n); break;
    case 0x90 >> 3: mem_source(1, R[n], n); break;
    case 0x98 >> 3: T(1); a = R[n] + (uint32_t)(int8_t)IMM8; mem_source(1, a, n); break;
    case 0xA0 >> 3: mem_source(2, R[n], n); break;
    case 0xA8 >> 3: T(1); a = R[n] + (uint32_t)(int8_t)IMM8; mem_source(2, a, n); break;
    case 0xB0 >> 3: if (mem_dest(R[n], 0xB0)) return; break;
    case 0xB8 >> 3: T(1); a = R[n] + (uint32_t)(int8_t)IMM8; if (mem_dest(a, 0xB8)) return; break;
    case 0xC0 >> 3: case 0xD0 >> 3: case 0xE0 >> 3: {
        const unsigned z = (op >> 4) - 0xC;
        if (n == 7) { uint8_t *p = reg_code(IMM8 & ~((1u << z) - 1)); if (reg_op(z, p)) return; }
        else if (n < 6) mem_source(z, ea_long(n), n);
        break;
    }
    case 0xC8 >> 3: if (reg_op(0, reg8(n))) return; break;
    case 0xD8 >> 3: if (reg_op(1, (uint8_t *)&R[n])) return; break;
    case 0xE8 >> 3: if (reg_op(2, (uint8_t *)&R[n])) return; break;
    case 0xF0 >> 3:
        if (n == 7) { T(8); a = ip[1]; const uint8_t v = ip[3]; ip += 5; tlcs_wr8(a, v); }
        else if (n < 6 && mem_dest(ea_long(n), 0xF0)) return;
        break;
    case 0xF8 >> 3: software_interrupt(n); return;
    default:
        switch (op) {
        case 0x00: T(2); break;
        case 0x01: case 0x04: unknown(); software_interrupt(2); return;
        case 0x02: T(3); SP -= 2; tlcs_wr16(SP, get_sr()); break;
        case 0x03: T(4); a = tlcs_rd16(SP); SP += 2; set_sr(a); break;
        case 0x05: T(6); cpu9.halted = 1; cpu9.pc = here(); irq_look = 1; break;
        case 0x06: a = IMM8 & 7; T(a == 7 ? 4 : 3); cpu9.iff = (uint8_t)a; irq_look = 1; break;
        case 0x07: T(12); a = tlcs_rd16(SP); SP += 2; { const uint32_t to = pop32(); set_sr(a); cpu9.intnest--; jump(to); } return;
        case 0x08: T(5); a = IMM8; tlcs_wr8(a, IMM8); break;
        case 0x09: T(4); SP -= 1; tlcs_wr8(SP, IMM8); break;
        case 0x0A: T(6); a = IMM8; { const unsigned w = imm16(); tlcs_wr16(a, (uint16_t)w); } break;
        case 0x0B: T(5); { const unsigned w = imm16(); SP -= 2; tlcs_wr16(SP, (uint16_t)w); } break;
        case 0x0C: T(2); set_bank(cpu9.rfp + 1u); break;
        case 0x0D: T(2); set_bank(cpu9.rfp + 3u); break;
        case 0x0E: T(9); jump(pop32()); return;
        case 0x0F: T(11); { const int16_t d = (int16_t)imm16(); a = pop32(); SP += (uint32_t)d; jump(a); } return;
        case 0x10: T(2); F &= (uint8_t)~(TF_H | TF_N | TF_C); break;
        case 0x11: T(2); F = (uint8_t)((F & ~(TF_H | TF_N)) | TF_C); break;
        case 0x12: T(2); F = (uint8_t)((F & ~TF_N) ^ TF_C); break;
        case 0x13: T(2); F = (uint8_t)((F & ~(TF_N | TF_C)) | (F & TF_Z ? 0 : TF_C)); break;
        case 0x14: T(3); SP -= 1; tlcs_wr8(SP, *reg8(1)); break;
        case 0x15: T(4); *reg8(1) = tlcs_rd8(SP); SP += 1; break;
        case 0x16: { T(2); touched = 1; const uint8_t t = F; F = cpu9.f2; cpu9.f2 = t; break; }
        case 0x17: T(2); set_bank(IMM8); break;
        case 0x18: T(3); SP -= 1; tlcs_wr8(SP, F); break;
        case 0x19: T(4); F = tlcs_rd8(SP) & TF_ALL; SP += 1; break;
        case 0x1A: T(5); jump(imm16()); return;
        case 0x1B: T(6); jump(imm24()); return;
        case 0x1C: T(9); a = imm16(); push32(here()); jump(a); return;
        case 0x1D: T(10); a = imm24(); push32(here()); jump(a); return;
        case 0x1E: T(10); { const int16_t d = (int16_t)imm16(); push32(here()); jump(here() + (uint32_t)d); } return;
        default: unknown(); break;
        }
    }
    cpu_cycles += (int32_t)(ip - from) * byte_wait;
}
#ifndef TLCS_SLOW
#include "tlcs_fast.h"
#endif

void tlcs_run(void) {
    jump(cpu9.pc);
    while (cpu_cycles < cpu_end) {
        if (irq_look) {
            irq_look = 0;
            cpu9.pc = here();
            if (io_irq()) { jump(cpu9.pc); continue; }
        }
        if (cpu9.halted) { cpu_cycles = cpu_end; break; }
        if ((uint32_t)(ip - lo) >= PAGE) jump(here());
#ifdef TLCS_SLOW
        step();
#else
        fast();
#endif
    }
    cpu9.pc = here();
}
