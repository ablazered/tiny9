#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tc.h"
#include "run.h"
#include "board.h"

extern long tc_lua_fuel;
enum { LUA_BUDGET = 2000000, REPORT_AT = 512, REPORT_MAX = 3000 };

void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); fails++; } } while (0)

static char *slurp(const char *path, uint32_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 2);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(2);
    fclose(f); b[n] = '\n'; b[n + 1] = 0; *len = (uint32_t)n + 1;
    return b;
}

static char *join(char **parts, uint32_t *lens, int n, uint32_t *total) {
    uint32_t t = 0;
    for (int i = 0; i < n; i++) t += lens[i];
    char *o = malloc(t + 1), *p = o;
    for (int i = 0; i < n; i++) { memcpy(p, parts[i], lens[i]); p += lens[i]; }
    *total = t;
    return o;
}

static uint32_t now;
static void step(uint32_t buttons) { tc_set_buttons(buttons); now += 17; tc_advance(now); }
static void run_to_frame(uint32_t f) { while (tc_frame() < f && !tc_run_error()) step(0); }

static int start(const char *src, uint32_t len) {
    tc_set_scale(1); tc_srand(1); now = 0;
    int r = tc_run_lua(src, len);
    if (r != 0) printf("load: %s\n", tc_run_error() ? tc_run_error() : "?");
    return r;
}

static void dump(const char *dir, const char *name) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s.bin", dir, name);
    FILE *f = fopen(p, "wb");
    fwrite(tc_screen(), 1, tc_phys_bytes(), f);
    fclose(f);
}

static void read_report(char *buf, size_t n) { memset(buf, 0, n); tc_save_get(REPORT_AT, buf, (int)n - 1); }

