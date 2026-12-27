/* Serial test commands on the board's console, one per line. Replies start with the command in capitals and end with DONE. */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "esp_heap_caps.h"
#ifdef T9_FIXED_MEM
#include "t9mem.h"
#endif
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "store.h"
#include "cart.h"
#include "hib.h"
#include "run.h"
#include "keys.h"
#include "arena.h"
#include "cols.h"
#ifdef T9_FIXED_MEM
#define T9_HIBERNATES t9_hibernates()
#else
#define T9_HIBERNATES 0
#endif
#include "t9.h"
#include "audio.h"
#include "debug_shell.h"
#include "dbg_rx.h"
#include "pic.h"
#ifdef T9_PROF
#include "prof.h"
#endif

extern volatile int64_t t9_save_store_us, t9_save_done_us;
extern volatile uint32_t t9_save_used, t9_save_writes, t9_save_errors;
int tc_p8_soft_error_count(void);
extern struct { int64_t us; char what; } t9_ev[96];
extern volatile uint32_t t9_ev_n;
int t9_save_peek(const char *program_id, void *dst, uint32_t cap);
extern volatile int64_t t9_dbg_list_us;
extern volatile uint32_t t9_dbg_list_calls;
extern volatile int64_t t9_dbg_shell_us[8];
extern volatile uint32_t t9_dbg_shell_starts;
#ifdef T9_FIXED_MEM
extern volatile int t9_aot_running;
#else
static const int t9_aot_running = 0;
#endif

enum { MAXF = 600, SLOW_MAX = 16, TOP = 8 };
static struct { uint32_t per_us[MAXF], model_us[MAXF], gap_us[MAXF], sorted[MAXF], ops_n[MAXF], ccall_n[MAXF]; int32_t heap_delta[MAXF]; } *R;
#define per_us R->per_us
#define model_us R->model_us
#define gap_us R->gap_us
#define sorted R->sorted
#define ops_n R->ops_n
#define ccall_n R->ccall_n
#define heap_delta R->heap_delta
static struct { int64_t at_us; uint32_t us, frame; } slow[SLOW_MAX];
static uint32_t slow_count;

static volatile int dbg_script = 1;                      /* On by default, so that a run and its wake after a reboot press the same buttons. */
static uint32_t dbg_hibat;
volatile int t9_dbg_hold;

static int play_verbose;
static void cmd_play(int n) {
    const uint32_t base = t9_last_now, fps_now = (uint32_t)tc_fps();
    for (int i = 0; i < n; i++) {
        t9_last_now = base + (uint32_t)(((uint64_t)(i + 1) * 1000u) / fps_now);
        tc_set_buttons(debug_shell_buttons(tc_frame()));
        const int ran = tc_advance(t9_last_now);
        debug_shell_frame(esp_timer_get_time(), ran);
        if (play_verbose) printf("F %u %08x\n", (unsigned)tc_frame(), (unsigned)tc_crc32_update(0, tc_screen(), (uint32_t)tc_phys_bytes()));
    }
    printf("PLAY frame=%u picture_crc=%08x clock=%u\n", (unsigned)tc_frame(), (unsigned)tc_crc32_update(0, tc_screen(), (uint32_t)tc_phys_bytes()), (unsigned)t9_last_now);
}

static void cmd_tbench(int n) {
    if (!t9_dbg_hold) { printf("TBENCH needs hold first\n"); return; }
    if (n < 1 || n > MAXF) n = MAXF;
    const uint32_t step = (uint32_t)(1000 / tc_fps()) + 1;
    uint64_t sum = 0, msum = 0;
    int m = 0;
    for (int i = 0; i < n; i++) {
        t9_last_now += step;
        tc_set_buttons(0);
        const int64_t t0 = esp_timer_get_time();
        const int ran = tc_advance(t9_last_now);
        const int64_t t1 = esp_timer_get_time();
        if (ran != 1) continue;
        per_us[m] = (uint32_t)(t1 - t0);
        sum += per_us[m]; msum += tc_chip_frame_cost().total_us;
        m++;
    }
    if (!m) { printf("TBENCH no call ran one update\n"); return; }
    for (int i = 1; i < m; i++) { uint32_t v = per_us[i]; int j = i - 1; while (j >= 0 && per_us[j] > v) { per_us[j + 1] = per_us[j]; j--; } per_us[j + 1] = v; }
    printf("TBENCH n=%d mean_us=%u p50_us=%u min_us=%u max_us=%u model_us=%u\n", m, (unsigned)(sum / (uint64_t)m), (unsigned)per_us[m / 2], (unsigned)per_us[0], (unsigned)per_us[m - 1], (unsigned)(msum / (uint64_t)m));
}

static uint32_t press_mask;
static int64_t press_until;

uint32_t debug_shell_buttons(uint32_t f) {
    static const uint32_t dir[4] = { TC_BTN_RIGHT, TC_BTN_DOWN, TC_BTN_LEFT, TC_BTN_UP };
    const uint32_t pressed = esp_timer_get_time() < press_until ? press_mask : 0;
    if (!dbg_script) return pressed;
    const char *id = tc_program_id();
    if (f >= 300 && f < 310) return pressed | TC_BTN_START;
    if (id && !strncmp(id, "gameboy/", 8)) return pressed | (f >= 450 && f % 150 < 10 ? TC_BTN_A : 0);
    return pressed | (f % 12 < 2 ? dir[(f / 48) % 4] : 0) | (f % 20 >= 5 && f % 20 < 7 ? TC_BTN_A : 0);
}

static void report_error(void);

void debug_shell_frame(int64_t start_us, int ran) {
    report_error();
    if (dbg_hibat && tc_frame() >= dbg_hibat) { dbg_hibat = 0; tc_hibernate_request(); }
    static uint32_t last_printed;
    static const uint32_t at[] = { 700, 1000, 1500, 2000 };
    for (unsigned i = 0; i < sizeof at / sizeof at[0]; i++)
        if (tc_frame() >= at[i] && tc_frame() < at[i] + 2 && tc_frame() != last_printed) {
            last_printed = tc_frame();
            printf("CRCAT frame=%u picture_crc=%08x\n", (unsigned)tc_frame(), (unsigned)tc_crc32_update(0, tc_screen(), (uint32_t)tc_phys_bytes()));
        }
    const int64_t d = esp_timer_get_time() - start_us;
    if (ran > 0 && d > 100000 && slow_count < SLOW_MAX) { slow[slow_count].at_us = start_us; slow[slow_count].us = (uint32_t)d; slow[slow_count].frame = tc_frame(); slow_count++; }
}

