#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../main/slots.h"

enum { SECTOR = 4096, SMALL = 12, NMAX = 256, BIG = 65536, FIRST = SECTOR - T9_SLOT_HDR, MORE = SECTOR - 4 };
static uint8_t mem[NMAX * SECTOR];
static t9_sector tab[NMAX], tab2[NMAX];
static long budget = -1;
static long used, erases[NMAX];
static int fails;
static unsigned harsh;
static uint32_t last_woff;
static size_t last_wn;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int f_read(void *c, uint32_t off, void *d, size_t n) { (void)c; if (off + n > sizeof mem) return -1; memcpy(d, mem + off, n); return 0; }
static int f_erase(void *c, uint32_t off, size_t n) {
    (void)c;
    for (uint32_t s = off; s < off + n; s += SECTOR) {
        if (budget == 0) { memset(mem + s, 0xA5, SECTOR); return -1; }
        if (budget > 0) budget--;
        memset(mem + s, 0xFF, SECTOR); used++; erases[s / SECTOR]++;
    }
    return 0;
}
static int f_write(void *c, uint32_t off, const void *src, size_t n) {
    (void)c;
    last_woff = off; last_wn = n;
    for (size_t i = 0; i < n; i++) {
        if (budget == 0) {
            if (harsh) {
                mem[off + i] &= ((const uint8_t *)src)[i] | 0x0F;
                for (size_t j = i + 1; j < n && (off + j) % 256 != 0; j++) { harsh = harsh * 1103515245u + 12345u; if (harsh >> 16 & 1) mem[off + j] &= ((const uint8_t *)src)[j]; }
            }
            return -1;
        }
        if (budget > 0) budget--;
        mem[off + i] &= ((const uint8_t *)src)[i]; used++;
    }
    return 0;
}
static t9_flash flash(int sectors) { return (t9_flash){ f_read, f_erase, f_write, NULL, (uint32_t)sectors * SECTOR, SECTOR }; }
static void open_on(t9_slots *s, t9_sector *t, int sectors) { const t9_flash fl = flash(sectors); CHECK(t9_slots_open(s, &fl, t, NMAX) == 0 && s->nsec == (uint32_t)sectors); }
static void fresh(t9_slots *s, int sectors) { memset(mem, 0xFF, sizeof mem); open_on(s, tab, sectors); }

static uint8_t b[BIG + SECTOR];
static void rec(uint8_t *d, uint32_t len, int tag) { for (uint32_t i = 0; i < len; i++) d[i] = (uint8_t)(tag * 31 + i * 7 + (i >> 8)); }
static int put(t9_slots *s, const char *key, int tag, uint32_t len) { rec(b, len, tag); return t9_slots_write(s, key, b, len); }
static int same(t9_slots *s, const char *key, int tag, uint32_t len) {
    static uint8_t got[BIG + SECTOR], want[BIG + SECTOR];
    if (!tag) return t9_slots_read(s, key, got, sizeof got) < 0;
    if (t9_slots_read(s, key, got, sizeof got) != (int32_t)len) return 0;
    rec(want, len, tag);
    return !memcmp(got, want, len);
}

typedef struct { const char *key; int tag; uint32_t len; } op;
static int apply(t9_slots *s, const op *o) {
    if (!o->key) { while (t9_slots_trim_step(s)) if (budget == 0) return -1; return budget == 0 ? -1 : 0; }
    return o->tag ? put(s, o->key, o->tag, o->len) : t9_slots_delete(s, o->key);
}
static void sweep(int sectors, const op *before, int nb, const op *o, unsigned seed) {
    static uint8_t start[SMALL * SECTOR];
    t9_slots s;
    fresh(&s, sectors);
    op was[2] = { { "A", 0, 0 }, { "B", 0, 0 } }, now[2];
    for (int i = 0; i < nb; i++) { CHECK(apply(&s, &before[i]) == 0); if (before[i].key) was[before[i].key[0] - 'A'] = before[i]; }
    memcpy(now, was, sizeof now);
    if (o->key) now[o->key[0] - 'A'] = *o;
    memcpy(start, mem, (size_t)sectors * SECTOR);
    static t9_sector tab0[NMAX];
    memcpy(tab0, tab, sizeof tab0);
    const t9_slots s0 = s;
    for (long cut = 0;; cut += seed ? 13 : 1) {
        memcpy(mem, start, (size_t)sectors * SECTOR);
        memcpy(tab, tab0, sizeof tab);
        s = s0;
        used = 0; budget = cut; harsh = seed * 2654435761u + (seed ? (unsigned)cut : 0);
        const int rc = apply(&s, o);
        budget = -1; harsh = 0;
        t9_slots r;
        open_on(&r, tab2, sectors);
        int ok = 1;
        for (int k = 0; k < 2; k++) ok &= same(&r, was[k].key, rc == 0 ? now[k].tag : was[k].tag, rc == 0 ? now[k].len : was[k].len) || (rc && same(&r, now[k].key, now[k].tag, now[k].len));
        if (!ok) { printf("  %s tag %d, %d sectors, seed %u, cut after %ld (rc %d)\n", o->key ? o->key : "trim", o->tag, sectors, seed, cut, rc); CHECK(ok); return; }
        if (rc) {
            CHECK(apply(&r, o) == 0);
            for (int k = 0; k < 2; k++) CHECK(same(&r, now[k].key, now[k].tag, now[k].len));
        }
        if (rc == 0) break;
    }
}
static void test_power_cut(unsigned seed) {
    const op h[] = { { "A", 1, 5000 }, { "B", 2, 100 }, { "A", 3, 7000 }, { "B", 4, 4000 }, { "A", 5, 3 }, { "A", 0, 0 }, { NULL, 0, 0 } };
    for (int i = 0; i < 7; i++) sweep(SMALL, h, i, &h[i], seed);
    const op tight[] = { { "A", 1, 5000 }, { "B", 2, 5000 }, { "A", 3, 5000 }, { "B", 4, 5000 }, { "A", 5, 8000 } };
    for (int i = 0; i < 5; i++) sweep(6, tight, i, &tight[i], seed);
    const op del[] = { { "A", 1, 9000 }, { "A", 2, 9000 }, { "B", 3, 10 }, { "A", 0, 0 } };
    sweep(SMALL, del, 3, &del[3], seed);
}

