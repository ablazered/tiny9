#define _POSIX_C_SOURCE 200809L
/* Sheet vs Lua benchmark. Usage: sheet_bench scenario.lua [frames [full | OPERATION]], or sheet_bench --blit to time the blits */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "run.h"
#include "ref_blit.h"

uint64_t tc_host_entropy(void) { return 0x5EED; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }
int tc_host_chip_load(void) { return TC_CHIP_SHOW; }
void tc_host_chip_store(int mode) { (void)mode; }

static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }

typedef struct { double ops, pixels, lua_us, pixel_us, total_us, pc_ms, worst_total_us; uint64_t hash; } result;

static uint64_t fnv(uint64_t h) {
    for (int i = 0; i < tc.stride * tc.h; i++) h = (h ^ tc.fb[i]) * 1099511628211ull;
    return h;
}

static int run_mode(const char *body, const char *mode, int full, const char *ops, int frames, int skip, result *out) {
    char *src = malloc(strlen(body) + 192);
    sprintf(src, "MODE = \"%s\"\nFULL = %s\nOPS = %s%s%s\n%s", mode, full ? "true" : "false", ops ? "\"" : "nil", ops ? ops : "", ops ? "\"" : "", body);
    tc_set_scale(1);
    if (tc_run_lua(src, (uint32_t)strlen(src)) != 0) { printf("%s: %s\n", mode, tc_run_error()); return -1; }
    memset(out, 0, sizeof *out);
    out->hash = 1469598103934665603ull;
    uint32_t t = 1000;
    int counted = 0;
    for (int f = 0; f < frames; f++) {
        double t0 = now_ms();
        tc_set_buttons(0);
        t += 17;
        tc_advance(t);
        double dt = now_ms() - t0;
        if (tc_run_error()) { printf("%s: frame %d: %s\n", mode, f, tc_run_error()); return -1; }
        out->hash = fnv(out->hash);
        if (f < skip) continue;
        tc_chip_work w = tc_chip_frame_counts();
        tc_chip_cost c = tc_chip_frame_cost();
        out->ops += w.lua_ops; out->pixels += w.pixels; out->lua_us += c.lua_us; out->pixel_us += c.pixel_us; out->total_us += c.total_us; out->pc_ms += dt;
        if (c.total_us > out->worst_total_us) out->worst_total_us = c.total_us;
        counted++;
    }
    out->ops /= counted; out->pixels /= counted; out->lua_us /= counted; out->pixel_us /= counted; out->total_us /= counted; out->pc_ms /= counted;
    free(src);
    return 0;
}

static char *slurp(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(2);
    b[n] = 0;
    fclose(f);
    return b;
}

static void blit_timing(void) {
    static uint8_t bits[128], mask[128];
    static const int SIZE[3] = {8, 16, 32};
    uint32_t s = 1;
    for (int i = 0; i < 128; i++) { s = s * 1664525u + 1013904223u; bits[i] = (uint8_t)(s >> 16); s = s * 1664525u + 1013904223u; mask[i] = (uint8_t)(s >> 16); }
    tc_set_scale(1);
    printf("%-34s %12s %12s %9s\n", "blit on the host (-O2)", "per-pixel ns", "row-wise ns", "speed-up");
    for (int z = 0; z < 3; z++)
        for (int m = 0; m < 2; m++) {
            int sz = SIZE[z];
            tc_sprite sp = {(uint16_t)sz, (uint16_t)sz, bits, m ? mask : NULL};
            enum { N = 400000 };
            double t0 = now_ms();
            for (int i = 0; i < N; i++) ref_blit(&sp, (i * 7) % 380, (i * 13) % 220, TC_OPAQUE);
            double t1 = now_ms();
            for (int i = 0; i < N; i++) tc_blit(&sp, (i * 7) % 380, (i * 13) % 220, TC_OPAQUE);
            double t2 = now_ms();
            char label[64];
            snprintf(label, sizeof label, "%dx%d, OPAQUE, %s", sz, sz, m ? "with mask" : "no mask");
            printf("%-34s %12.0f %12.0f %8.1fx\n", label, (t1 - t0) * 1e6 / N, (t2 - t1) * 1e6 / N, (t1 - t0) / (t2 - t1));
        }
}

int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "--blit")) { blit_timing(); return 0; }
    if (argc < 2) { printf("usage: sheet_bench scenario.lua [frames [full]]\n"); return 2; }
    int frames = argc > 2 ? atoi(argv[2]) : 120, full = argc > 3 && !strcmp(argv[3], "full");
    const char *ops = argc > 3 && !full ? argv[3] : NULL;
    char *body = slurp(argv[1]);
    result a, b;
    if (run_mode(body, "lua", full, ops, frames, 20, &a) || run_mode(body, "sheets", full, ops, frames, 20, &b)) return 1;
    printf("%-22s %10s %10s %9s %9s %9s %9s %9s\n", argv[1], "Lua ops", "pixels", "Lua us", "draw us", "total us", "worst us", "host ms");
    printf("  %-20s %10.0f %10.0f %9.0f %9.0f %9.0f %9.0f %9.3f\n", full ? "Lua path, full" : "Lua path", a.ops, a.pixels, a.lua_us, a.pixel_us, a.total_us, a.worst_total_us, a.pc_ms);
    printf("  %-20s %10.0f %10.0f %9.0f %9.0f %9.0f %9.0f %9.3f\n", "sheets path", b.ops, b.pixels, b.lua_us, b.pixel_us, b.total_us, b.worst_total_us, b.pc_ms);
    printf("  frames identical: %s (%d frames compared)\n", a.hash == b.hash ? "yes" : "NO", frames);
    return a.hash == b.hash ? 0 : 1;
}