static double ms_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static uint32_t screen_hash(void) {
    const uint8_t *p = tc_screen();
    uint32_t h = 2166136261u;
    for (int i = 0; i < tc_phys_bytes(); i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

static long run_input(const char *src, uint32_t len, unsigned seed, uint32_t frames, int mash, double *max_ms, int *err) {
    long worst = 0;
    *max_ms = 0;
    srand(seed);
    if (start(src, len) != 0) { *err = 1; return 0; }
    uint32_t held = 0;
    int typing = 0;
    while (tc_frame() < frames && !tc_run_error()) {
        if (tc_kbd_active()) {                             /* While the system keyboard is open, the test types with A and the D-pad, then presses START (Done). */
            typing++;
            held = typing % 40 == 0 ? TC_BTN_START : (((typing % 2) ? 0u : TC_BTN_A) | ((typing % 6 == 1) ? TC_BTN_RIGHT : 0u));
        }
        else if (typing) { typing = 0; held = 0; }
        else if (mash) {
            uint32_t fr = tc_frame();
            held = (fr % 2) ? 0 : TC_BTN_A;
            if (mash == 2 && fr % 6 == 1) held |= ((fr / 300) % 2) ? TC_BTN_LEFT : TC_BTN_RIGHT;
        }
        else if (rand() % 4 == 0) {
            held = 0;
            int r = rand() % 10;
            if (r < 4) held = (uint32_t)(1u << (rand() % 4));
            else if (r < 8) held = TC_BTN_A;
            else if (r < 9) held = (uint32_t)(1u << (rand() % 8));
            else held = (uint32_t)(rand() & 255);
        }
        double t0 = ms_now();
        uint32_t f0 = tc_frame();
        step(held);
        double dt = ms_now() - t0;
        if (tc_frame() != f0) {
            if (dt > *max_ms) *max_ms = dt;
            long used = LUA_BUDGET - tc_lua_fuel;
            if (used > worst) worst = used;
        }
    }
    *err = tc_run_error() != NULL;
    if (*err) printf("input run error: %s\n", tc_run_error());
    return worst;
}

static int has(const char *buf, const char *what) { return strstr(buf, what) != NULL; }
static int maxrun_of(const char *buf) { const char *p = strstr(buf, "maxrun="); return p ? atoi(p + 7) : -1; }
static int games_of(const char *buf) { const char *p = strstr(buf, "games="); return p ? atoi(p + 6) : -1; }

int main(int argc, char **argv) {
    if (argc < 8) { printf("usage: pole_chudes_test main logic logic_tail probe shots measure OUTDIR\n"); return 2; }
    uint32_t ln[6];
    char *src = slurp(argv[1], &ln[0]), *logic = slurp(argv[2], &ln[1]), *tail = slurp(argv[3], &ln[2]);
    char *probe = slurp(argv[4], &ln[3]), *shots = slurp(argv[5], &ln[4]), *meas = slurp(argv[6], &ln[5]);
    const char *out = argv[7];
    const tc_board *bd = getenv("TC_BOARD") ? tc_catalog_find(getenv("TC_BOARD")) : NULL;
    if (getenv("TC_BOARD") && (!bd || tc_board_set(bd))) { printf("TC_BOARD=%s: no such board in this build\n", getenv("TC_BOARD")); return 2; }
    uint32_t total;
    static char buf[REPORT_MAX];

    const char *only = getenv("PC_ONLY");
    int skip12 = only && strcmp(only, "shots") == 0;
    int only_logic = only && strcmp(only, "logic") == 0;
    char *parts1[3] = { src, logic, tail }; uint32_t l1[3] = { ln[0], ln[1], ln[2] };
    char *both = join(parts1, l1, 3, &total);
    if (!skip12 && start(both, total) == 0) {
        for (int i = 0; i < 40000 && !tc_run_error(); i++) {
            step(0);
            read_report(buf, sizeof buf);
            if (has(buf, "DONE")) break;
        }
    }
    if (!skip12) {
        CHECK(tc_run_error() == NULL, "logic chunk runs without engine errors");
        if (tc_run_error()) printf("logic error: %s\n", tc_run_error());
        read_report(buf, sizeof buf);
        printf("--- logic\n%s\n", buf);
        CHECK(strncmp(buf, "OK", 2) == 0 && has(buf, "DONE"), "logic checks passed");
    }

    static const struct { int mode; unsigned seed; uint32_t frames; const char *what; } runs[] = {
        { 1, 77, 6000, "random input A" }, { 1, 154, 6000, "random input B" }, { 1, 231, 6000, "random input C" },
        { 2, 5, 150000, "computers only (0 humans), A pressed, 150000 frames" }, { 3, 9, 150000, "one human, A pressed and the pad swept, 150000 frames" },
    };
    long worst_draw = 0, worst_update = 0;
    double worst_ms = 0;
    const char *onlymode = getenv("PC_MODE");
    for (size_t i = 0; i < sizeof runs / sizeof runs[0] && !skip12 && !only_logic; i++) {
        if (onlymode && atoi(onlymode) != runs[i].mode) continue;
        char hdr[48];
        snprintf(hdr, sizeof hdr, "PROBE_MODE = %d\n", runs[i].mode);
        char *h = strdup(hdr);
        char *pa[3] = { src, h, probe }; uint32_t la[3] = { ln[0], (uint32_t)strlen(h), ln[3] };
        char *pb[4] = { src, h, probe, meas }; uint32_t lb[4] = { ln[0], (uint32_t)strlen(h), ln[3], ln[5] };
        double ms_a, ms_b; int err_a, err_b;
        char *sa = join(pa, la, 3, &total); uint32_t ta = total;
        long draw_cost = run_input(sa, ta, runs[i].seed, runs[i].frames, runs[i].mode >= 2 ? runs[i].mode - 1 : 0, &ms_a, &err_a);
        read_report(buf, sizeof buf);
        printf("%s: %u frames, states: %s\n", runs[i].what, tc_frame(), buf);
        CHECK(!err_a, "run without errors");
        CHECK(maxrun_of(buf) >= 0 && maxrun_of(buf) < 1500, "no soft-lock: the game state never stands still for 1500 frames (25 s)");
        if (runs[i].mode == 1) CHECK(has(buf, "splash") && has(buf, "stage"), "random input leaves the splash and plays the stage");
        if (runs[i].mode >= 2) {
            CHECK(has(buf, "spin") && has(buf, "open") && has(buf, "after-ad") && has(buf, "end") && has(buf, "top8"),
                  "full games go through wheel, letters, advertisements, the final screen and the table");
            CHECK(games_of(buf) >= 1, "at least one full game of 8 stages finished");
        }
        if (runs[i].mode == 3) CHECK(has(buf, "decide") && has(buf, "word") && has(buf, "pick"), "the human decides, tells words and picks letters");
        char *sb = join(pb, lb, 4, &total);
        long upd_cost = run_input(sb, total, runs[i].seed, runs[i].frames, runs[i].mode >= 2 ? runs[i].mode - 1 : 0, &ms_b, &err_b);
        CHECK(!err_b, "measure pass without errors");
        printf("   VM instructions per callback: update max %ld, draw max %ld; slowest frame %.2f ms (native, -O2)\n", upd_cost, draw_cost, ms_a);
        if (draw_cost > worst_draw) worst_draw = draw_cost;
        if (upd_cost > worst_update) worst_update = upd_cost;
        if (ms_a > worst_ms) worst_ms = ms_a;
        CHECK(draw_cost < 1000000 && upd_cost < 1000000, "heaviest callback uses under half the budget");
    }
    printf("HEAVIEST: update %ld, draw %ld VM instructions (budget %d), slowest frame %.2f ms\n", worst_update, worst_draw, LUA_BUDGET, worst_ms);

    char *parts3[2] = { src, shots }; uint32_t l3[2] = { ln[0], ln[4] };
    char *sh = join(parts3, l3, 2, &total);
    if (only_logic) { printf(fails ? "pole_chudes_test: %d failures\n" : "pole_chudes_test: all passed\n", fails); return fails != 0; }
    static uint32_t hash_a[200000], hash_b[200000];
    uint32_t frames_a = 0;
    if (start(sh, total) == 0) {
        char last[64] = "", cur[64];
        int taken = 0;
        double cost_sum = 0, px_sum = 0;
        uint32_t cost_max = 0, px_max = 0, over = 0, cost_max_at = 0;
        for (int i = 0; i < 600000 && !tc_run_error(); i++) {
            step(0);
            {
                tc_chip_cost c = tc_chip_frame_cost();
                tc_chip_work w = tc_chip_frame_counts();
                cost_sum += c.total_us; px_sum += w.pixels; frames_a++;
                if (c.total_us > cost_max) { cost_max = c.total_us; cost_max_at = frames_a; }
                if (w.pixels > px_max) px_max = w.pixels;
                if (c.total_us > 16667) over++;
            }
            if (i % 4 == 0 && i / 4 < 200000) hash_a[i / 4] = screen_hash();
            memset(cur, 0, sizeof cur);
            tc_save_get(REPORT_AT, cur, sizeof cur - 1);
            if (strncmp(cur, "SHOT ", 5) == 0 && strcmp(cur, last) != 0) {
                char name[64];
                if (sscanf(cur + 5, "%*d %60s", name) == 1) { dump(out, name); taken++; printf("  picture %s at frame %u\n", name, tc_frame()); fflush(stdout); }
                strcpy(last, cur);
            }
            if (strncmp(cur, "DONE", 4) == 0) break;
        }
        { char story[1200] = { 0 }; tc_save_get(1000, story, sizeof story - 1); printf("story (last phases: frame:phase/stage/human turn): %s\n", story); }
        printf("screenshots taken: %d\n", taken);
        printf("chip model (esp32s3-estimate), whole scripted game of %u frames: frame cost avg %.2f ms, max %.2f ms (frame %u), %u frames over 16.67 ms; pixels per frame avg %.0f, max %u\n",
               frames_a, cost_sum / frames_a / 1000.0, cost_max / 1000.0, cost_max_at, over, px_sum / frames_a, px_max);
        CHECK(tc_run_error() == NULL, "the autopilot game runs without errors");
        CHECK(taken >= 20, "all scripted pictures were taken");
        if (tc_run_error()) printf("scenes error: %s\n", tc_run_error());
    } else fails++;
    {
        const char *hdr = "NO_SKIP = true\n";
        char *pn[3] = { src, (char *)hdr, shots }; uint32_t ln3[3] = { ln[0], (uint32_t)strlen(hdr), ln[4] };
        char *sn = join(pn, ln3, 3, &total);
        uint32_t bad = 0, first = 0, nsamples = 0;
        double px_full = 0;
        if (start(sn, total) == 0) {
            for (uint32_t i = 0; i < frames_a && !tc_run_error(); i++) {
                step(0);
                px_full += tc_chip_frame_counts().pixels;
                if (i % 4 == 0 && i / 4 < 200000) {
                    hash_b[i / 4] = screen_hash();
                    nsamples++;
                    if (hash_b[i / 4] != hash_a[i / 4]) { if (!bad) first = i; bad++; }
                }
            }
        } else fails++;
        printf("scene skip check: %u screens compared, %u differ (first at frame %u); without skipping the game paints %.0f pixels per frame on average\n",
               nsamples, bad, first, px_full / (frames_a ? frames_a : 1));
        CHECK(bad == 0 && nsamples > 5000, "skipping an unchanged scene never changes what is on the screen");
    }

    printf(fails ? "pole_chudes_test: %d failures\n" : "pole_chudes_test: all passed\n", fails);
    return fails != 0;
}