static void test_refusal(void) {
    t9_slots s;
    fresh(&s, 6);
    CHECK(put(&s, "A", 1, 5000) == 0 && put(&s, "B", 2, 100) == 0 && put(&s, "C", 3, 100) == 0);
    const long before = used;
    CHECK(put(&s, "D", 4, 1) == T9_SLOTS_FULL && put(&s, "B", 5, 5000) == T9_SLOTS_FULL && used == before);
    for (int i = 0; i < 20; i++) CHECK(put(&s, "A", 10 + i, 5000) == 0 && put(&s, "B", 40 + i, 100) == 0 && put(&s, "C", 70 + i, 100) == 0);
    t9_slots r;
    open_on(&r, tab2, 6);
    CHECK(same(&r, "A", 29, 5000) && same(&r, "B", 59, 100) && same(&r, "C", 89, 100) && same(&r, "D", 0, 0));
    CHECK(t9_slots_delete(&r, "C") == 0 && t9_slots_delete(&r, "C") == 0 && put(&r, "D", 4, 1) == 0);
    CHECK(same(&r, "A", 29, 5000) && same(&r, "B", 59, 100) && same(&r, "C", 0, 0) && same(&r, "D", 4, 1));
}

static void name(char *k, int i) { snprintf(k, 16, "p/game%d", i); }
static int nkeys; static uint32_t nbytes;
static void on_key(void *ctx, const char *key, uint32_t bytes) { (void)ctx; CHECK(!strncmp(key, "p/game", 6)); nkeys++; nbytes += bytes; }

static void test_partitions(void) {
    static const struct { int sectors; uint32_t save; int large; } T[] = { { 32, 4096, 15 }, { 128, BIG, 6 }, { 256, BIG, 14 } };
    char k[16];
    for (int t = 0; t < 3; t++) {
        const int N = T[t].sectors;
        t9_slots s, r;
        fresh(&s, N);
        int n = 0;
        while (n < 100 && put(&s, (name(k, n), k), n + 1, 40 + (uint32_t)n) == 0) n++;
        CHECK(n == (N == 32 ? 31 : 100));
        while (n < NMAX && put(&s, (name(k, n), k), n + 1, 40 + (uint32_t)n) == 0) n++;
        CHECK(n == N - 1 && put(&s, (name(k, n), k), 1, 40) == T9_SLOTS_FULL);
        for (int i = 0; i < n; i++) { name(k, i); CHECK(put(&s, k, i + 7, 60 + (uint32_t)i) == 0); }
        open_on(&r, tab2, N);
        for (int i = 0; i < n; i++) { name(k, i); CHECK(same(&r, k, i + 7, 60 + (uint32_t)i)); }
        nkeys = 0; nbytes = 0; t9_slots_each(&r, on_key, NULL); CHECK(nkeys == n && nbytes == (uint32_t)n * SECTOR);

        fresh(&s, N);
        for (n = 0; put(&s, (name(k, n), k), n + 1, T[t].save) == 0;) n++;
        CHECK(n == T[t].large);
        for (int i = 0; i < n; i++) { name(k, i); CHECK(put(&s, k, i + 3, T[t].save) == 0 && same(&s, k, i + 3, T[t].save)); }
        for (int i = 0; i < n; i++) { name(k, i); CHECK(same(&s, k, i + 3, T[t].save)); }

        fresh(&s, N);
        for (n = 0; put(&s, (name(k, n), k), n + 1, 40) == 0;) n++;
        for (int i = 0; i < n; i += 2) { name(k, i); CHECK(t9_slots_delete(&s, k) == 0); }
        CHECK(put(&s, "big", 9, T[t].save) == 0);
        open_on(&r, tab2, N);
        CHECK(same(&r, "big", 9, T[t].save));
        for (int i = 1; i < n; i += 2) { name(k, i); CHECK(same(&r, k, i + 1, 40)); }
    }
}

