/* Fast path for the most frequent instructions, with the state in local variables. step() runs the other instructions. */
#define SAVE() (ip = p, cpu_cycles = t, F = (uint8_t)f, touched |= wrote)
#define LOAD() (p = ip, t = cpu_cycles, f = F, lo_ = lo, bw = byte_wait, end = cpu_end, wrote = 0)
#define TIME(states, bytes) (wait = (bytes) * bw, t += 2 * (states) + wait)      /* The machine reads the time without the wait for the code bytes, as in step(). */
/* Pages with an address are accessed directly. Other accesses go through the machine, which can read the time and change the stop time. */
#define READ(z, type, to, at) do { const uint32_t a_ = (at) & 0xFFFFFF; const uint8_t *m_ = rd_page[a_ >> PAGE_BITS]; \
    if (m_ && (a_ & (PAGE - 1)) <= PAGE - sizeof(type)) to = ((const struct __attribute__((packed)) { type v; } *)(const void *)(m_ + (a_ & (PAGE - 1))))->v; else { t -= wait; SAVE(); to = (type)rdz(z, a_); LOAD(); t += wait; } } while (0)
#define WRITE(z, type, at, value) do { const uint32_t a_ = (at) & 0xFFFFFF; const type v_ = (type)(value); uint8_t *m_ = wr_page[a_ >> PAGE_BITS]; wrote = 1; \
    if (m_ && (a_ & (PAGE - 1)) <= PAGE - sizeof(type)) ((struct __attribute__((packed)) { type v; } *)(void *)(m_ + (a_ & (PAGE - 1))))->v = v_; else { t -= wait; SAVE(); wrz(z, a_, v_); LOAD(); t += wait; } } while (0)
#define S16(q) ((uint32_t)(int16_t)((q)[0] | (q)[1] << 8))
#define U24(q) ((q)[0] | (uint32_t)(q)[1] << 8 | (uint32_t)(q)[2] << 16)
#define HERE(q) (page_at + (uint32_t)((q) - lo_))
#define GO(to) do { const uint32_t to_ = (to) & 0xFFFFFF, o_ = to_ - page_at; if (o_ < PAGE) p = lo_ + o_; else { SAVE(); jump(to_); LOAD(); } } while (0)
#define TEST(cc) (((cc) & 7) == 6 ? (f >> 6 & 1) ^ ((cc) >> 3) : ((cc) & 7) == 7 ? (f & 1) ^ ((cc) >> 3) : (cc) == 8 ? 1u : (F = (uint8_t)f, (unsigned)cond(cc)))
#define FLAGS(what) (F = (uint8_t)f, (what), f = F)

