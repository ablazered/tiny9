/* Debug profiler (`prof N`): exclusive real time and modeled cost per family of Lua calls. */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_cpu.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"
#include "lua.h"
#include "tc.h"
#include "prof.h"

extern uint32_t tc_algo_work;
volatile int t9_prof_on;

enum { MAXROWS = 200, HASH = 512, MAXD = 32, ROW_BASE = 0 };
typedef struct { const void *id; uint32_t calls; uint64_t cyc, units, ccalls, pbytes; } row_t;   /* cyc: CPU cycles, units: pixel + algorithm units */
typedef struct { uint32_t cyc; uint64_t units, cc, pb; } snap_t;
static row_t *rows;                                 /* On the heap: static memory has no room for the rows. */
static int nrows;
static int16_t *hash;                          /* row + 1, 0 = free */
static int stack[MAXD];
static const void *stack_id[MAXD];
static int depth;
static snap_t mark;
static uint64_t frame_cyc, fr_lua_us, fr_frame_us, fr_present_us, fr_total_us;
static uint32_t updates, t_begin;
static uint32_t ovh_cyc;
/* Lua sampler: a count hook every 1000 instructions charges the time since the last sample (minus C time) to the current line. */
typedef struct { uint32_t src, ld, cl, n; uint64_t cyc; char name[12]; } samp_t;
enum { SAMPS = 1100 };
static samp_t *samp;                                /* Internal heap: the PSRAM beside the engine area has no room for the samples. */
static uint32_t last_cyc, samp_total, samp_lost;
static uint64_t c_total, c_last;

static IRAM_ATTR inline void take(snap_t *s) {
    s->cyc = esp_cpu_get_cycle_count();
    s->units = (uint64_t)tc_chip_acc.pixels + tc_algo_work;
    s->cc = tc_chip_acc.ccalls;
    s->pb = tc_chip_acc.present_bytes;
}

static IRAM_ATTR int find(const void *id) {
    uint32_t h = (uint32_t)(((uintptr_t)id >> 2) * 2654435761u) % HASH;
    for (;; h = (h + 1) % HASH) {
        if (!hash[h]) {
            if (nrows >= MAXROWS) return MAXROWS - 1;
            rows[nrows].id = id;
            hash[h] = (int16_t)(nrows + 1);
            return nrows++;
        }
        if (rows[hash[h] - 1].id == id) return hash[h] - 1;
    }
}

static IRAM_ATTR inline uint64_t delta(uint64_t cur, uint64_t was) { return cur >= was ? cur - was : cur; }   /* The counters restart at each update and draw. */

static IRAM_ATTR void charge(int row, const snap_t *a) {
    row_t *r = &rows[row];
    r->cyc += (uint32_t)(a->cyc - mark.cyc);
    if (row != ROW_BASE) c_total += (uint32_t)(a->cyc - mark.cyc);
    r->units += delta(a->units, mark.units);
    r->ccalls += delta(a->cc, mark.cc);
    r->pbytes += delta(a->pb, mark.pb);
}

void IRAM_ATTR t9_prof_enter(void *L, const void *id) {
    snap_t a;
    take(&a);
    if ((uintptr_t)id > 16) a.cc -= 1;                                      /* ldo.c counts the call into C before this hook runs. The cost of the call belongs to the called function, not to the caller. */
    charge(depth ? stack[depth - 1] : ROW_BASE, &a);
    mark = a;
    const int row = find(id);
    rows[row].calls++;
    if (depth < MAXD) { stack[depth] = row; stack_id[depth] = id; depth++; }
}

void IRAM_ATTR t9_prof_leave(const void *id) {
    snap_t a;
    take(&a);
    int i = depth - 1;
    while (i >= 0 && stack_id[i] != id) i--;
    if (i < 0) return;
    charge(stack[i], &a);
    depth = i;
    mark = a;
}

void t9_prof_frame_begin(void) {
    depth = 0;
    take(&mark);
    t_begin = mark.cyc;
    t9_prof_on = 1;
}

void t9_prof_frame_end(int ran) {
    snap_t a;
    take(&a);
    t9_prof_on = 0;
    charge(depth ? stack[depth - 1] : ROW_BASE, &a);
    depth = 0;
    if (ran <= 0) return;
    frame_cyc += (uint32_t)(a.cyc - t_begin);
    const tc_chip_cost c = tc_chip_frame_cost();
    fr_lua_us += c.lua_us; fr_frame_us += c.frame_us; fr_present_us += c.present_us; fr_total_us += c.total_us;
    updates += (uint32_t)ran;
}