static void test_wear(void) {
    t9_slots s;
    fresh(&s, SMALL);
    CHECK(put(&s, "B", 1, 64) == 0);
    memset(erases, 0, sizeof erases);
    for (int i = 0; i < 1100; i++) { CHECK(put(&s, "A", i, 64) == 0); while (t9_slots_trim_step(&s)) {} }
    for (int i = 1; i < SMALL; i++) CHECK(erases[i] >= 98 && erases[i] <= 102);
    CHECK(erases[0] == 0 && same(&s, "A", 1099, 64) && same(&s, "B", 1, 64));
}

static void test_trim(void) {
    t9_slots s;
    fresh(&s, SMALL);
    CHECK(put(&s, "A", 1, 9000) == 0 && put(&s, "B", 2, 5000) == 0 && put(&s, "A", 3, 9000) == 0);
    while (t9_slots_trim_step(&s)) {}
    int blank = 0;
    for (int i = 0; i < SMALL; i++) { int e = 1; for (int k = 0; k < SECTOR; k++) e &= mem[i * SECTOR + k] == 0xFF; blank += e; }
    CHECK(blank == SMALL - 5 && same(&s, "A", 3, 9000) && same(&s, "B", 2, 5000));
    used = 0; memset(erases, 0, sizeof erases);
    CHECK(put(&s, "A", 5, 9000) == 0 && used == 9000 + T9_SLOT_HDR + 2 * 4);
    for (int i = 0; i < SMALL; i++) CHECK(erases[i] == 0);
    CHECK(last_wn == T9_SLOT_HDR && last_woff % SECTOR == 0);
}

static void test_damage_and_limits(void) {
    t9_slots s, r;
    const long where[] = { T9_SLOT_HDR + 500, 4, 120, 2 * SECTOR + 1, 2 * SECTOR + 700 };
    for (size_t i = 0; i < sizeof where / sizeof where[0]; i++) {
        fresh(&s, SMALL);
        CHECK(put(&s, "G", 1, 9000) == 0 && put(&s, "G", 2, 9000) == 0);
        mem[3 * SECTOR + where[i]] ^= 0x01;
        open_on(&r, tab2, SMALL);
        CHECK(same(&r, "G", 1, 9000));
        CHECK(same(&s, "G", 1, 9000));
    }
    CHECK(put(&s, "L", 1, FIRST + T9_SLOT_TAILS * MORE + 1) == -1);
    char longkey[80]; memset(longkey, 'k', 79); longkey[79] = 0;
    CHECK(t9_slots_write(&s, longkey, b, 1) == -1);
    longkey[T9_KEY_MAX] = 0;
    CHECK(t9_slots_write(&s, longkey, b, 1) == 0 && t9_slots_read(&s, longkey, b, 1) == 1);
    CHECK(put(&s, "E", 1, 0) == 0 && t9_slots_read(&s, "E", b, BIG) == 0 && put(&s, "F", 6, FIRST) == 0 && same(&s, "F", 6, FIRST));
    const t9_flash one = flash(1);
    CHECK(t9_slots_open(&r, &one, tab2, NMAX) == -1);
    memset(mem, 0x00, sizeof mem);
    open_on(&r, tab2, SMALL);
    CHECK(same(&r, "G", 0, 0) && put(&r, "G", 3, 9000) == 0 && same(&r, "G", 3, 9000));
}

static void test_payload_like_a_header(void) {
    t9_slots s, r;
    fresh(&s, SMALL);
    CHECK(put(&s, "A", 1, 10) == 0);
    static uint8_t p[3 * SECTOR];
    for (uint32_t o = 0; o + T9_SLOT_HDR <= sizeof p; o += 4) memcpy(p + o, mem, 4);
    memcpy(p + FIRST, mem, T9_SLOT_HDR + 10);
    CHECK(t9_slots_write(&s, "B", p, sizeof p) == 0 && t9_slots_delete(&s, "A") == 0);
    open_on(&r, tab2, SMALL);
    CHECK(same(&r, "A", 0, 0) && t9_slots_read(&r, "B", b, sizeof b) == (int32_t)sizeof p && !memcmp(b, p, sizeof p));
}

int main(void) {
    CHECK(t9_crc32(0, "123456789", 9) == 0xCBF43926u);
    CHECK(t9_crc32(t9_crc32(0, "1234", 4), "56789", 5) == 0xCBF43926u);
    for (unsigned seed = 0; seed <= 3; seed++) test_power_cut(seed);
    test_refusal();
    test_partitions();
    test_wear();
    test_trim();
    test_damage_and_limits();
    test_payload_like_a_header();
    printf(fails ? "test_slots: %d FAILED\n" : "test_slots: all passed\n", fails);
    return fails != 0;
}