static void fast(void) {
    const uint8_t *p, *lo_;
    int32_t t, end, bw, wait;
    unsigned f;
    uint8_t wrote;
    LOAD();
    while (t < end) {
        if ((uint32_t)(p - lo_) >= PAGE) { SAVE(); jump(here()); LOAD(); }
#ifdef TLCS_COUNT
        tlcs_count++;
#endif
        const unsigned op = p[0], n = op & 7;
        switch (op >> 3) {
        case 0x20 >> 3: *reg8(n) = p[1]; p += 2; TIME(2, 2); continue;
        case 0x28 >> 3: { const uint16_t v = *reg16(n); SP -= 2; TIME(3, 1); p++; WRITE(1, uint16_t, SP, v); continue; }
        case 0x30 >> 3: *reg16(n) = (uint16_t)(p[1] | p[2] << 8); p += 3; TIME(3, 3); continue;
        case 0x38 >> 3: { const uint32_t v = R[n]; SP -= 4; TIME(5, 1); p++; WRITE(2, uint32_t, SP, v); continue; }
        case 0x40 >> 3: R[n] = U24(p + 1) | (uint32_t)p[4] << 24; p += 5; TIME(5, 5); continue;
        case 0x58 >> 3: { uint32_t v; TIME(6, 1); p++; READ(2, uint32_t, v, SP); SP += 4; R[n] = v; continue; }
        case 0x60 >> 3: case 0x68 >> 3: {
            const int32_t d = (int8_t)p[1];
            p += 2;
            if (!TEST(op & 15)) { TIME(2, 2); continue; }
            TIME(5, 2);
            GO(HERE(p) + (uint32_t)d);
            if (d < 0 && d > -32) { SAVE(); loop_back(ip); LOAD(); }
            continue;
        }
        case 0x70 >> 3: case 0x78 >> 3: {
            const uint32_t d = S16(p + 1);
            p += 3;
            if (!TEST(op & 15)) { TIME(2, 3); continue; }
            TIME(5, 3);
            GO(HERE(p) + d);
            continue;
        }
        case 0x88 >> 3: case 0x98 >> 3: case 0xA8 >> 3: {
            const unsigned k = p[2], z = (op >> 4) - 8;
            const uint32_t a = R[n] + (uint32_t)(int8_t)p[1];
            if ((k & 0xF8) == 0x20) {
                p += 3; TIME(z == 2 ? 7 : 5, 3);
                if (z == 0) { uint8_t v; READ(0, uint8_t, v, a); *reg8(k & 7) = v; }
                else if (z == 1) { uint16_t v; READ(1, uint16_t, v, a); *reg16(k & 7) = v; }
                else { uint32_t v; READ(2, uint32_t, v, a); R[k & 7] = v; }
                continue;
            }
            if (k == 0x3F && z == 0) { uint8_t v; const uint8_t i = p[3]; p += 4; TIME(6, 4); READ(0, uint8_t, v, a); FLAGS(sub_flags(0, v, i, 0)); continue; }
            break;
        }
        case 0xB8 >> 3: {
            const unsigned k = p[2];
            const uint32_t a = R[n] + (uint32_t)(int8_t)p[1];
            switch (k >> 3) {
            case 0x30 >> 3: p += 3; TIME(5, 3); R[k & 7] = a; continue;
            case 0x40 >> 3: p += 3; TIME(5, 3); WRITE(0, uint8_t, a, *reg8(k & 7)); continue;
            case 0x50 >> 3: p += 3; TIME(5, 3); WRITE(1, uint16_t, a, *reg16(k & 7)); continue;
            case 0x60 >> 3: p += 3; TIME(7, 3); WRITE(2, uint32_t, a, R[k & 7]); continue;
            default: break;
            }
            break;
        }
        case 0xC0 >> 3: {
            if (n == 2) {
                const uint32_t a = U24(p + 1);
                const unsigned k = p[4];
                uint8_t v;
                if ((k & 0xF8) == 0x20) { p += 5; TIME(7, 5); READ(0, uint8_t, v, a); *reg8(k & 7) = v; continue; }
                if ((k & 0xF8) == 0xF8) { p += 5; TIME(7, 5); READ(0, uint8_t, v, a); FLAGS(sub_flags(0, v, *reg8(k & 7), 0)); continue; }
                if (k == 0x3F) { const uint8_t i = p[5]; p += 6; TIME(8, 6); READ(0, uint8_t, v, a); FLAGS(sub_flags(0, v, i, 0)); continue; }
            } else if (n == 3 && p[1] == 3) {
                const unsigned k = p[4];
                if (k != 0x3F && (k & 0xF8) != 0x20) break;
                const uint32_t a = getz(2, reg_code(p[2] & ~3u)) + (uint32_t)(int8_t)*reg_code(p[3]);
                uint8_t v;
                if (k == 0x3F) { const uint8_t i = p[5]; p += 6; TIME(8, 6); READ(0, uint8_t, v, a); FLAGS(sub_flags(0, v, i, 0)); }
                else { p += 5; TIME(7, 5); READ(0, uint8_t, v, a); *reg8(k & 7) = v; }
                continue;
            } else if (n == 7) {
                const unsigned k = p[2];
                if ((k & 0xF8) == 0x88) { *reg8(k & 7) = *reg_code(p[1]); p += 3; TIME(2, 3); continue; }
                if ((k & 0xF8) == 0x98) { *reg_code(p[1]) = *reg8(k & 7); p += 3; TIME(2, 3); continue; }
                if ((k & 0xF8) == 0x60) { uint8_t *r = reg_code(p[1]); FLAGS(*r = (uint8_t)inc_flags(0, *r, k & 7 ? k & 7 : 8)); p += 3; TIME(2, 3); continue; }
                if (k == 0xCF) { FLAGS(sub_flags(0, *reg_code(p[1]), p[3], 0)); p += 4; TIME(3, 4); continue; }
            }
            break;
        }
        case 0xC8 >> 3: {
            const unsigned k = p[1];
            uint8_t *const r = reg8(n);
            switch (k >> 3) {
            case 0x60 >> 3: FLAGS(*r = (uint8_t)inc_flags(0, *r, k & 7 ? k & 7 : 8)); break;
            case 0x88 >> 3: *reg8(k & 7) = *r; break;
            case 0x98 >> 3: *r = *reg8(k & 7); break;
            case 0xA8 >> 3: *r = k & 7; break;
            case 0xC8 >> 3: FLAGS(k == 0xCF ? (void)sub_flags(0, *r, p[2], 0) : (void)(*r = (uint8_t)alu(k & 7, 0, *r, p[2]))); p += 3; TIME(3, 3); continue;
            case 0xD8 >> 3: FLAGS(sub_flags(0, *r, k & 7, 0)); break;
            case 0xF0 >> 3: FLAGS(sub_flags(0, *reg8(k & 7), *r, 0)); break;
            default: goto other;
            }
            p += 2; TIME(2, 2);
            continue;
        }
        case 0xD8 >> 3: {
            const unsigned k = p[1];
            uint16_t *const r = reg16(n);
            switch (k >> 3) {
            case 0x10 >> 3:
                if (k == 0x12) *r = (uint8_t)*r; else if (k == 0x13) *r = (uint16_t)(int8_t)*r; else goto other;
                p += 2; TIME(3, 2); continue;
            case 0x60 >> 3: *r = (uint16_t)(*r + (k & 7 ? k & 7 : 8)); break;
            case 0x68 >> 3: *r = (uint16_t)(*r - (k & 7 ? k & 7 : 8)); break;
            case 0x80 >> 3: FLAGS(*reg16(k & 7) = (uint16_t)add_flags(1, *reg16(k & 7), *r, 0)); break;
            case 0x88 >> 3: *reg16(k & 7) = *r; break;
            case 0x98 >> 3: *r = *reg16(k & 7); break;
            case 0xA8 >> 3: *r = k & 7; break;
            case 0xC8 >> 3: { const uint16_t i = (uint16_t)(p[2] | p[3] << 8); FLAGS(k == 0xCF ? (void)sub_flags(1, *r, i, 0) : (void)(*r = (uint16_t)alu(k & 7, 1, *r, i))); p += 4; TIME(4, 4); continue; }
            case 0xD8 >> 3: FLAGS(sub_flags(1, *r, k & 7, 0)); break;
            case 0xF0 >> 3: FLAGS(sub_flags(1, *reg16(k & 7), *r, 0)); break;
            default: goto other;
            }
            p += 2; TIME(2, 2);
            continue;
        }
        case 0xE8 >> 3: {
            const unsigned k = p[1];
            uint32_t *const r = &R[n];
            switch (k >> 3) {
            case 0x10 >> 3:
                if (k == 0x12) *r = (uint16_t)*r; else if (k == 0x13) *r = (uint32_t)(int16_t)*r; else goto other;
                p += 2; TIME(3, 2); continue;
            case 0x60 >> 3: *r += k & 7 ? k & 7 : 8; break;
            case 0x68 >> 3: *r -= k & 7 ? k & 7 : 8; break;
            case 0x80 >> 3: FLAGS(R[k & 7] = add_flags(2, R[k & 7], *r, 0)); break;
            case 0x88 >> 3: R[k & 7] = *r; break;
            case 0x98 >> 3: *r = R[k & 7]; break;
            default: goto other;
            }
            p += 2; TIME(2, 2);
            continue;
        }
        case 0xF0 >> 3:
            if (n == 2) {
                const uint32_t a = U24(p + 1);
                const unsigned k = p[4];
                if ((k & 0xF8) == 0x30) { R[k & 7] = a; p += 5; TIME(7, 5); continue; }
                if ((k & 0xF8) == 0x40) { p += 5; TIME(7, 5); WRITE(0, uint8_t, a, *reg8(k & 7)); continue; }
                if ((k & 0xF8) == 0x50) { p += 5; TIME(7, 5); WRITE(1, uint16_t, a, *reg16(k & 7)); continue; }
            } else if (n == 3 && (p[1] == 3 || p[1] == 7) && (p[4] & 0xF8) == 0x30) {       /* lda XRR,(r + r8) and (r + r16) */
                const uint32_t i = p[1] == 3 ? (uint32_t)(int8_t)*reg_code(p[3]) : (uint32_t)(int16_t)getz(1, reg_code(p[3] & ~1u));
                R[p[4] & 7] = getz(2, reg_code(p[2] & ~3u)) + i;
                p += 5; TIME(7, 5);
                continue;
            }
            break;
        default:
            if (op == 0x0E) { uint32_t to; wait = 0; t += 18; p++; READ(2, uint32_t, to, SP); SP += 4; GO(to); continue; }
            if (op == 0x1D || op == 0x1E) {
                const uint32_t back = HERE(p + (op == 0x1D ? 4 : 3)), to = op == 0x1D ? U24(p + 1) : back + S16(p + 1);
                wait = 0; t += 20; SP -= 4;
                WRITE(2, uint32_t, SP, back);
                GO(to);
                continue;
            }
            if (op == 0x0B) { const uint16_t v = (uint16_t)(p[1] | p[2] << 8); p += 3; TIME(5, 3); SP -= 2; WRITE(1, uint16_t, SP, v); continue; }
            break;
        }
    other:
#ifdef TLCS_COUNT
        tlcs_count--;                                   /* step() counts this instruction. */
#endif
        SAVE();
        step();
        LOAD();
        if (irq_look || cpu9.halted) break;
    }
    SAVE();
}
