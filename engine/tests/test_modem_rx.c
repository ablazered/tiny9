#include <time.h>
#include "modem_test.h"
#include "modem_rx.h"
#include "cart.h"

int modem_failures;

#define MAXSEG 64
typedef struct { uint32_t pos, mask; int pc, np, segno; } seg_rec;
static seg_rec recs[MAXSEG];
static int nrecs;
static void hook(uint32_t pos, int pc, int np, int segno, uint32_t mask) {
    if (nrecs < MAXSEG) recs[nrecs++] = (seg_rec){ pos, mask, pc, np, segno };
}

static uint8_t *load(const char *name, long *n) {
    char path[160];
    snprintf(path, sizeof path, "build/modem/rx/%s", name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("FAIL cannot open %s\n", path); modem_failures++; *n = 0; return calloc(1, 8); }
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)*n + 8);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) modem_failures++;
    fclose(f);
    return b;
}

typedef struct { tc_modem_st st; uint32_t len, crc; uint8_t *bytes; double seconds; } outcome;

static outcome run(const int16_t *x, long n, int rate48, int chunk) {
    outcome o = {0};
    clock_t t0 = clock();
    tc_modem_reset();
    nrecs = 0;
    for (long at = 0; at < n;) {
        long c = chunk ? chunk : 1 + (long)trnd_n(4000);
        if (c > n - at) c = n - at;
        if (rate48) tc_modem_push48(x + at, (int)c); else tc_modem_push16(x + at, (int)c);
        at += c;
    }
    tc_modem_flush();
    o.seconds = (double)(clock() - t0) / CLOCKS_PER_SEC;
    tc_modem_status(&o.st);
    const uint8_t *p;
    if (tc_modem_result(&p, &o.len) == 0) {
        o.bytes = malloc(o.len);
        memcpy(o.bytes, p, o.len);
        o.crc = tc_crc32_update(0, p, o.len);
    }
    return o;
}

static int same_counts(const outcome *a, const outcome *b) {
    return a->st.segs_ok == b->st.segs_ok && a->st.segs_bad == b->st.segs_bad && a->st.pk_ok == b->st.pk_ok &&
           a->st.pk_bad == b->st.pk_bad && a->st.rank == b->st.rank && a->st.done == b->st.done && a->len == b->len;
}

static int compare_trace(const char *name) {
    char file[64];
    long n;
    snprintf(file, sizeof file, "%s.trace", name);
    char *txt = (char *)load(file, &n);
    txt[n] = 0;
    int line = 0, py_done = -1;
    for (char *s = txt; *s;) {
        unsigned pos, mask; int pc, np, sn;
        if (sscanf(s, "%u %d %d %d %x", &pos, &pc, &np, &sn, &mask) == 5) {
            if (line < nrecs) {
                seg_rec *r = &recs[line];
                if (r->pc != pc || r->np != np || r->segno != sn || r->mask != mask || (r->pos > pos ? r->pos - pos : pos - r->pos) > 1) {
                    modem_failures++;
                    printf("FAIL %s segment %d: C pos %u pc %d np %d seg %d mask %x, Python pos %u pc %d np %d seg %d mask %x\n", name,
                           line, r->pos, r->pc, r->np, r->segno, r->mask, pos, pc, np, sn, mask);
                }
            }
            line++;
        } else if (sscanf(s, "done %d", &py_done) == 1) break;
        while (*s && *s != '\n') s++;
        if (*s) s++;
    }
    if (line != nrecs) { modem_failures++; printf("FAIL %s: Python demodulated %d segments, C %d\n", name, line, nrecs); }
    free(txt);
    return py_done;
}

typedef struct { double audio, cpu; } timing;

