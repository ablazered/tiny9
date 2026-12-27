#define _POSIX_C_SOURCE 200809L
/* Headless checks for Liero's main.lua. Usage: liero_test main logic logic_tail probe shots measure OUTDIR */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tc.h"
#include "run.h"

extern long tc_lua_fuel;
enum { LUA_BUDGET = 2000000 };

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

static FILE *hash_out;
static int hashing;
static const char *hash_tag = "";
static uint32_t now;
static void step(uint32_t buttons) {
    uint32_t f0 = tc_frame();
    tc_set_buttons(buttons); now += 17; tc_advance(now);
    if (hash_out && hashing && tc_frame() != f0) {
        uint64_t h = 1469598103934665603ull;
        const uint8_t *s = tc_screen();
        for (int i = 0; i < tc_phys_bytes(); i++) h = (h ^ s[i]) * 1099511628211ull;
        fprintf(hash_out, "%s %u %016llx\n", hash_tag, tc_frame(), (unsigned long long)h);
    }
}

static double chip_sum, chip_worst, ops_sum, ops_worst;
static long chip_n;
static void chip_frame(void) {
    double us = tc_chip_frame_cost().total_us, ops = tc_chip_frame_counts().lua_ops;
    chip_sum += us; ops_sum += ops; chip_n++;
    if (us > chip_worst) chip_worst = us;
    if (ops > ops_worst) ops_worst = ops;
}
static void chip_report(void) {
    printf("   chip model esp32s3-ls027b7dh01-400x240: %.2f ms per frame on average, worst %.2f ms; exact Lua instructions per frame (update + draw) %.0f on average, worst %.0f (%ld frames)\n",
           chip_n ? chip_sum / (double)chip_n / 1000.0 : 0.0, chip_worst / 1000.0, chip_n ? ops_sum / (double)chip_n : 0.0, ops_worst, chip_n);
}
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

static void report(const char *label) {
    char buf[3800] = { 0 };
    tc_save_get(0, buf, sizeof buf - 1);
    printf("--- %s\n%s\n", label, buf);
}

static long field(const char *buf, const char *key) {
    const char *p = strstr(buf, key);
    return p ? strtol(p + strlen(key), NULL, 10) : -1;
}

static double ms_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static char worst_report[256];
static double avg_cost, avg_n;
static long run_random(const char *src, uint32_t len, unsigned seed, uint32_t frames, double *max_ms, int *err) {
    long worst = 0;
    avg_cost = avg_n = 0;
    chip_sum = chip_worst = ops_sum = ops_worst = 0; chip_n = 0;
    *max_ms = 0;
    srand(seed);
    if (start(src, len) != 0) { *err = 1; return 0; }
    uint32_t held = 0;
    while (tc_frame() < frames && !tc_run_error()) {
        if (rand() % 4 == 0) {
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
            chip_frame();
            avg_cost += (double)used; avg_n += 1;
            if (used > worst) { worst = used; memset(worst_report, 0, sizeof worst_report); tc_save_get(0, worst_report, sizeof worst_report - 1); }
        }
    }
    *err = tc_run_error() != NULL;
    if (*err) printf("random input error: %s\n", tc_run_error());
    return worst;
}