static uint32_t script(uint32_t f) {
    static const uint32_t dir[4] = { TC_BTN_RIGHT, TC_BTN_DOWN, TC_BTN_LEFT, TC_BTN_UP };
    uint32_t m = f % 20 >= 5 && f % 20 < 7 ? TC_BTN_A : 0;
    if (f % 150 >= 100 && f % 150 < 102) m |= TC_BTN_START;
    if (f % 40 < 25) m |= dir[(f / 40) % 4];
    return m;
}

static int cmp(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return x < y ? -1 : x > y; }
static void stats(const uint32_t *a, int n, uint32_t *med, uint32_t *p95, uint32_t *max) {
    if (n < 1) { *med = *p95 = *max = 0; return; }
    memcpy(sorted, a, (size_t)n * sizeof a[0]);
    qsort(sorted, (size_t)n, sizeof sorted[0], cmp);
    *med = sorted[n / 2]; *p95 = sorted[(int)((n - 1) * 0.95)]; *max = sorted[n - 1];
}

static void mem(const char *tag) {
    printf("%s heap_free=%u heap_min=%u largest=%u psram_free=%u psram_min=%u\n", tag, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM));
#ifdef T9_FIXED_MEM
    size_t used, free_total, largest;
    t9mem_stats(&used, &free_total, &largest);
    printf("%s area_total=%u area_used=%u area_free=%u area_largest=%u\n", tag, (unsigned)t9mem_total(), (unsigned)used, (unsigned)free_total, (unsigned)largest);
#endif
}

static void list_cb(const char *key, int builtin, const uint8_t *h, uint32_t hl, uint32_t len) { (void)builtin; (void)h; (void)hl; printf("LS %s %u\n", key, (unsigned)len); }

static void cmd_run(const char *key) {
    uint8_t *f = tc_arena_file();
    const int32_t len = tc_store_read_loaded(key, f, tc_board_now()->file_max);
    if (len < 0) { printf("RUN %s notfound\n", key); return; }
    tc_set_buttons(0);
    tc_audio_reset();
    int64_t t0 = esp_timer_get_time();
    int r = !strcmp(key, "launcher") ? tc_run_shell(f, len) : tc_relaunch(key);
    printf("RUN %s r=%d err=%s launch_ms=%d prog=%s fps=%d aot=%d\n", key, r, tc_run_error() ? tc_run_error() : "-", (int)((esp_timer_get_time() - t0) / 1000), tc_program_id() ? tc_program_id() : "-", tc_fps(), t9_aot_running);
    mem("MEM");
}

static uint32_t presents;
void __real_tc_present(uint8_t *phys);
void __wrap_tc_present(uint8_t *phys) {
    presents++;
#ifdef T9_PROF
    T9_PROF_ENTER(NULL, T9_PROF_ID_PRESENT);
#endif
    __real_tc_present(phys);
#ifdef T9_PROF
    T9_PROF_LEAVE(T9_PROF_ID_PRESENT);
#endif
}

