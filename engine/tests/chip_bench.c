/* Estimated chip cost of a built-in program over a scripted 600-frame run. Usage: chip_bench NAME shell|cart FILE [key=file ...] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "run.h"
#include "store.h"

enum { FRAMES = 600, MAX_STORE = 16 };
static struct { const char *key; uint8_t *file; uint32_t len; } store[MAX_STORE];
static int stored;

uint64_t tc_host_entropy(void) { return 0x5EED; }
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }
void tc_host_store_list(tc_store_item_fn item) {
    for (int i = 0; i < stored; i++) item(store[i].key, 1, store[i].file, store[i].file[10] | store[i].file[11] << 8, store[i].len);
}
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    for (int i = 0; i < stored; i++)
        if (!strcmp(store[i].key, key)) {
            if (store[i].len > cap) return -1;
            memcpy(buf, store[i].file, store[i].len);
            return (int32_t)store[i].len;
        }
    return -1;
}
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) { (void)key; (void)buf; (void)len; return -1; }
int tc_host_store_delete(const char *key) { (void)key; return -1; }
uint32_t tc_host_store_free(void) { return 0; }

static uint8_t *slurp(const char *path, uint32_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(2);
    fclose(f);
    *len = (uint32_t)n;
    return b;
}

static uint32_t script(uint32_t f) {
    static const uint32_t dir[4] = { TC_BTN_RIGHT, TC_BTN_DOWN, TC_BTN_LEFT, TC_BTN_UP };
    uint32_t m = f % 20 >= 5 && f % 20 < 7 ? TC_BTN_A : 0;
    if (f % 150 >= 100 && f % 150 < 102) m |= TC_BTN_START;
    if (f % 40 < 25) m |= dir[(f / 40) % 4];
    return m;
}

static int cmp(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return x < y ? -1 : x > y; }

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: chip_bench NAME shell|cart FILE [key=file ...]\n"); return 2; }
    if (getenv("TC_BOARD") && tc_board_set(tc_catalog_find(getenv("TC_BOARD")))) { fprintf(stderr, "TC_BOARD=%s: no such board in this build\n", getenv("TC_BOARD")); return 2; }
    if (getenv("TC_HEAP_CAP_KB")) tc_lua_mem_cap = (uint32_t)atoi(getenv("TC_HEAP_CAP_KB")) << 10;
    for (int i = 4; i < argc && stored < MAX_STORE; i++) {
        char *eq = strchr(argv[i], '=');
        if (!eq) return 2;
        *eq = 0;
        store[stored].key = argv[i];
        store[stored].file = slurp(eq + 1, &store[stored].len);
        stored++;
    }
    uint32_t len;
    uint8_t *cart = slurp(argv[3], &len);
    tc_set_scale(1);
    int r = !strcmp(argv[2], "shell") ? tc_run_shell(cart, len) : tc_cart_launch(cart, len);
    if (r || tc_run_error()) { fprintf(stderr, "%s: cannot start (%d, %s)\n", argv[1], r, tc_run_error() ? tc_run_error() : "?"); return 1; }
    static uint32_t total[FRAMES], lua[FRAMES], wasm[FRAMES], draw[FRAMES], audio[FRAMES], sorted[FRAMES];
    int n = 0;
    uint32_t now = 0;
    for (int guard = 0; n < FRAMES && guard < 4 * FRAMES; guard++) {
        tc_set_buttons(script((uint32_t)n));
        now += 17;
        if (tc_advance(now) == 0) continue;
        tc_chip_cost c = tc_chip_frame_cost();
        total[n] = c.total_us; lua[n] = c.lua_us + c.ccall_us; wasm[n] = c.wasm_us + c.hostcall_us; draw[n] = c.pixel_us + c.present_us + c.frame_us; audio[n] = c.audio_us;
        n++;
    }
    if (tc_run_error()) { fprintf(stderr, "%s: error: %s\n", argv[1], tc_run_error()); return 1; }
    memcpy(sorted, total, sizeof sorted);
    qsort(sorted, (size_t)n, sizeof sorted[0], cmp);
    uint64_t sum = 0;
    for (int i = 0; i < n; i++) sum += total[i];
    int mid = 0;
    for (int i = 0; i < n; i++) if (total[i] == sorted[n / 2]) { mid = i; break; }
    fprintf(stderr, "heap peak %s: %u KB\n", argv[1], (tc_lua_heap_peak() + 1023) / 1024);
    fprintf(stderr, "music peak %s: %u KB\n", argv[1], (tc_music_peak() + 1023) / 1024);
    printf("%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%d\n", argv[1], sorted[n / 2], (uint32_t)(sum / (uint64_t)n), sorted[n - 1], lua[mid], wasm[mid], draw[mid], audio[mid], tc_fps());
    return 0;
}