int main(int argc, char **argv) {
    if (argc < 8) { printf("usage: liero_test main logic logic_tail probe shots measure OUTDIR\n"); return 2; }
    uint32_t ln[6];
    char *src = slurp(argv[1], &ln[0]), *logic = slurp(argv[2], &ln[1]), *tail = slurp(argv[3], &ln[2]);
    char *probe = slurp(argv[4], &ln[3]), *shots = slurp(argv[5], &ln[4]), *meas = slurp(argv[6], &ln[5]);
    const char *out = argv[7];
    uint32_t total;
    if (getenv("LIERO_HASH_OUT")) hash_out = fopen(getenv("LIERO_HASH_OUT"), "w");

    char *parts1[3] = { src, logic, tail }; uint32_t l1[3] = { ln[0], ln[1], ln[2] };
    char *both = join(parts1, l1, 3, &total);
    if (start(both, total) == 0) {
        for (int i = 0; i < 90000 && !tc_run_error(); i++) {
            step(0);
            char buf[3800] = { 0 };
            tc_save_get(0, buf, sizeof buf - 1);
            if (strstr(buf, "DONE")) break;
        }
    }
    CHECK(tc_run_error() == NULL, "logic chunk runs without engine errors");
    if (tc_run_error()) printf("logic error: %s\n", tc_run_error());
    {
        char buf[3800] = { 0 };
        tc_save_get(0, buf, sizeof buf - 1);
        report("logic");
        CHECK(strncmp(buf, "OK", 2) == 0 && strstr(buf, "DONE"), "logic checks passed");
    }

    if (getenv("LIERO_LOGIC_ONLY")) { printf(fails ? "liero_test: %d failures (logic only)\n" : "liero_test: logic passed\n", fails); return fails != 0; }

    static const struct { int mode; unsigned seed; uint32_t frames; const char *what; long min_deaths, min_respawns; } runs[] = {
        { 1, 77, 3000, "random input A", 0, 0 }, { 1, 154, 3000, "random input B", 0, 0 }, { 1, 231, 3000, "random input C", 0, 0 },
        { 2, 5, 1500, "stress: both worms fire every weapon, never die", 0, 0 },
        { 4, 3, 3000, "computer plays both worms, 10 hp: deaths, respawns, restarts", 2, 2 },
        { 5, 5, 300, "two lasers cross the arena every tick and miss", 0, 0 },
        { 6, 5, 60, "Gen.level once per frame", 0, 0 },
    };
    long worst_draw = 0, worst_update = 0;
    double worst_ms = 0;
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; i++) {
        char hdr[64];
        snprintf(hdr, sizeof hdr, "PROBE_MODE = %d\n", runs[i].mode);
        char *h = strdup(hdr);
        char *pa[3] = { h, src, probe }; uint32_t la[3] = { (uint32_t)strlen(h), ln[0], ln[3] };
        char *pb[4] = { h, src, probe, meas }; uint32_t lb[4] = { (uint32_t)strlen(h), ln[0], ln[3], ln[5] };
        double ms_a, ms_b; int err_a, err_b;
        char *sa = join(pa, la, 3, &total); uint32_t ta = total;
        hashing = 1; hash_tag = runs[i].what;
        long draw_cost = run_random(sa, ta, runs[i].seed, runs[i].frames, &ms_a, &err_a);
        hashing = 0;
        double chip_us = chip_sum, chip_w = chip_worst, ops_s = ops_sum, ops_w = ops_worst; long chip_c = chip_n;
        double avg_draw = avg_cost, avg_dn = avg_n;
        char buf[3800] = { 0 };
        tc_save_get(0, buf, sizeof buf - 1);
        printf("%s: %u frames, %s\n", runs[i].what, tc_frame(), buf);
        CHECK(!err_a, "run without errors");
        CHECK(field(buf, "stalled=") == 0, "no soft-lock: no worm with lives left stayed dead for more than 450 ticks");
        CHECK(field(buf, "deaths=") >= runs[i].min_deaths, "enough worms died in this run");
        CHECK(field(buf, "respawns=") >= runs[i].min_respawns, "enough worms came back in this run");
        CHECK(field(buf, "ticks=") >= 0, "the probe reported");
        char *sb = join(pb, lb, 4, &total);
        long upd_cost = run_random(sb, total, runs[i].seed, runs[i].frames, &ms_b, &err_b);
        CHECK(!err_b, "measure pass without errors");
        printf("   VM instructions per callback: update max %ld (mean %.0f), draw max %ld (mean %.0f); slowest frame %.2f ms (native, -O2)\n", upd_cost, avg_cost / (avg_n > 0 ? avg_n : 1), draw_cost, avg_draw / (avg_dn > 0 ? avg_dn : 1), ms_a);
        chip_sum = chip_us; chip_worst = chip_w; ops_sum = ops_s; ops_worst = ops_w; chip_n = chip_c;
        chip_report();
        if (upd_cost >= 600000) printf("   heaviest update frame: %.140s\n", worst_report);
        if (draw_cost > worst_draw) worst_draw = draw_cost;
        if (upd_cost > worst_update) worst_update = upd_cost;
        if (ms_a > worst_ms) worst_ms = ms_a;
        CHECK(draw_cost < LUA_BUDGET && upd_cost < LUA_BUDGET, "heaviest callback is under the VM budget");
        /* Run mode 2 is a stress run that fires all weapons at once and nonstop, so its limit is higher. */
        CHECK(draw_cost < 1000000 && upd_cost < (runs[i].mode == 2 ? 1800000 : 1000000), "heaviest callback is under half the budget (stress run: 90 %)");
    }
    printf("HEAVIEST: update %ld, draw %ld VM instructions (budget %d), slowest frame %.2f ms\n", worst_update, worst_draw, LUA_BUDGET, worst_ms);

    {
        char hdr[64] = "PROBE_MODE = 7\n";
        char *pb[4] = { hdr, src, probe, meas }; uint32_t lb[4] = { (uint32_t)strlen(hdr), ln[0], ln[3], ln[5] };
        char *sb = join(pb, lb, 4, &total);
        long worst[64] = { 0 }; int nobj[64] = { 0 }; int n_w = 0;
        if (start(sb, total) == 0) {
            while (tc_frame() < 90 * 40 + 120 && !tc_run_error()) {
                uint32_t f0 = tc_frame();
                step(0);
                if (tc_frame() == f0) continue;
                char buf[400] = { 0 };
                tc_save_get(0, buf, sizeof buf - 1);
                long wi = field(buf, "wi="), used = LUA_BUDGET - tc_lua_fuel;
                if (wi >= 1 && wi <= 40 && tc_frame() > 30) {
                    if (used > worst[wi - 1]) worst[wi - 1] = used;
                    long o = field(buf, "no=") + field(buf, "wo=");
                    if (o > nobj[wi - 1]) nobj[wi - 1] = (int)o;
                    if (wi > n_w) n_w = (int)wi;
                }
            }
        } else fails++;
        CHECK(tc_run_error() == NULL, "weapon cost run without errors");
        CHECK(n_w == 40, "weapon cost run reached all 40 weapons");
        long top = 0; int top_i = 0;
        for (int i = 0; i < 40; i++) if (worst[i] > top) { top = worst[i]; top_i = i; }
        printf("weapon cost (update VM per frame, both worms firing 90 frames; objects = shots + particles at most):\n");
        for (int i = 0; i < 40; i++) printf("  weapon %2d: %7ld VM, %3d objects%s", i + 1, worst[i], nobj[i], i % 3 == 2 ? "\n" : "");
        printf("\nheaviest weapon: number %d with %ld VM instructions\n", top_i + 1, top);
        CHECK(top < 1000000, "every weapon stays under half the VM budget");
    }

    {
        char hdr[64] = "PROBE_MODE = 8\n";
        char *pb[4] = { hdr, src, probe, meas }; uint32_t lb[4] = { (uint32_t)strlen(hdr), ln[0], ln[3], ln[5] };
        char *sb = join(pb, lb, 4, &total);
        long base = 0;
        printf("micro benchmarks (VM instructions per call; the frame overhead of one empty update is subtracted):\n");
        if (start(sb, total) == 0) {
            while (tc_frame() < 400 && !tc_run_error()) {
                uint32_t f0 = tc_frame();
                step(0);
                if (tc_frame() == f0) continue;
                char buf[200] = { 0 };
                tc_save_get(0, buf, sizeof buf - 1);
                long bi = field(buf, "bi="), reps = field(buf, "reps="), used = LUA_BUDGET - tc_lua_fuel;
                if (bi < 1) continue;
                if (bi == 1) base = used;
                const char *name = strchr(strchr(buf, ' ') + 1, ' ') + 1;
                char nm[100] = { 0 };
                strncpy(nm, name, strcspn(name, "|") > 99 ? 99 : strcspn(name, "|"));
                printf("  %-44s %9ld per call (%ld calls, frame %ld)\n", nm, bi == 1 ? used : (used - base) / reps, reps, used);
            }
        } else fails++;
        CHECK(tc_run_error() == NULL, "micro benchmarks run without errors");
        if (tc_run_error()) printf("bench error: %s\n", tc_run_error());
    }

    {
        char hdr[64] = "PROBE_MODE = 3\n";
        char *pa[3] = { hdr, src, probe }; uint32_t la[3] = { (uint32_t)strlen(hdr), ln[0], ln[3] };
        char *sa = join(pa, la, 3, &total);
        hashing = 1; hash_tag = "human";
        if (start(sa, total) == 0) {
            char buf[256];
            int x0, x1, ammo0, ammo1, y0, y1;
            run_to_frame(60);
            memset(buf, 0, sizeof buf); tc_save_get(0, buf, sizeof buf - 1);
            sscanf(buf, "x=%d y=%d ammo=%d", &x0, &y0, &ammo0);
            uint32_t end = tc_frame() + 40;
            while (tc_frame() < end && !tc_run_error()) step(TC_BTN_RIGHT);
            memset(buf, 0, sizeof buf); tc_save_get(0, buf, sizeof buf - 1);
            sscanf(buf, "x=%d y=%d ammo=%d", &x1, &y0, &ammo1);
            printf("scripted human: RIGHT for 40 frames moved x %d -> %d\n", x0, x1);
            CHECK(x1 - x0 >= 8, "holding RIGHT walks right");
            for (int i = 0; i < 3; i++) step(TC_BTN_A);
            memset(buf, 0, sizeof buf); tc_save_get(0, buf, sizeof buf - 1);
            sscanf(buf, "x=%d y=%d ammo=%d", &x1, &y0, &ammo1);
            CHECK(ammo1 == ammo0 - 1, "A fires one shot");
            for (int i = 0; i < 6; i++) step(TC_BTN_B);
            memset(buf, 0, sizeof buf); tc_save_get(0, buf, sizeof buf - 1);
            sscanf(buf, "x=%d y=%d ammo=%d", &x1, &y1, &ammo1);
            printf("scripted human: B for 6 frames moved y %d -> %d\n", y0, y1);
            CHECK(y1 < y0 - 3, "B jumps");
            CHECK(tc_run_error() == NULL, "scripted human without errors");
        } else fails++;
    }

    /* Frame numbers follow the shots.lua timeline. */
    hash_tag = "scenes";
    char *parts3[2] = { src, shots }; uint32_t l3[2] = { ln[0], ln[4] };
    char *sh = join(parts3, l3, 2, &total);
    if (start(sh, total) == 0) {
        static const struct { uint32_t frame; const char *name; } scene[] = {
            { 70, "01-title-options" }, { 92, "02-weapon-selection" }, { 122, "03-start-view" }, { 152, "04-bazooka-flight" }, { 182, "05-explosion-crater" },
            { 212, "06-grenade-splinters" }, { 242, "07-minigun" }, { 272, "08-laser-sight" }, { 302, "09-rope" }, { 332, "10-dig-tunnel" },
            { 362, "11-reload-hud" }, { 392, "12-death-gibs" }, { 422, "13-game-over" }, { 452, "14-fight" }, { 482, "15-crates" },
            { 512, "16-cluster-bomb" }, { 542, "17-big-nuke" }, { 572, "18-napalm" }, { 602, "19-guided-missile" }, { 632, "20-zimm-bounce" },
            { 662, "21-view-at-corner" }, { 692, "22-hold-a-zone" }, { 722, "23-weapon-options" },
        };
        for (size_t i = 0; i < sizeof scene / sizeof scene[0]; i++) {
            run_to_frame(scene[i].frame);
            dump(out, scene[i].name);
        }
        CHECK(tc_run_error() == NULL, "scripted scenes run without errors");
        if (tc_run_error()) printf("scenes error at frame %u: %s\n", tc_frame(), tc_run_error());
    } else fails++;

    hashing = 0;
    {
        const char *tailh = "\nlocal n, u = 0, _update\nfunction _update() u(); n = n + 1; if n == 60 then collectgarbage(); collectgarbage(); save_put(0, \"heap_kb=\" .. math.floor(collectgarbage(\"count\"))) end end\n";
        char *hp[2] = { src, (char *)tailh }; uint32_t hl[2] = { ln[0], (uint32_t)strlen(tailh) };
        char *hs = join(hp, hl, 2, &total);
        if (start(hs, total) == 0) {
            run_to_frame(70);
            char buf[64] = { 0 };
            tc_save_get(0, buf, sizeof buf - 1);
            printf("Lua heap after the load (title screen, two full collections): %s\n", buf);
        } else fails++;
    }
    if (hash_out) fclose(hash_out);
    printf(fails ? "liero_test: %d failures\n" : "liero_test: all passed\n", fails);
    return fails != 0;
}