static void case_run(const char *name, int has48, int expect_done, timing *tm) {
    char f[64];
    long n, n48, nc;
    snprintf(f, sizeof f, "%s.s16", name);
    int16_t *x = (int16_t *)load(f, &n);
    snprintf(f, sizeof f, "%s.cart", name);
    uint8_t *cart = load(f, &nc);
    outcome a = run(x, n / 2, 0, 0);
    if (expect_done > 0) {
        CHECK(a.st.done);
        CHECK_EQ(a.len, nc);
        CHECK(a.bytes && memcmp(a.bytes, cart, (size_t)nc) == 0);
        CHECK_EQ(a.crc, tc_crc32_update(0, cart, (uint32_t)nc));
    }
    tc_modem_trace(hook);
    outcome b = run(x, n / 2, 0, 4000);
    CHECK(same_counts(&a, &b));
    CHECK_EQ(a.st.done, compare_trace(name));
    if (expect_done >= 0) CHECK_EQ(a.st.done, expect_done);
    outcome c = run(x, n / 2, 0, 1000);
    CHECK(same_counts(&a, &c) && a.crc == c.crc);
    tc_modem_trace(0);
    printf("modem rx %s: %.1f s audio, done=%d, segments ok/bad %u/%u, packets ok/bad %u/%u, rank %u/%u, %.3f s CPU\n", name,
           (double)(n / 2) / 16000, a.st.done, a.st.segs_ok, a.st.segs_bad, a.st.pk_ok, a.st.pk_bad, a.st.rank, a.st.k, b.seconds);
    tm->audio += (double)(n / 2) / 16000; tm->cpu += b.seconds;
    if (has48) {
        snprintf(f, sizeof f, "%s48.s16", name);
        int16_t *y = (int16_t *)load(f, &n48);
        outcome d = run(y, n48 / 2, 1, 0), e = run(y, n48 / 2, 1, 7777);
        CHECK(d.st.done && d.len == (uint32_t)nc && d.bytes && memcmp(d.bytes, cart, (size_t)nc) == 0);
        CHECK(same_counts(&d, &e));
        printf("modem rx %s at 48 kHz: done=%d, segments ok/bad %u/%u, packets ok/bad %u/%u, %.3f s CPU for %.1f s\n", name, d.st.done,
               d.st.segs_ok, d.st.segs_bad, d.st.pk_ok, d.st.pk_bad, e.seconds, (double)(n48 / 2) / 48000);
        free(y); free(d.bytes); free(e.bytes);
    }
    free(x); free(cart); free(a.bytes); free(b.bytes); free(c.bytes);
}

static void garbage(void) {
    enum { N = 16000 * 40 };
    static int16_t x[N];
    for (int kind = 0; kind < 5; kind++) {
        for (long i = 0; i < N; i++) {
            uint32_t r = trnd();
            switch (kind) {
            case 0: x[i] = (int16_t)r; break;
            case 1: x[i] = (int16_t)((int)(r % 201) - 100); break;
            case 2: x[i] = 0; break;
            case 3: x[i] = (i / 50) & 1 ? 32767 : -32768; break;
            default: x[i] = (i % 8000) < 200 ? (int16_t)r : (int16_t)((i * 37) & 0xFFF); break;
            }
        }
        for (int rate48 = 0; rate48 < 2; rate48++) {
            outcome o = run(x, rate48 ? N / 3 * 3 : N, rate48, 0);
            CHECK(!o.st.done);
            CHECK(!o.bytes);
        }
    }
    printf("modem rx: noise, silence and square wave (40 s each, 16 and 48 kHz): never done\n");
}

static void junk_after_chirp(const char *name) {
    long n, nc;
    char f[64];
    snprintf(f, sizeof f, "%s.s16", name);
    int16_t *x = (int16_t *)load(f, &n);
    snprintf(f, sizeof f, "%s.cart", name);
    free(load(f, &nc));
    n /= 2;
    for (long i = 4000; i < n; i += 6001) for (long j = 0; j < 3000 && i + j < n; j++) x[i + j] = (int16_t)trnd();
    outcome o = run(x, n, 0, 0);
    CHECK(!o.st.done && !o.bytes);
    printf("modem rx: %s with noise bursts every 6001 samples: not done (segments ok/bad %u/%u)\n", name, o.st.segs_ok, o.st.segs_bad);
    free(x);
}

int main(void) {
    timing tm = {0};
    case_run("F_clean", 1, 1, &tm);
    {
        long n;
        int16_t *x = (int16_t *)load("F_clean.s16", &n);
        outcome o = run(x, n / 2, 0, 0);
        tc_cart_info ci;
        CHECK_EQ(tc_cart_parse(o.bytes, o.len, &ci), TC_CART_OK);
        free(x); free(o.bytes);
    }
    case_run("F_exact", 1, 1, &tm);                             /* The file ends with the last packet, so the decimator's delay must be flushed. */
    case_run("F_opus", 0, 1, &tm);
    case_run("A_room", 1, 1, &tm);
    for (int s = 1; s <= 5; s++) {
        char name[16];
        snprintf(name, sizeof name, "F_seed%d", s); case_run(name, 0, -1, &tm);
        snprintf(name, sizeof name, "A_seed%d", s); case_run(name, 0, -1, &tm);
    }
    garbage();
    junk_after_chirp("F_opus");
    printf("modem rx: %.1f s of audio decoded in %.2f s CPU (%.4f s per second of audio)\n", tm.audio, tm.cpu, tm.cpu / tm.audio);
    if (modem_failures) { printf("modem rx: %d FAILED\n", modem_failures); return 1; }
    printf("modem rx: all tests passed\n");
    return 0;
}
