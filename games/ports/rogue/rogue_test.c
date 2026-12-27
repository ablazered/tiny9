#define _POSIX_C_SOURCE 200809L
/* Args: MAIN.lua OUTDIR logic TEST.lua [frames] | random SEED FRAMES. Save offsets: 44000 result, 43000 screenshot request. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tc.h"
#include "run.h"

enum { REPORT_AT = 44000, SHOT_AT = 43000, REPORT_MAX = 20000 };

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
static double ms_now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6; }
static uint32_t now;
static void step(uint32_t buttons) { tc_set_buttons(buttons); now += 33; tc_advance(now); }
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
static uint32_t worst_ops, worst_frame; static double worst_ms;
static void measure(double dt, uint32_t f0) {
    uint32_t ops = tc_chip_frame_counts().lua_ops;
    if (getenv("ROGUE_OPS") && tc_frame() != f0) {
        tc_chip_work w = tc_chip_frame_counts(); tc_chip_cost c = tc_chip_frame_cost();
        printf("OPS %u %u %u %u\n", tc_frame(), ops, w.pixels, c.total_us);
    }
    if (tc_frame() != f0) { if (ops > worst_ops) { worst_ops = ops; worst_frame = tc_frame(); } if (dt > worst_ms) worst_ms = dt; }
}

int main(int argc, char **argv) {
    if (argc < 5) { printf("usage: rogue_test MAIN OUTDIR logic TEST [frames] | random SEED FRAMES\n"); return 2; }
    uint32_t lm, lt;
    char *main_src = slurp(argv[1], &lm);
    const char *out = argv[2];
    if (strcmp(argv[3], "logic") == 0) {
        char *test = slurp(argv[4], &lt);
        uint32_t maxf = argc > 5 ? (uint32_t)atoi(argv[5]) : 20000;
        char *both = malloc(lm + lt + 1);
        memcpy(both, main_src, lm); memcpy(both + lm, test, lt);
        char last[64] = "", cur[64], rep[REPORT_MAX];
        int taken = 0;
        if (start(both, lm + lt) == 0) {
            for (uint32_t i = 0; i < maxf && !tc_run_error(); i++) {
                double t0 = ms_now(); uint32_t f0 = tc_frame();
                step(0);
                measure(ms_now() - t0, f0);
                memset(cur, 0, sizeof cur);
                tc_save_get(SHOT_AT, cur, sizeof cur - 1);
                if (strncmp(cur, "SHOT ", 5) == 0 && strcmp(cur, last) != 0) {
                    char name[64];
                    if (sscanf(cur + 5, "%*d %60s", name) == 1) { dump(out, name); taken++; if (getenv("ROGUE_TRACE")) { int ink = 0; const uint8_t *sc = tc_screen(); for (int q = 0; q < tc_phys_bytes(); q++) ink += __builtin_popcount(sc[q]); printf("shot %s at frame %u: %d ink\n", name, tc_frame(), ink); } }
                    strcpy(last, cur);
                }
                memset(rep, 0, sizeof rep);
                tc_save_get(REPORT_AT, rep, sizeof rep - 1);
                if (strstr(rep, "DONE")) break;
            }
        }
        if (tc_run_error()) printf("run error: %s\n", tc_run_error());
        memset(rep, 0, sizeof rep);
        tc_save_get(REPORT_AT, rep, sizeof rep - 1);
        printf("--- %s\n%s\n", argv[4], rep);
        printf("screenshots: %d; worst frame: %u Lua instructions (frame %u), %.2f ms native\n", taken, worst_ops, worst_frame, worst_ms);
        CHECK(tc_run_error() == NULL, "no engine error");
        CHECK(strncmp(rep, "OK", 2) == 0 && strstr(rep, "DONE"), "test chunk reports OK");
        CHECK(worst_ops < 1700000, "heaviest frame uses under 85% of the 2M instruction limit of one call");
    } else if (strcmp(argv[3], "random") == 0) {
        unsigned seed = (unsigned)atoi(argv[4]); uint32_t frames = (uint32_t)atoi(argv[5]);
        char hdr[64]; snprintf(hdr, sizeof hdr, "FIXED_SEED = %u\n", seed);
        char *both = malloc(lm + strlen(hdr) + 2);
        memcpy(both, hdr, strlen(hdr)); memcpy(both + strlen(hdr), main_src, lm);
        srand(seed);
        if (start(both, lm + (uint32_t)strlen(hdr)) == 0) {
            uint32_t held = 0;
            for (uint32_t i = 0; i < frames && !tc_run_error(); i++) {
                if (rand() % 3 == 0) {
                    held = 0;
                    int r = rand() % 10;
                    if (r < 5) held = (uint32_t)(1u << (rand() % 4));
                    else if (r < 6) held = (uint32_t)(1u << (rand() % 4)) | (uint32_t)(1u << (rand() % 4));
                    else if (r < 8) held = TC_BTN_A;
                    else if (r < 9) held = TC_BTN_B;
                    else held = (uint32_t)(rand() & 1023);
                }
                double t0 = ms_now(); uint32_t f0 = tc_frame();
                step(held);
                measure(ms_now() - t0, f0);
            }
        }
        if (tc_run_error()) printf("run error: %s\n", tc_run_error());
        printf("random seed %u: %u frames; worst frame %u Lua instructions (frame %u), %.2f ms native\n", seed, tc_frame(), worst_ops, worst_frame, worst_ms);
        CHECK(tc_run_error() == NULL, "random input: no Lua error");
        CHECK(worst_ops < 1500000, "heaviest frame under 1.5M instructions");
        dump(out, "random");
    }
    printf(fails ? "rogue_test: %d failures\n" : "rogue_test: all passed\n", fails);
    return fails != 0;
}
