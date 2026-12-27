#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "run.h"
#include "tc.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { MD, GEN, BIN, SMD, LEN = 0x40000, STEP = 17 };                        /* Same order of kinds as in pack.sh --opens. */
static const char NOT_A_ROM[] = "This file is not a Mega Drive game.", TOO_SLOW[] = "Too slow here. Play it in the browser.";
static uint8_t module[1 << 20], game[1 << 20], file[LEN + 512];
static uint32_t module_len, game_len, now_ms;
static int64_t clock_from;
int64_t tc_host_unix_time(void) { return clock_from ? clock_from + now_ms / 1000 : 0; }

static uint32_t slurp(const char *path, uint8_t *to, size_t max) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); exit(2); }
    const size_t n = fread(to, 1, max, f);
    fclose(f);
    return (uint32_t)n;
}
static void steps(int n, uint32_t ms) { while (n--) { now_ms += ms; tc_advance(now_ms); } }
static void start(const uint8_t *body, uint32_t len, int kind) {
    CHECK(tc_run_wasm(module, module_len) == 0, "the module does not load: %s", tc_run_error());
    CHECK(tc_run_wasm_file(body, len, kind) == 0, "the file is not taken: %s", tc_run_error());
    steps(4, STEP);
}
static int shows(const char *line) {
    static uint8_t want[1 << 16];
    tc_cls(0); tc_color(1); tc_text(line, 8, 4); tc_text("B: back", 8, 24);
    tc_present(want);
    return !tc_run_error() && !memcmp(want, tc_screen(), (size_t)tc_phys_bytes());
}
static void open_notes(void) { tc_set_buttons(TC_BTN_A); steps(2, STEP); tc_set_buttons(0); steps(2, STEP); }

static void test_files(void) {
    for (uint32_t i = 0; i < LEN; i++) file[i] = "# Heading\n\nSome text of a page.\n"[i % 32];
    start(file, 5000, MD); CHECK(shows(NOT_A_ROM), "a Markdown page");
    start(file, 40, MD); CHECK(shows(NOT_A_ROM), "a file of 40 bytes");
    start(file, LEN, MD); CHECK(shows(NOT_A_ROM), "a long Markdown page");
    uint32_t r = 1;
    for (uint32_t i = 0; i < LEN; i++) { r = r * 1664525u + 1013904223u; file[i] = (uint8_t)(r >> 24); }
    start(file, LEN, BIN); CHECK(shows(NOT_A_ROM), "random bytes as .bin");
    start(file, 0x4200, SMD); CHECK(shows(NOT_A_ROM), "random bytes as .smd");
    memset(file, 0, 512);
    file[8] = 0xAA; file[9] = 0xBB;
    for (uint32_t i = 0; i < LEN; i++) file[512 + (i & ~0x3FFFu) + ((i & 0x3FFF) >> 1) + (i & 1 ? 0 : 0x2000)] = game[i];
    start(file, sizeof file, SMD); CHECK(!shows(NOT_A_ROM), "a dump of the Super Magic Drive");
    start(file, sizeof file, BIN); CHECK(!shows(NOT_A_ROM), "a dump of the Super Magic Drive as .bin");
}
static void test_speed(void) {
    start(game, game_len, MD); open_notes(); steps(8, 1800);
    CHECK(shows(TOO_SLOW), "3 updates a second without a clock");
    clock_from = 1800000000;
    start(game, game_len, GEN); open_notes(); steps(8, 1800);
    CHECK(shows(TOO_SLOW), "3 updates a second with a clock");
    start(game, game_len, MD); open_notes(); steps(40, 250);
    CHECK(!shows(TOO_SLOW), "20 updates a second are played");
    start(game, game_len, MD); open_notes();
    for (int i = 0; i < 5; i++) { steps(1, 60000); steps(20, STEP); }
    CHECK(!shows(TOO_SLOW), "a page that was in the background goes on");
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    module_len = slurp(argv[1], module, sizeof module);
    game_len = slurp(argv[2], game, sizeof game);
    test_files(); test_speed();
    printf("test_refuse: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