void IRAM_ATTR t9_prof_lua_begin(void) { last_cyc = esp_cpu_get_cycle_count(); c_last = c_total; }

void t9_prof_sample(void *S, void *ar) {
    const uint32_t now = esp_cpu_get_cycle_count();
    const uint64_t dc = c_total - c_last;
    uint64_t dt = (uint32_t)(now - last_cyc);
    dt = dt > dc ? dt - dc : 0;
    lua_getinfo((lua_State *)S, "Sl", (lua_Debug *)ar);
    const lua_Debug *d = (const lua_Debug *)ar;
    uint32_t h = 2166136261u;
    for (const char *p = d->short_src; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    uint32_t i = (h ^ (uint32_t)d->linedefined * 40503u ^ (uint32_t)d->currentline * 2654435761u) % SAMPS;
    for (int k = 0; k < SAMPS; k++, i = (i + 1) % SAMPS) {
        samp_t *e = &samp[i];
        if (!e->n) { e->src = h; e->ld = (uint32_t)d->linedefined; e->cl = (uint32_t)d->currentline; snprintf(e->name, sizeof e->name, "%.11s", d->short_src); }
        else if (e->src != h || e->ld != (uint32_t)d->linedefined || e->cl != (uint32_t)d->currentline) continue;
        e->n++; e->cyc += dt; samp_total++;
        goto done;
    }
    samp_lost++;
done:
    c_last = c_total;
    last_cyc = esp_cpu_get_cycle_count();
}

int t9_prof_reset(void) {
    if (!samp && !(samp = heap_caps_malloc(SAMPS * sizeof *samp, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT))) return -1;
    memset(samp, 0, SAMPS * sizeof *samp);
    samp_total = samp_lost = 0;
    if (!rows) {
        rows = heap_caps_calloc(MAXROWS, sizeof *rows, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        hash = heap_caps_calloc(HASH, sizeof *hash, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!rows || !hash) { heap_caps_free(rows); heap_caps_free(hash); rows = NULL; hash = NULL; return -1; }
    }
    memset(rows, 0, MAXROWS * sizeof *rows);
    memset(hash, 0, HASH * sizeof *hash);
    nrows = 1;
    depth = 0; frame_cyc = 0; updates = 0;
    fr_lua_us = fr_frame_us = fr_present_us = fr_total_us = 0;
    t9_prof_on = 1;
    t9_prof_frame_begin();
    const uint32_t c0 = esp_cpu_get_cycle_count();
    for (int i = 0; i < 4000; i++) { t9_prof_enter(NULL, (const void *)5); t9_prof_leave((const void *)5); }
    ovh_cyc = (esp_cpu_get_cycle_count() - c0) / 4000;
    t9_prof_on = 0;
    memset(rows, 0, MAXROWS * sizeof *rows);
    memset(hash, 0, HASH * sizeof *hash);
    nrows = 1;
    depth = 0;
    return 0;
}


static int order[MAXROWS];
#define CPU_MHZ CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ
static int64_t real_t(const row_t *r) { return (int64_t)((r->cyc * 10) / CPU_MHZ);}

static int by_real(const void *a, const void *b) {
    const int64_t x = real_t(&rows[*(const int *)a]), y = real_t(&rows[*(const int *)b]);
    return (y > x) - (y < x);
}

static void put(char *b, size_t n, int64_t tenths) { snprintf(b, n, "%s%d.%d", tenths < 0 ? "-" : "", (int)(llabs(tenths) / 10), (int)(llabs(tenths) % 10)); }
static void ratio(char *b, size_t n, int64_t real, int64_t model) { if (model < 5) snprintf(b, n, "-"); else snprintf(b, n, "%d.%02d", (int)(real / model), (int)((real * 100 / model) % 100)); }

static int by_samp(const void *x, const void *y) { const uint64_t p = samp[*(const int *)x].cyc, q = samp[*(const int *)y].cyc; return (q > p) - (q < p); }

void t9_prof_report(void) {
    if (!updates) { printf("PROF no frame ran\n"); return; }
    const int64_t u = updates;
    const int64_t cn = tc_chip_coeff_ns(TC_CHIP_PIXEL), cc = tc_chip_coeff_ns(TC_CHIP_CCALL), cp = tc_chip_coeff_ns(TC_CHIP_PRESENT);
    const int64_t ovh = (int64_t)ovh_cyc * 100 / CPU_MHZ;                        /* Timer overhead per call, in hundredths of us. */
    const int64_t real_total = (int64_t)frame_cyc * 10 / CPU_MHZ / u, model_total = (int64_t)fr_total_us * 10 / u;
    char a[16], b[16], c[16], d[16], e[16];
    put(a, sizeof a, real_total); put(b, sizeof b, model_total); ratio(c, sizeof c, real_total, model_total);
    printf("PROF updates=%u real_us=%s model_us=%s ratio=%s timer_overhead_us_per_call=%u.%02u (taken off each family)\n", (unsigned)updates, a, b, c, (unsigned)(ovh / 100), (unsigned)(ovh % 100));
    int64_t sum_real = 0, sum_model = 0, ovh_total = 0;
    int n = 0;
    for (int i = 0; i < nrows; i++) order[n++] = i;
    qsort(order, (size_t)n, sizeof order[0], by_real);
    for (int k = 0; k < n; k++) {
        const row_t *r = &rows[order[k]];
        int64_t cyc = (int64_t)r->cyc;
        if (order[k] != ROW_BASE) { cyc -= (int64_t)r->calls * ovh_cyc; ovh_total += (int64_t)r->calls * ovh_cyc; }
        const int64_t real = cyc < 0 ? 0 : cyc * 10 / CPU_MHZ / u;
        int64_t model = (int64_t)(((uint64_t)r->units * (uint64_t)cn + r->ccalls * (uint64_t)cc + r->pbytes * (uint64_t)cp) / 100 / (uint64_t)u);   /* tenths of us */
        char label[24];
        if (order[k] == ROW_BASE) { snprintf(label, sizeof label, "(lua vm + engine glue)"); model += ((int64_t)fr_lua_us + (int64_t)fr_frame_us) * 10 / u; }
        else if (r->id == T9_PROF_ID_GC) snprintf(label, sizeof label, "(gc step)");
        else if (r->id == T9_PROF_ID_TOSTR) snprintf(label, sizeof label, "(number to text)");
        else if (r->id == T9_PROF_ID_FULLGC) snprintf(label, sizeof label, "(full gc)");
        else if (r->id == T9_PROF_ID_PRESENT) { snprintf(label, sizeof label, "(present)"); model = (int64_t)fr_present_us * 10 / u; }
        else snprintf(label, sizeof label, "fn@%p", r->id);                        /* prof.py resolves the address in t9.map */
        sum_real += real; sum_model += model;
        if (real >= 150 || model >= 150 || k < 12) {
            put(a, sizeof a, (int64_t)r->calls * 10 / u); put(b, sizeof b, real); put(c, sizeof c, model); ratio(d, sizeof d, real, model);
            printf("PROFROW %-24s calls=%s real_us=%s model_us=%s board/model=%s\n", label, a, b, c, d);
        }
    }
    const int64_t ovh_us = ovh_total * 10 / CPU_MHZ / u;
    put(a, sizeof a, ovh_us);
    printf("PROFROW %-24s real_us=%s model_us=0\n", "(timer overhead)", a);
    put(a, sizeof a, real_total - sum_real - ovh_us); put(b, sizeof b, model_total - sum_model); ratio(c, sizeof c, real_total - sum_real - ovh_us, model_total - sum_model);
    printf("PROFROW %-24s real_us=%s model_us=%s board/model=%s\n", "(not in a family)", a, b, c);
    (void)e;
    static int ord[SAMPS];
    int m = 0;
    for (int i = 0; i < SAMPS; i++) if (samp[i].n) ord[m++] = i;
    qsort(ord, (size_t)m, sizeof ord[0], by_samp);
    printf("LUASAMP hooks=%u lost=%u lines=%d (one hook = 1000 VM instructions; us = hook-to-hook time without C functions, per update)\n", (unsigned)samp_total, (unsigned)samp_lost, m);
    for (int k = 0; k < m && k < 400; k++) {
        const samp_t *e = &samp[ord[k]];
        printf("LUASAMP %s %u %u n=%u us=%u.%u\n", e->name, (unsigned)e->ld, (unsigned)e->cl, (unsigned)e->n, (unsigned)(e->cyc * 10 / CPU_MHZ / (uint64_t)u / 10), (unsigned)(e->cyc * 10 / CPU_MHZ / (uint64_t)u % 10));
    }
    printf("PROFEND\n");
}