static void cmd_bench(int n, int mode) {
    char prog0[48];
    snprintf(prog0, sizeof prog0, "%s", tc_program_id() ? tc_program_id() : "-");
    if (n < 1 || n > MAXF) n = MAXF;
    static int16_t pcm[2205 + 64];
    int64_t t_start = esp_timer_get_time(), a_sum = 0, prev_start = 0;
    uint32_t a_max = 0, u0 = tc_pcm_underruns(), fr0 = tc_frame(), pr0 = presents;
    int updates = 0, calls = 0, multi = 0, late = 0, k = 0, kg = 0, pics = 0;
    const int scr_n = tc_phys_bytes();
    static uint8_t *shown;
    if (!shown) shown = heap_caps_malloc((size_t)scr_n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (shown) memset(shown, 0xA5, (size_t)scr_n);
    const int64_t cap = 35 * 1000000LL;
    while (updates < n && esp_timer_get_time() - t_start < cap && !tc_run_error()) {
        tc_set_buttons(script((uint32_t)updates));
        const uint32_t heap0 = tc_lua_heap_used();
        int64_t t0 = esp_timer_get_time();
        int ran = tc_advance((uint32_t)(t0 / 1000));
        int64_t t1 = esp_timer_get_time();
        if (ran > 0) {
            if (shown && memcmp(shown, tc_screen(), (size_t)scr_n)) { pics++; memcpy(shown, tc_screen(), (size_t)scr_n); }
            int64_t a0 = esp_timer_get_time();
            for (int i = 0; i < ran && !T9_HAS_AUDIO; i++) tc_audio_render(pcm, (int)(TC_SAMPLE_RATE / (uint32_t)tc_fps()));
            uint32_t at = (uint32_t)(esp_timer_get_time() - a0);
            a_sum += at; if (at > a_max) a_max = at;
            if (k < MAXF) {
                per_us[k] = (uint32_t)((t1 - t0) / ran); model_us[k] = tc_chip_frame_cost().total_us;
                heap_delta[k] = (int32_t)tc_lua_heap_used() - (int32_t)heap0;
                const tc_chip_work w = tc_chip_frame_counts();
                ops_n[k] = w.lua_ops + w.wasm_ops; ccall_n[k] = w.ccalls;
                if (prev_start && kg < MAXF) gap_us[kg++] = (uint32_t)(t0 - prev_start);
                k++;
            }
            prev_start = t0;
            if (ran > 1) multi++;
            if ((t1 - t0) / ran > 1000000 / tc_fps()) late++;
            updates += ran; calls++;
        }
        if (mode == 1) vTaskDelay(1);
        else if (mode == 2) vTaskDelay(pdMS_TO_TICKS(10));
        else taskYIELD();
    }
    int64_t wall = esp_timer_get_time() - t_start;
    uint32_t over = tc_pcm_underruns() - u0;
    uint32_t rm, rp, rx, mm, mp, mx, gm, gp, gx;
    stats(per_us, k, &rm, &rp, &rx);
    stats(model_us, k, &mm, &mp, &mx);
    stats(gap_us, kg, &gm, &gp, &gx);
    const uint32_t period = 1000000u / (uint32_t)tc_fps();
    uint32_t dev_med = 0, dev_max = 0;
    for (int i = 0; i < kg; i++) { uint32_t d = gap_us[i] > period ? gap_us[i] - period : period - gap_us[i]; if (d > dev_max) dev_max = d; }
    for (int i = 0; i < kg; i++) sorted[i] = gap_us[i] > period ? gap_us[i] - period : period - gap_us[i];
    if (kg) { qsort(sorted, (size_t)kg, sizeof sorted[0], cmp); dev_med = sorted[kg / 2]; }
    printf("BENCH mode=%d fps=%d updates=%d calls=%d pics=%d draws=%u wall_ms=%d ups=%.2f real_us med=%" PRIu32 " p95=%" PRIu32 " max=%" PRIu32 " model_us med=%" PRIu32 " p95=%" PRIu32 " max=%" PRIu32 " late=%d multi=%d audio_us avg=%u max=%" PRIu32 " underruns=%" PRIu32 " err=%s lua_heap=%u frame=%d prog_start=%s prog_end=%s\n",
           mode, tc_fps(), updates, calls, pics, (unsigned)(presents - pr0), (int)(wall / 1000), wall ? updates * 1e6 / (double)wall : 0.0, rm, rp, rx, mm, mp, mx, late, multi,
           updates ? (unsigned)(a_sum / updates) : 0, a_max, over, tc_run_error() ? tc_run_error() : "-", (unsigned)tc_lua_heap_used(), (int)(tc_frame() - fr0), prog0, tc_program_id() ? tc_program_id() : "-");
    printf("SPACING period_us=%u gap_us med=%" PRIu32 " p95=%" PRIu32 " max=%" PRIu32 " deviation_us med=%" PRIu32 " max=%" PRIu32 "\n", (unsigned)period, gm, gp, gx, dev_med, dev_max);
    for (int t = 0; t < TOP && k > 0; t++) {
        int best = -1;
        for (int i = 0; i < k; i++) if (per_us[i] != UINT32_MAX && (best < 0 || per_us[i] > per_us[best])) best = i;
        if (best < 0 || per_us[best] < rm * 2 + 2000) break;
        printf("HITCH update=%d us=%" PRIu32 " model_us=%" PRIu32 " lua_heap_delta=%d ops=%" PRIu32 " ccalls=%" PRIu32 "\n", best, per_us[best], model_us[best], (int)heap_delta[best], ops_n[best], ccall_n[best]);
        per_us[best] = UINT32_MAX;
    }
    mem("MEM");
}

enum { KEYS_MAX = 12288, SHELL_LINE_MAX = 4096, SHELL_LINE_SMALL = 256 };
static char *keys_text;
static void keys_set(const char *text, int append) {
    char err[200];
    uint32_t probe[1];
    const size_t have = append ? strlen(keys_text) : 0, add = strlen(text);
    const int sep = have && keys_text[have - 1] != ';' && text[0] != ';';
    if (have + sep + add >= KEYS_MAX) { printf("KEYS error: script longer than %u bytes\n", (unsigned)KEYS_MAX - 1); return; }
    char *whole = heap_caps_malloc(have + sep + add + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!whole) { printf("KEYS error: no memory\n"); return; }
    memcpy(whole, keys_text, have);
    if (sep) whole[have] = ';';
    memcpy(whole + have + sep, text, add + 1);
    probe[0] = 0;
    if (input_parse(whole, probe, 1, err, sizeof err)) printf("KEYS error: %s\n", err);
    else { memcpy(keys_text, whole, have + sep + add + 1); printf("KEYS ok bytes=%u\n", (unsigned)(have + sep + add)); }
    heap_caps_free(whole);
}
static void cmd_keys(const char *text, int append) {
    if (!keys_text) { printf("KEYS error: no memory\n"); return; }
    if (!strcmp(text, "off")) { keys_text[0] = 0; printf("KEYS off\n"); return; }
    keys_set(text, append);
}

static uint32_t hist_buttons(const uint32_t *masks, int n, uint32_t u, int no_start) {
    if (!masks) return script(u) & (no_start ? ~(uint32_t)TC_BTN_START : ~0u);
    return u < (uint32_t)n ? masks[u] & ~(uint32_t)COVERED : 0;
}

#ifdef T9_PROF
static int hist_prof;
#else
#define hist_prof 0
#define t9_prof_frame_begin() ((void)0)
#define t9_prof_frame_end(r) ((void)(r))
#endif
static void cmd_hist(int n, int no_start, int held) {
    enum { BINS = 200 };
    static uint16_t bin[BINS + 1];
    memset(bin, 0, sizeof bin);
    if (n < 10 || n > 60000) n = 3000;
    static int16_t pcm[2205 + 64];
    const int64_t t_start = esp_timer_get_time();
    int64_t prev = 0, busy = 0, idle_us = 0;
    uint32_t steps = 0, u = 0, over16 = 0, over33 = 0, gmax = 0, gover = 0, cmax = 0;
    uint64_t csum = 0, msum = 0;
    uint32_t mcalls = 0;
    int k = 0;
    const uint32_t clock0 = (uint32_t)(t_start / 1000) + 1, fps_now = (uint32_t)tc_fps();
    uint32_t calls = 0;
    const uint32_t period = 1000000u / (uint32_t)tc_fps();
    const uint32_t saves0 = t9_save_writes;
    uint32_t *masks = NULL;
    if (keys_text && keys_text[0]) {
        char err[200];
        masks = heap_caps_calloc((size_t)n, sizeof *masks, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!masks) { printf("HIST error: no memory for the key script (%d frames)\n", n); return; }
        if (input_parse(keys_text, masks, n, err, sizeof err)) { printf("HIST error: %s\n", err); heap_caps_free(masks); return; }
    }
    char prog0[48];
    snprintf(prog0, sizeof prog0, "%s", tc_program_id() ? tc_program_id() : "-");
    while (u < (uint32_t)n && esp_timer_get_time() - t_start < 600 * 1000000LL && !tc_run_error() && !tc_kbd_active() && tc_program_id() && !strcmp(prog0, tc_program_id())) {   /* The keys command cannot drive the system keyboard, so stop when the keyboard opens. */
        tc_set_buttons(hist_buttons(masks, n, u, no_start));
        const int64_t t0 = esp_timer_get_time();
        if (hist_prof) t9_prof_frame_begin();
        const int ran = tc_advance(held ? clock0 + (++calls * 1000u) / fps_now : (uint32_t)(t0 / 1000));
        if (hist_prof) t9_prof_frame_end(ran);
        const int64_t t1 = esp_timer_get_time();
        if (ran > 0) {
            for (int i = 0; i < ran && !T9_HAS_AUDIO; i++) tc_audio_render(pcm, (int)(TC_SAMPLE_RATE / (uint32_t)tc_fps()));
            u += (uint32_t)ran;
            const uint32_t c = (uint32_t)(t1 - t0);
            k++;
            csum += c; if (ran == 1) { msum += tc_chip_frame_cost().total_us; mcalls++; }
            if (c > cmax) cmax = c;
            if (c > 16667) over16++;
            if (c > 33333) over33++;
            bin[c / 500 < BINS ? c / 500 : BINS]++;
            if (prev) { const uint32_t g = (uint32_t)(t0 - prev); if (g > gmax) gmax = g; if (g > period + period / 2) gover++; }
            prev = t0;
            busy += esp_timer_get_time() - t0;
        }
        const int64_t i0 = esp_timer_get_time();
        if (!held) steps += tc_idle();
        idle_us += esp_timer_get_time() - i0;
        vTaskDelay(1);
    }
    const int64_t wall = esp_timer_get_time() - t_start;
    uint32_t p50 = 0, p99 = 0, p999 = 0, acc = 0;
    for (int i = 0; i <= BINS; i++) {
        acc += bin[i];
        if (!p50 && acc * 2 >= (uint32_t)k) p50 = (uint32_t)(i + 1) * 500;
        if (!p99 && acc * 100 >= (uint32_t)k * 99) p99 = (uint32_t)(i + 1) * 500;
        if (!p999 && acc * 1000 >= (uint32_t)k * 999) p999 = (uint32_t)(i + 1) * 500;
    }
    printf("HIST prog=%s%s fps=%d frames=%d wall_ms=%d call_us mean=%u p50<=%u p99<=%u p999<=%u max=%u over16.7=%u over33.3=%u gap_us max=%u over1.5p=%u busy_pct=%.1f idle_pct=%.1f idle_steps=%u lua_heap=%u peak=%u err=%s over33.3_pct=%.1f keys=%d frame_errors=%d saves=%u updates=%u per_update_us=%u held=%d model_per_update_us=%u\n",
           prog0, tc_kbd_active() ? "(KEYBOARD)" : tc_program_id() && !strcmp(prog0, tc_program_id()) ? "" : "(LEFT)", tc_fps(), k, (int)(wall / 1000), k ? (unsigned)(csum / (uint64_t)k) : 0, (unsigned)p50, (unsigned)p99, (unsigned)p999, (unsigned)cmax,
           (unsigned)over16, (unsigned)over33, (unsigned)gmax, (unsigned)gover, 100.0 * (double)busy / (double)wall, 100.0 * (double)idle_us / (double)wall, (unsigned)steps, (unsigned)tc_lua_heap_used(), (unsigned)tc_lua_heap_peak(), tc_run_error() ? tc_run_error() : "-", k ? 100.0 * over33 / k : 0.0, masks != NULL, tc_p8_soft_error_count(), (unsigned)(t9_save_writes - saves0),
           (unsigned)u, u ? (unsigned)(csum / u) : 0, held, mcalls ? (unsigned)(msum / mcalls) : 0);
    heap_caps_free(masks);
}

#ifdef T9_PROF
#include "algo.h"
#include "algo_cost.h"
static void cmd_bulkbench(void) {
    for (int w = 0; w < 2; w++) {
        const uint32_t caps = (w ? MALLOC_CAP_SPIRAM : MALLOC_CAP_INTERNAL) | MALLOC_CAP_8BIT;
        float *a = heap_caps_malloc(1024, caps), *b = heap_caps_malloc(1024, caps);
        if (!a || !b) { printf("BULKBENCH no memory\n"); heap_caps_free(a); heap_caps_free(b); return; }
        for (int i = 0; i < 256; i++) { a[i] = (float)i; b[i] = 1.0f / (float)(i + 1); }
        tc_span sa = {{(uint8_t *)a, 256, TC_AK_F32}, 0, 256, 1}, sb = {{(uint8_t *)b, 256, TC_AK_F32}, 0, 256, 1};
        const int64_t t0 = esp_timer_get_time();
        for (int i = 0; i < 2000; i++) tc_bulk_add(sa, sb, 0.5f);
        const int64_t t1 = esp_timer_get_time();
        for (int i = 0; i < 2000; i++) tc_bulk_mul(sa, NULL, 0.999f);
        const int64_t t2 = esp_timer_get_time();
        for (int i = 0; i < 2000; i++) tc_bulk_clamp(sa, -5.0f, 5.0f);
        const int64_t t3 = esp_timer_get_time();
        tc_algo_work = 0;
        for (int r = 0; r < 2000; r++) for (int i = 0; i < 256; i++) a[i] *= 0.999f;
        const int64_t t4 = esp_timer_get_time();
        printf("BULKBENCH %s add_us=%.2f mul_us=%.2f clamp_us=%.2f plain_mul_us=%.2f (per call of 256)\n", w ? "psram" : "internal", (double)(t1 - t0) / 2000, (double)(t2 - t1) / 2000, (double)(t3 - t2) / 2000, (double)(t4 - t3) / 2000);
        heap_caps_free(a); heap_caps_free(b);
    }
}

static void cmd_prof(int n, int no_start) {
    if (t9_prof_reset()) { printf("PROF error: no memory for the timers\n"); return; }
    hist_prof = 1;
    cmd_hist(n, no_start, 1);
    hist_prof = 0;
    t9_prof_report();
}
#endif

#ifndef T9_PROF
static int cmp_i64(const void *a, const void *b) { const int64_t x = *(const int64_t *)a, y = *(const int64_t *)b; return (x > y) - (x < y); }
#endif

#if T9_HAS_AUDIO
static void cmd_audio(int reset) {
    if (reset) t9_audio_stats_reset();
    t9_audio_stats s;
    t9_audio_stats_get(&s);
    printf("AUDIO rate=%u frames=%u desc=%u dma_latency_us=%u chunks=%u underruns=%u render_us_avg=%u render_us_max=%u lock_wait_us_max=%u amp=%u amp_switches=%u mic=%u mic_samples=%u mic_overruns=%u task_stack_free=%u pcm_underruns=%u\n",
           (unsigned)s.rate, (unsigned)s.frames, (unsigned)s.desc, (unsigned)s.latency_us, (unsigned)s.chunks, (unsigned)s.underruns, (unsigned)s.render_avg_us, (unsigned)s.render_max_us, (unsigned)s.lock_max_us,
           (unsigned)s.amp_on, (unsigned)s.amp_switches, (unsigned)s.mic_on, (unsigned)s.mic_samples, (unsigned)s.mic_overruns, (unsigned)s.stack_free, (unsigned)tc_pcm_underruns());
    uint32_t n = 0, seen = 0;
    for (int i = 0; i < T9_AUDIO_HIST; i++) n += s.render_hist[i];
    const uint32_t want[3] = { n / 2, n - n / 100, n - n / 1000 };
    int at[3] = { 0, 0, 0 };
    for (int i = 0, k = 0; i < T9_AUDIO_HIST && k < 3; i++) for (seen += s.render_hist[i]; k < 3 && n && seen >= want[k]; k++) at[k] = i;
    printf("AUDIO_HIST bin_us=100 buffers=%u p50_us=%d p99_us=%d p999_us=%d bins=", (unsigned)n, (at[0] + 1) * 100, (at[1] + 1) * 100, (at[2] + 1) * 100);
    for (int i = 0, first = 1; i < T9_AUDIO_HIST; i++) if (s.render_hist[i]) { printf("%s%d:%u", first ? "" : ",", i, (unsigned)s.render_hist[i]); first = 0; }
    printf("\n");
}
#endif

#ifndef T9_PROF                                 /* the T9_PROF image omits the save tests to fit its code size limit */
static void cmd_savetest(int at) {
    static uint8_t *img;
    const int size = tc_save_size();
    if (!img) img = heap_caps_malloc((size_t)size, MALLOC_CAP_8BIT);
    int64_t base_gaps[40], prev = 0;
    for (int i = 0; i < 41; i++) {
        tc_set_buttons(0);
        const int64_t c0 = esp_timer_get_time();
        tc_advance((uint32_t)(c0 / 1000));
        if (i) base_gaps[i - 1] = c0 - prev;
        prev = c0;
        vTaskDelay(1);
    }
    qsort(base_gaps, 40, sizeof base_gaps[0], cmp_i64);
    const int64_t base = base_gaps[20];
    uint32_t v = 0;
    tc_save_get(0, &v, 4);
    v += 1;
    t9_save_store_us = t9_save_done_us = 0;
    t9_ev_n = 0;
    const int64_t t0 = esp_timer_get_time();
    if (at != -2) tc_save_put(0, &v, 4);
    if (at > 0) tc_save_put(at, &v, 4);
    int calls = 0, slow_updates = 0, over5 = 0;
    int64_t worst = 0, worst_gap = 0;
    prev = 0;
    int big_at[8], big_us[8], nbig = 0;
    int64_t t_done = 0;                                          /* Also wait for the writer to erase the old copies, which happens later (slots.h). */
    while (esp_timer_get_time() - t0 < 9500000 && !(t_done && esp_timer_get_time() - t_done > 1500000) && !(at == -2 && esp_timer_get_time() - t0 > 1500000)) {
        if (!t_done && t9_save_done_us > t0) t_done = esp_timer_get_time();
        tc_set_buttons(0);
        int64_t c0 = esp_timer_get_time();
        if (prev) { if (c0 - prev > worst_gap) worst_gap = c0 - prev; if (c0 - prev > base + 5000) over5++; if (c0 - prev > base + 2500 && nbig < 8) { big_at[nbig] = (int)((c0 - t0) / 1000); big_us[nbig++] = (int)(c0 - prev); } }
        prev = c0;
        int ran = tc_advance((uint32_t)(c0 / 1000));
        if (ran > 0) { int64_t d = (esp_timer_get_time() - c0) / ran; calls++; if (d > worst) worst = d; if (d > 1000000 / tc_fps()) slow_updates++; }
        vTaskDelay(1);
    }
    for (int i = 0; i < nbig; i++) printf("GAP at_ms=%d gap_us=%d\n", big_at[i], big_us[i]);
    for (uint32_t i = 0; i < t9_ev_n && i < 96; i++) printf("EV at_ms=%d %c\n", (int)((t9_ev[i].us - t0) / 1000), t9_ev[i].what);
    const int64_t done = t9_save_done_us;
    int ok = 0;
    if (done > t0 && img) {
        memset(img, 0, (size_t)size);
        const int n = t9_save_peek(tc_program_id(), img, (uint32_t)size);
        uint32_t w = 0, w_end = 0;
        memcpy(&w, img, 4);
        memcpy(&w_end, img + (at > 0 ? at : 0), 4);
        ok = n >= 1 && w == v && w_end == v;
    }
    printf("SAVETEST prog=%s at=%d value=%u on_flash=%d put_to_queue_ms=%d put_to_flash_ms=%d write_ms=%d used_bytes=%u update_calls=%d slow_updates=%d worst_update_us=%d base_gap_us=%d worst_gap_us=%d stall_us=%d gaps_over_5ms=%d\n", tc_program_id() ? tc_program_id() : "-", at, (unsigned)v, ok,
           t9_save_store_us ? (int)((t9_save_store_us - t0) / 1000) : -1, done > t0 ? (int)((done - t0) / 1000) : -1, done > t0 && t9_save_store_us ? (int)((done - t9_save_store_us) / 1000) : -1, (unsigned)t9_save_used, calls, slow_updates, (int)worst,
           (int)base, (int)worst_gap, (int)(worst_gap - base), over5);
}

/* Save layout: u32 c, u32 ~c, u32 L, L bytes of (i*7+13)&255, then zeros. Each 4096-byte block starts with c. torn counts blocks without c. */
static void cmd_savecheck(void) {
    const int size = tc_save_size();
    uint8_t *img = heap_caps_calloc(1, (size_t)size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!img) { printf("SAVECHECK no memory\n"); return; }
    uint32_t cache = 0;
    tc_save_get(0, &cache, 4);
    const int n = tc_program_id() ? t9_save_peek(tc_program_id(), img, (uint32_t)size) : -1;
    uint32_t c = 0, nc = 0, len = 0, bad = 0, torn = 0;
    int ok = n >= 12;
    if (ok) { memcpy(&c, img, 4); memcpy(&nc, img + 4, 4); memcpy(&len, img + 8, 4); ok = nc == ~c && len + 12 <= (uint32_t)size && (uint32_t)n <= len + 12; }
    if (ok) {
        for (uint32_t i = 0; i < len; i++) {
            if (i % 4096 < 4) { uint32_t w; memcpy(&w, img + 12 + i - i % 4096, 4); if (i % 4096 == 0 && w != c) torn++; continue; }
            if (img[12 + i] != (uint8_t)(i * 7 + 13)) bad++;
        }
        for (uint32_t i = 12 + len; i < (uint32_t)size; i++) if (img[i]) bad++;
    }
    printf("SAVECHECK head");
    for (int i = 0; i < 32 && i < size; i++) printf(" %02x", img[i]);
    printf("\n");
    printf("SAVECHECK prog=%s ok=%d stored_bytes=%d counter=%u length=%u bad=%u torn=%u cache_counter=%u writes=%u errors=%u\n", tc_program_id() ? tc_program_id() : "-", ok && !bad && !torn, n, (unsigned)c, (unsigned)len, (unsigned)bad,
           (unsigned)torn, (unsigned)cache, (unsigned)t9_save_writes, (unsigned)t9_save_errors);
    heap_caps_free(img);
}

static void cmd_storecost(void) {
    const int size = tc_save_size();
    uint8_t *img = heap_caps_calloc(1, (size_t)size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!img) { printf("STORECOST no memory\n"); return; }
    tc_save_get(0, img, size);
    for (int k = 0; k < 3; k++) {
        const int used = k == 0 ? 1024 : k == 1 ? 16384 : size;
        memset(img + 1024, 0, (size_t)size - 1024);
        img[used - 1] = 1;
        const int64_t t0 = esp_timer_get_time();
        tc_host_save_store(img, size);
        printf("STORECOST used=%d us=%d\n", used, (int)(esp_timer_get_time() - t0));
        vTaskDelay(100);
    }
    heap_caps_free(img);
}

static void cmd_saveclear(void) {
    const int size = tc_save_size();
    static const uint8_t z[1024];
    t9_save_done_us = 0;
    const int64_t t0 = esp_timer_get_time();
    for (int at = 0; at < size; at += (int)sizeof z) tc_save_put(at, z, size - at < (int)sizeof z ? size - at : (int)sizeof z);
    while (esp_timer_get_time() - t0 < 8000000 && !(t9_save_done_us > t0)) { tc_set_buttons(0); tc_advance((uint32_t)(esp_timer_get_time() / 1000)); vTaskDelay(1); }
    printf("SAVECLEAR prog=%s on_flash=%d\n", tc_program_id() ? tc_program_id() : "-", t9_save_done_us > t0);
}
#endif

static void cmd_scan(void) {
    const uint32_t c0 = t9_dbg_list_calls;
    const int64_t l0 = t9_dbg_list_us, t0 = esp_timer_get_time();
    int n = tc_store_scan();
    printf("SCAN entries=%d scan_us=%d list_calls=%u list_us=%d\n", n, (int)(esp_timer_get_time() - t0), (unsigned)(t9_dbg_list_calls - c0), (int)(t9_dbg_list_us - l0));
    printf("SCAN since_start list_calls=%u list_us=%d\n", (unsigned)t9_dbg_list_calls, (int)t9_dbg_list_us);
}

static uint32_t crc_bytes;
static void crc_cb(const char *key, int builtin, const uint8_t *file, uint32_t hl, uint32_t len) { (void)key; (void)builtin; (void)hl; t9_crc32(0, file, len); crc_bytes += len; }
static void cmd_crc(void) {
    crc_bytes = 0;
    const int64_t t0 = esp_timer_get_time();
    tc_host_store_list(crc_cb);
    printf("CRC bytes=%u us=%d\n", (unsigned)crc_bytes, (int)(esp_timer_get_time() - t0));
}

static void cmd_gc(void) {
    const uint32_t before = tc_lua_heap_used();
    const int64_t t0 = esp_timer_get_time();
    tc_lua_collect();
    printf("GC full_collect_us=%d heap_before=%u heap_after=%u\n", (int)(esp_timer_get_time() - t0), (unsigned)before, (unsigned)tc_lua_heap_used());
}

static void cmd_slow(void) {
    for (uint32_t i = 0; i < slow_count; i++) printf("SLOW at_ms=%d us=%u frame=%u\n", (int)(slow[i].at_us / 1000), (unsigned)slow[i].us, (unsigned)slow[i].frame);
    const uint32_t n = t9_dbg_shell_starts;
    for (uint32_t i = 0; i < n && i < 8; i++) printf("SHELL start_ms=%d\n", (int)(t9_dbg_shell_us[i] / 1000));
    printf("SLOW now_ms=%d count=%u shell_starts=%u\n", (int)(esp_timer_get_time() / 1000), (unsigned)slow_count, (unsigned)n);
}

static void shot_line(int i, const uint8_t *p, int n) {
    static const char tab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char out[65];
    int o = 0;
    for (int k = 0; k < n; k += 3) {
        const uint32_t v = (uint32_t)p[k] << 16 | (k + 1 < n ? (uint32_t)p[k + 1] << 8 : 0) | (k + 2 < n ? p[k + 2] : 0);
        out[o++] = tab[v >> 18]; out[o++] = tab[v >> 12 & 63];
        out[o++] = k + 1 < n ? tab[v >> 6 & 63] : '='; out[o++] = k + 2 < n ? tab[v & 63] : '=';
    }
    out[o] = 0;
    printf("SHOTL %04d %s\n", i, out);
}

static void cmd_shot(void) {
    enum { LINE = 48 };
    const uint8_t *s = tc_screen();
    const int bytes = tc_phys_bytes(), lines = (bytes + LINE - 1) / LINE;
    const uint32_t crc = tc_crc32_update(0, s, (uint32_t)bytes);
    printf("SHOT w=%d h=%d stride=%d bytes=%d inverted=%d crc32=%08x lines=%d\n", tc_phys_w(), tc_phys_h(), tc_phys_stride(), bytes, tc_output_inverted(), (unsigned)crc, lines);
    for (int i = 0; i < lines; i++) shot_line(i, s + i * LINE, bytes - i * LINE < LINE ? bytes - i * LINE : LINE);
    printf("SHOTEND crc32=%08x bytes=%d\n", (unsigned)crc, bytes);
}

static int error_reported;
static void report_error(void) {
    const char *e = tc_run_error();
    if (!e) { error_reported = 0; return; }
    if (error_reported) return;
    error_reported = 1;
    const char *d = tc_lua_error_detail();
    for (const char *p = d ? d : e; *p;) {
        const char *nl = strchr(p, '\n');
        const int len = nl ? (int)(nl - p) : (int)strlen(p);
        printf("T9ERR prog=%s frame=%u | %.*s\n", tc_program_id() ? tc_program_id() : "-", (unsigned)tc_frame(), len, p);
        p += len + (nl ? 1 : 0);
    }
}

static void cmd_buttons(int seconds) {
    static const struct { uint32_t b; const char *n; } names[] = {
        { TC_BTN_UP, "up" }, { TC_BTN_DOWN, "down" }, { TC_BTN_LEFT, "left" }, { TC_BTN_RIGHT, "right" }, { TC_BTN_A, "a" }, { TC_BTN_B, "b" },
        { TC_BTN_X, "x" }, { TC_BTN_Y, "y" }, { TC_BTN_START, "start" }, { TC_BTN_SELECT, "select" }, { TC_BTN_MENU, "menu" } };
    if (seconds < 1 || seconds > 120) seconds = 120;
    const int64_t t0 = esp_timer_get_time();
    uint32_t last = ~0u;
    printf("BUTTONS for %d s\n", seconds);
    while (esp_timer_get_time() - t0 < (int64_t)seconds * 1000000) {
        const uint32_t m = t9_buttons_mask();
        if (m != last) {
            printf("BUTTONS t=%u down=", (unsigned)((esp_timer_get_time() - t0) / 1000));
            int any = 0;
            for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) if (m & names[i].b) { printf("%s%s", any ? "+" : "", names[i].n); any = 1; }
            printf("%s\n", any ? "" : "none");
            last = m;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void handle(char *line) {
    char key[64];
    int n = 0, mode = 0, m = 0;
    uintptr_t addr = 0;
    unsigned from = 0, cnt = 0;
    if (!strcmp(line, "ls")) { tc_host_store_list(list_cb); printf("LSEND\n"); }
    else if (!strncmp(line, "run ", 4) && line[4] && strlen(line + 4) <= TC_STORE_KEY_MAX) { error_reported = 0; cmd_run(line + 4); }
    else if (!strncmp(line, "keys ", 5)) cmd_keys(line + 5, 0);
    else if (!strncmp(line, "keys+ ", 6)) cmd_keys(line + 6, 1);
    else if (!strcmp(line, "rxstat")) printf("RXSTAT fifo_overflows=%u ring_dropped=%u\n", (unsigned)t9_dbg_rx_overflows(), (unsigned)t9_dbg_rx_dropped());
    else if (!strcmp(line, "shot")) cmd_shot();
    else if (sscanf(line, "bench %d %d", &n, &mode) >= 1) cmd_bench(n, mode);
    else if (sscanf(line, "hist %d %d %d", &n, &mode, &m) >= 1) cmd_hist(n, mode, m);
#ifdef T9_PROF
    else if (sscanf(line, "prof %d %d", &n, &mode) >= 1) cmd_prof(n, mode);
    else if (!strcmp(line, "bulkbench")) cmd_bulkbench();
#endif
    else if (sscanf(line, "tbench %d", &n) == 1) cmd_tbench(n);
#ifndef T9_PROF
    else if (!strcmp(line, "savetest")) cmd_savetest(-1);
    else if (sscanf(line, "savetest %d", &n) == 1) cmd_savetest(n);
    else if (!strcmp(line, "saveget")) { uint32_t v = 0; tc_save_get(0, &v, 4); printf("SAVEGET prog=%s value=%u\n", tc_program_id() ? tc_program_id() : "-", (unsigned)v); }
    else if (!strcmp(line, "saveclear")) cmd_saveclear();
    else if (!strcmp(line, "savecheck")) cmd_savecheck();
    else if (!strcmp(line, "storecost")) cmd_storecost();
#endif
    else if (!strcmp(line, "scan")) cmd_scan();
    else if (!strcmp(line, "crc")) cmd_crc();
    else if (!strcmp(line, "gc")) cmd_gc();
    else if (!strcmp(line, "slow")) cmd_slow();
#if T9_HAS_AUDIO
    else if (!strcmp(line, "audio")) cmd_audio(0);
    else if (!strcmp(line, "audio reset")) cmd_audio(1);
#endif
    else if (!strcmp(line, "mem")) mem("MEM");
    else if (!strcmp(line, "stack")) printf("STACK engine_task_high_water_mark_bytes=%u column_worker_high_water_mark_bytes=%u\n", (unsigned)uxTaskGetStackHighWaterMark(NULL), (unsigned)t9_par_stack_free());
    else if (sscanf(line, "par %d", &n) == 1) { tc_par_set_max(n); printf("PAR parts=%d\n", tc_par_parts()); }
    else if (!strcmp(line, "ping")) printf("PONG\n");
    else if (sscanf(line, "buttons %d", &n) == 1) cmd_buttons(n);
    else if (sscanf(line, "press %63s %d", key, &n) == 2) { char err[80]; uint32_t m0 = 0; if (input_buttons(key, &m0, err, sizeof err)) printf("PRESS error: %s\n", err); else { press_mask = m0; press_until = esp_timer_get_time() + (int64_t)n * 1000; printf("PRESS mask=%x ms=%d\n", (unsigned)m0, n); } }
    else if (!strcmp(line, "batt")) printf("BATT mv=%d charging=%d percent=%d low=%d\n", tc_host_battery_mv(), tc_battery_charging(), tc_battery_percent(), tc_battery_low());
    else if (sscanf(line, "hibat %d", &n) == 1) dbg_hibat = (uint32_t)n;
    else if (sscanf(line, "play %d", &n) == 1) { play_verbose = 0; cmd_play(n); }
    else if (sscanf(line, "playv %d", &n) == 1) { play_verbose = 1; cmd_play(n); }
    else if (sscanf(line, "clock %d", &n) == 1) t9_last_now = (uint32_t)n;
    else if (!strcmp(line, "hold")) t9_dbg_hold = 1;
#ifdef T9_FIXED_MEM
    else if (!strcmp(line, "go")) { t9_clock_offset_ms = t9_last_now - (uint32_t)(esp_timer_get_time() / 1000); t9_dbg_hold = 0; }
#else
    else if (!strcmp(line, "go")) t9_dbg_hold = 0;
#endif
    else if (sscanf(line, "peek %x %d", (unsigned *)&addr, &n) == 2) { printf("PEEK %08x", (unsigned)addr); for (int i = 0; i < n; i++) printf(" %02x", ((const uint8_t *)addr)[i]); printf("\n"); }
#ifdef T9_FIXED_MEM
    else if (!strcmp(line, "memcrc")) { void t9_hib_memcrc(void); t9_hib_memcrc(); }
    else if (sscanf(line, "blkcrc %d %d %x %x", &n, &m, &from, &cnt) >= 2) { void t9_hib_blkcrc(int, unsigned, unsigned, unsigned); t9_hib_blkcrc(n, (unsigned)m, from, cnt); }
    else if (!strcmp(line, "hibsize")) printf("HIBSIZE %u\n", (unsigned)t9_hibernate_snapshot_bytes());
    else if (!strcmp(line, "hibdrop")) printf("HIBDROP %d size_after=%u\n", t9_hibernate_discard(), (unsigned)t9_hibernate_snapshot_bytes());
    else if (sscanf(line, "hiblimit %d", &n) == 1) { void t9_hib_limit(unsigned); t9_hib_limit((unsigned)n); }
    else if (!strcmp(line, "hibnow")) { t9_audio_quiesce(1); t9_hibernate(); t9_audio_quiesce(0); }
#endif
    else if (!strcmp(line, "script on")) dbg_script = 1;
    else if (!strcmp(line, "script off")) dbg_script = 0;
    else if (!strcmp(line, "hibernate")) tc_hibernate_request();
    else if (!strcmp(line, "state")) printf("STATE frame=%u picture_crc=%08x music_pos=%d music_playing=%d program=%s heap_used=%u uptime_ms=%u volume=%d invert=%d pic_mode=%d fps=%d hib=%d\n", (unsigned)tc_frame(),
                                            (unsigned)tc_crc32_update(0, tc_screen(), (uint32_t)tc_phys_bytes()), tc_music_pos(), tc_music_playing(), tc_program_id() ? tc_program_id() : "-", (unsigned)tc_lua_heap_used(), (unsigned)(esp_timer_get_time() / 1000), tc_volume(), tc_user_invert(), tc_pic_mode(), tc_fps(), T9_HIBERNATES);
    else printf("? %s\n", line);
    report_error();
    printf("DONE\n");
}

void debug_shell_init(void) {
    t9_dbg_rx_start();                                  /* Start the receiver first, so that commands work even if the allocations below fail. */
    keys_text = heap_caps_calloc(1, KEYS_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    mem("MEM");
    R = heap_caps_calloc(1, sizeof *R, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!R || !keys_text) { printf("BENCHREADY no memory for the records (%u bytes)\n", (unsigned)sizeof *R); return; }
    printf("BENCHREADY chip_mode=%d\n", tc_chip_mode());
}

static int split_crc(char *line, int len, uint32_t *want) {
    if (len < 10 || line[len - 9] != '*') return 0;
    uint32_t v = 0;
    for (int i = len - 8; i < len; i++) {
        const char c = line[i];
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return 0;
        v = v << 4 | (uint32_t)d;
    }
    line[len - 9] = 0;
    *want = v;
    return 1;
}

static void got_line(char *line, int len) {
    uint32_t want = 0;
    if (split_crc(line, len, &want)) {
        const int n = len - 9;
        const uint32_t got = tc_crc32_update(0, (const uint8_t *)line, (uint32_t)n);
        if (got != want) { printf("RXERR crc len=%d got=%08x want=%08x overflows=%u\n", n, (unsigned)got, (unsigned)want, (unsigned)t9_dbg_rx_overflows()); printf("DONE\n"); return; }
        printf("RX len=%d crc=%08x\n", n, (unsigned)got);
    }
    handle(line);
}

void debug_shell_poll(void) {
    static char *line;
    static int n, lost, cap = SHELL_LINE_MAX;
    if (!line) line = heap_caps_malloc(SHELL_LINE_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!line && (line = heap_caps_malloc(SHELL_LINE_SMALL, MALLOC_CAP_8BIT))) cap = SHELL_LINE_SMALL;     /* A board without PSRAM accepts short commands only, to leave the internal heap to the program. */
    if (!line) return;
    int c;
    while ((c = t9_dbg_rx_getc()) >= 0) {
        if (c == '\n' || c == '\r') {
            if (n && !lost) { line[n] = 0; got_line(line, n); }
            else if (lost) { printf("RXERR line longer than %d bytes\n", cap - 1); printf("DONE\n"); }
            n = 0; lost = 0;
        }
        else if (n < cap - 1) line[n++] = (char)c;
        else lost = 1;
    }
}
