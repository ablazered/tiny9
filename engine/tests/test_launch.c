#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include "run_host.h"
#include "run.h"
#include "store.h"
#include "help.h"
#include "stack_mark.h"
#include "aot.h"

static const struct { const char *key, *file; } installed[] = {
    { "cartprog", "build/launch/prog_wasm.t9" }, { "starter-lua", "build/launch/prog_lua.t9" },
    { "expprog", "build/launch/prog_exp.t9" },   { "expbig", "build/launch/prog_expbig.t9" },
    { "d/expprog/Expansion A", "build/launch/exp_blobs.t9" }, { "d/expprog/Zeta", "build/launch/exp_zeta.t9" }, { "d/expbig/Huge", "build/launch/exp_huge.t9" },
    { "rgprog", "build/launch/prog_rg.t9" }, { "d/rgprog/R768", "build/launch/rg_768.t9" }, { "d/rgprog/R1M", "build/launch/rg_1m.t9" },
    { "d/rgprog/B4", "build/launch/rg_b4.t9" }, { "d/rgprog/B8", "build/launch/rg_b8.t9" }, { "d/rgprog/B16", "build/launch/rg_b16.t9" }, { "d/rgprog/B32", "build/launch/rg_b32.t9" }, { "d/rgprog/B64", "build/launch/rg_b64.t9" },
    { "drprog", "build/launch/prog_dr.t9" }, { "d/drprog/Game", "build/launch/dr_game.t9" }, { "d/drprog/BIOS", "build/launch/dr_bios.t9" }, { "d/drprog/Zip", "build/launch/dr_zip.t9" },
    { "plain", "build/launch/prog_plain.t9" },   { "badsig", "build/launch/prog_badsig.t9" },   { "hintprog", "build/launch/prog_hints.t9" },
    { "cart_aot_big", "build/aot/cart_aot_big.t9" },
};

/* Files are cached because chunks freed on each call stay in glibc's tcache, and the heap measurement in test_relaunch counts them as used. */
static uint8_t *file_bytes(size_t i, uint32_t *len) {
    static uint8_t *cache[sizeof installed / sizeof installed[0]];
    static uint32_t cache_len[sizeof installed / sizeof installed[0]];
    if (!cache[i]) cache[i] = slurp(installed[i].file, &cache_len[i]);
    *len = cache_len[i];
    return cache[i];
}

static struct { char key[TC_STORE_KEY_MAX + 1]; uint8_t *file; uint32_t len; } extra[512];
static size_t n_extra;

static void unload_many(void) {
    for (size_t i = 0; i < n_extra; i++) free(extra[i].file);
    n_extra = 0;
}

static void load_many(int n) {
    unload_many();
    char path[96];
    snprintf(path, sizeof path, "build/launch/prog_many%d.t9", n);
    snprintf(extra[n_extra].key, sizeof extra[0].key, "expmany%d", n);
    extra[n_extra].file = slurp(path, &extra[n_extra].len);
    n_extra++;
    for (int i = n - 1; i >= 0; i--) {
        static const char *const kinds[] = {"many", "plain"}, *const names[] = {"Many", "Plain"};
        for (int k = 0; k < 2; k++) {
            snprintf(path, sizeof path, "build/launch/%s%d_%03d.t9", kinds[k], n, i);
            snprintf(extra[n_extra].key, sizeof extra[0].key, "d/expmany%d/%s %03d", n, names[k], i);
            extra[n_extra].file = slurp(path, &extra[n_extra].len);
            n_extra++;
        }
        if (i == n / 2) {
            snprintf(path, sizeof path, "build/launch/plain%d_003v2.t9", n);
            snprintf(extra[n_extra].key, sizeof extra[0].key, "d/expmany%d/Plain 003 v2", n);
            extra[n_extra].file = slurp(path, &extra[n_extra].len);
            n_extra++;
        }
    }
}

#define N_INSTALLED (sizeof installed / sizeof installed[0])
static const char *entry_key(size_t i) { return i < N_INSTALLED ? installed[i].key : extra[i - N_INSTALLED].key; }
static uint8_t *entry_file(size_t i, uint32_t *n) {
    if (i < N_INSTALLED) return file_bytes(i, n);
    *n = extra[i - N_INSTALLED].len;
    return extra[i - N_INSTALLED].file;
}

static uint32_t list_calls;
void tc_host_store_list(tc_store_item_fn item) {
    list_calls++;
    for (size_t i = 0; i < N_INSTALLED + n_extra; i++) {
        uint32_t n;
        uint8_t *file = entry_file(i, &n);
        item(entry_key(i), 1, file, file[10] | file[11] << 8, n);
    }
}

static uint32_t data_whole_reads, ranged_bytes, ranged_reads;
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    if (key[0] == 'd' && key[1] == '/') data_whole_reads++;
    for (size_t i = 0; i < N_INSTALLED + n_extra; i++) {
        uint32_t n;
        uint8_t *file = entry_file(i, &n);
        if (strcmp(entry_key(i), key)) continue;
        if (n > cap) return -1;
        memcpy(buf, file, n);
        return (int32_t)n;
    }
    return -1;
}

static uint32_t largest_read;
int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    if (len > largest_read) largest_read = len;
    for (size_t i = 0; i < N_INSTALLED + n_extra; i++) {
        uint32_t n;
        uint8_t *file = entry_file(i, &n);
        if (strcmp(entry_key(i), key)) continue;
        if (off > n || len > n - off) return -1;
        memmove(buf, file + off, len);
        ranged_bytes += len;
        ranged_reads++;
        return (int32_t)len;
    }
    return -1;
}

int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) { (void)key; (void)buf; (void)len; return -1; }
int tc_host_store_delete(const char *key) { (void)key; return -1; }
uint32_t tc_host_store_free(void) { return 1u << 30; }

static int launch(const char *file) {
    uint32_t n;
    uint8_t *cart = slurp(file, &n);
    tc_set_scale(1);
    int r = tc_cart_launch(cart, n);
    for (uint32_t now = 0; now < 70; now += 17) tc_advance(now);
    free(cart);
    return r;
}

static void expect_error(const char *file, int code, const char *text) {
    CHECK_EQ(launch(file), code);
    CHECK(error_has(text));
    if (!error_has(text)) printf("  %s: error is '%s', wanted '%s'\n", file, tc_run_error() ? tc_run_error() : "none", text);
}

static void expect_good_boot(void) {
    CHECK_EQ(launch("build/launch/prog_lua.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK(count_ink() > 500);
}

static void test_ranged_carts(void) {
    static const struct { const char *file, *key; uint32_t len; } carts[] = { { "build/launch/rg_768.t9", "d/rgprog/R768", 768u * 1024u }, { "build/launch/rg_1m.t9", "d/rgprog/R1M", 1024u * 1024u } };
    const tc_board *b = tc_board_now();
    CHECK(b->file_max == 448u * 1024u);
    CHECK_EQ(launch("build/launch/dr_game.t9"), 0);
    size_t base = mallinfo2().uordblks;
    for (int i = 0; i < 2; i++) {
        uint32_t n;
        uint8_t *cart = slurp(carts[i].file, &n);
        uint32_t hl = cart[10] | (uint32_t)cart[11] << 8;
        CHECK(n > b->file_max && (cart[6] & TC_CART_FLAG_RANGED) && cart[8] == 1);
        uint8_t *header = malloc(hl);
        memcpy(header, cart, hl);
        free(cart);
        memset(tc_arena_data(), 0xA5, b->body_max);
        ranged_reads = ranged_bytes = data_whole_reads = largest_read = 0;
        tc_set_scale(1);
        CHECK_EQ(tc_cart_launch(header, hl), 0);
        for (uint32_t now = 0; now < 70; now += 17) tc_advance(now);
        CHECK(tc_run_error() == NULL);
        size_t used = mallinfo2().uordblks;
        int32_t r[6];
        CHECK_EQ(tc_save_get(0, (uint8_t *)r, sizeof r), 0);
        CHECK_EQ(r[0], (int32_t)carts[i].len); CHECK_EQ(r[1], 400); CHECK_EQ(r[2], 0); CHECK_EQ(r[3], -1);
        CHECK_EQ(r[4], 0); CHECK_EQ(r[5], -1);
        CHECK_EQ(data_whole_reads, 0u);
        CHECK(ranged_reads >= 400u && largest_read <= 4096u);
        const uint8_t *window = tc_arena_data();
        uint32_t touched = 0;
        for (uint32_t k = 0; k < b->body_max; k++) touched += window[k] != 0xA5;
        CHECK_EQ(touched, 0u);
        CHECK(used < base + 64 * 1024);
        free(header);
        CHECK_EQ(tc_relaunch(carts[i].key), 0);
        for (uint32_t now = 100; now < 170; now += 17) tc_advance(now);
        CHECK(tc_run_error() == NULL);
        CHECK_EQ(tc_save_get(0, (uint8_t *)r, sizeof r), 0);
        CHECK_EQ(r[0], (int32_t)carts[i].len); CHECK_EQ(r[2], 0);
    }
    tc_cart_info ci = { .type = TC_CART_DATA, .flags = TC_CART_FLAG_RANGED, .raw_len = 3u << 20, .total_len = 3u << 20 };
    char why[TC_WHY_BYTES];
    CHECK_EQ(tc_cart_fits(&ci, why, sizeof why), 0);
    ci.total_len = ci.raw_len = b->store + 1;
    CHECK_EQ(tc_cart_fits(&ci, why, sizeof why), TC_LAUNCH_NO_ROOM);
    ci.flags = 0; ci.total_len = ci.load_len = ci.raw_len = b->file_max + 1;
    CHECK_EQ(tc_cart_fits(&ci, why, sizeof why), TC_LAUNCH_NO_ROOM);
}

static void test_block_sizes(void) {
    for (int log2 = TC_BLOCK_LOG2_MIN; log2 <= TC_BLOCK_LOG2_MAX; log2++) {
        char file[64];
        snprintf(file, sizeof file, "build/launch/rg_b%d.t9", 1 << (log2 - 10));
        uint32_t n;
        uint8_t *cart = slurp(file, &n);
        const uint32_t hl = cart[10] | (uint32_t)cart[11] << 8;
        CHECK((cart[6] & (TC_CART_FLAG_RANGED | TC_CART_FLAG_DEFLATE)) == (TC_CART_FLAG_RANGED | TC_CART_FLAG_DEFLATE));
        CHECK_EQ(cart[hl], log2);
        CHECK_EQ(tc_cart_launch(cart, hl), 0);
        for (uint32_t now = 0; now < 70; now += 17) tc_advance(now);
        CHECK(tc_run_error() == NULL);
        int32_t r[6];
        CHECK_EQ(tc_save_get(0, (uint8_t *)r, sizeof r), 0);
        CHECK_EQ(r[0], 5 * 65536 + 12345); CHECK_EQ(r[1], 100 + 83 + 18); CHECK_EQ(r[2], 0); CHECK_EQ(r[3], -1); CHECK_EQ(r[4], 0); CHECK_EQ(r[5], -1);
        free(cart);
    }
}

static uint8_t aot_work[TC_AOT_WORK], aot_image[1200 * 1024];
static uint32_t aot_image_len;
static int aot_read_ok, aot_attempts, aot_module_loads;
static uint32_t aot_heap_bytes;
static int last_traits;
static int host_takes, fast_in_init, fast_in_update;
int tc_host_wasm_call(int what) {
    if (what == 0) fast_in_init = tc_has_wasm("fast");
    if (what == 1) fast_in_update = tc_has_wasm("fast");
    return 0;
}
int tc_host_wasm_load(const uint8_t *bin, uint32_t len, int traits, uint32_t heap_bytes) {
    (void)len; last_traits = traits;
    if (bin) { aot_module_loads++; return 0; }
    aot_attempts++;
    if (host_takes) return 1;
    aot_heap_bytes = heap_bytes;
    const tc_cart_aot *a = tc_aot_staged();
    aot_image_len = a ? a->elf_len : 0;
    aot_read_ok = a && a->elf_len <= sizeof aot_image && !tc_aot_open(aot_work) && !tc_aot_read(0, aot_image, a->elf_len);
    return 0;
}

static void test_aot_launch(void) {
    uint32_t n, en;
    uint8_t *file = slurp("build/aot/cart_aot_big.t9", &n), *elf = slurp("build/aot/elf_big.bin", &en);
    const tc_board *b = tc_board_now();
    tc_cart_info ci;
    char why[TC_WHY_BYTES];
    CHECK_EQ(tc_cart_parse(file, n, &ci), 0);
    CHECK(ci.aot.part_len > b->pool && ci.aot.part_len > b->file_max && ci.load_len < b->file_max);
    CHECK_EQ(tc_cart_fits(&ci, why, sizeof why), 0);
    CHECK_EQ(launch("build/aot/cart_aot_big.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK(aot_read_ok && aot_image_len == en && !memcmp(aot_image, elf, en));
    memset(aot_image, 0, sizeof aot_image);
    aot_read_ok = 0;
    ranged_bytes = 0;
    CHECK_EQ(tc_relaunch("cart_aot_big"), 0);
    for (uint32_t now = 100; now < 170; now += 17) tc_advance(now);
    CHECK(tc_run_error() == NULL);
    CHECK(aot_read_ok && aot_image_len == en && !memcmp(aot_image, elf, en));
    CHECK(ranged_bytes >= ci.aot.part_len);
    CHECK_EQ(launch("build/aot/cart_aot_bad.t9"), 0);
    CHECK(tc_run_error() == NULL && !aot_read_ok && aot_image_len > 0);
    free(file);
    free(elf);

    file = slurp("build/aot/cart_aot_doom.t9", &n);
    CHECK_EQ(tc_cart_parse(file, n, &ci), 0);
    CHECK(ci.raw_len > 384u * 1024u && ci.raw_len <= b->pool && ci.load_len <= b->file_max && ci.aot.elf_len > 704u * 1024u && ci.aot.mem_bytes + ci.aot.elf_len > b->heap && ci.aot.mem_bytes <= b->heap);
    CHECK_EQ(tc_cart_fits(&ci, why, sizeof why), 0);
    const int attempts = aot_attempts, loads = aot_module_loads;
    CHECK_EQ(launch("build/aot/cart_aot_doom.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK(aot_attempts == attempts + 1 && aot_module_loads == loads + 1 && aot_read_ok && aot_heap_bytes == b->heap);
    free(file);
}

static void test_wasm_traits(void) {
    CHECK_EQ(launch("build/launch/heavy.t9"), 0);
    CHECK_EQ(last_traits, TC_WASM_HEAVY);
    CHECK_EQ(launch("build/launch/heavy_opens.t9"), 0);
    CHECK_EQ(last_traits, TC_WASM_HEAVY | TC_WASM_OPENS);
    CHECK_EQ(launch("build/launch/prog_wasm.t9"), 0);
    CHECK_EQ(last_traits, TC_WASM_OPENS);
    CHECK_EQ(launch("build/launch/light.t9"), 0);
    CHECK_EQ(last_traits, 0);
    CHECK_EQ(launch("build/aot/cart_aot.t9"), 0);
    CHECK_EQ(last_traits, TC_WASM_HEAVY);
}

static void test_has_fast(void) {
    fast_in_init = fast_in_update = -1;
    host_takes = 1;
    CHECK_EQ(launch("build/aot/cart_aot.t9"), 0);
    host_takes = 0;
    CHECK_EQ(fast_in_init, 1);
    CHECK_EQ(fast_in_update, 1);
    CHECK_EQ(tc_has("fast"), 0);
    CHECK_EQ(launch("build/launch/prog_wasm.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(tc_has_wasm("fast"), 0);
}

static void test_many_carts(int n) {
    char path[96], name[32];
    int sum = 0;
    load_many(n);
    for (int i = 0; i < n; i++) sum += i % 250 + 1;
    snprintf(path, sizeof path, "build/launch/prog_many%d.t9", n);
    CHECK_EQ(launch(path), 0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(slot(0), (float)n);
    CHECK_EQ(slot(1), (float)n); CHECK_EQ(slot(2), (float)sum);
    CHECK_EQ(slot(5), 1.0f);
    for (int i = 0; i < n; i++) {
        uint8_t b[8];
        snprintf(name, sizeof name, "Plain %03d", i);
        CHECK_EQ(tc_data_read(name, 0, b, 8), 8);
        CHECK_EQ(b[0], i == 3 ? 99 : i % 250 + 1);
        CHECK_EQ(tc_data_read(name, 60, b, 8), 4);
    }
    CHECK_EQ(tc_data_read("Plain 999", 0, (uint8_t[8]){0}, 8), -1);
    uint32_t now = 70;
    for (int f = 0; f < 3; f++) { now += 34; tc_advance(now); }
    uint8_t b[8];
    CHECK_EQ(tc_data_read("Plain 000", 0, b, 8), 8); CHECK_EQ(tc_data_read("Plain 003", 0, b, 8), 8);
    const uint32_t calls = list_calls, frames = (uint32_t)slot(3);
    for (int f = 0; f < 40; f++) {
        now += 34; tc_advance(now);
        CHECK_EQ(tc_data_read("Plain 000", 0, b, 8), 8); CHECK_EQ(tc_data_read("Plain 003", 0, b, 8), 8);
    }
    CHECK(slot(3) >= (float)frames + 30.0f);
    CHECK_EQ(list_calls, calls);
}

void test_launch(void) {
    uint8_t save[8];
    CHECK_EQ(launch("build/launch/prog_wasm.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(strcmp(tc_program_id(), "cartprog"), 0);
    CHECK_EQ(launch("build/launch/prog_lua.t9"), 0);
    CHECK_EQ(strcmp(tc_program_id(), "starter-lua"), 0);
    CHECK(count_ink() > 500);

    const int zone = TC_HINTS_ZONE_H, ph = tc_phys_h();
    CHECK_EQ(launch("build/launch/hints_lua.t9"), 0);
    CHECK_EQ(tc_hints_zone(), zone);
    CHECK_EQ(tc_height(), ph - zone);
    CHECK_EQ(slot(0), (float)(ph - zone));
    CHECK_EQ(launch("build/launch/hints_fit.t9"), 0);
    CHECK_EQ(tc_height(), ph - zone);
    expect_error("build/launch/hints_need.t9", TC_LAUNCH_NO_SCREEN, "This game is for a 400\xc3\x97" "240 screen and needs 12 more rows for the button hints, but the device has 400\xc3\x97" "240");
    CHECK_EQ(launch("build/launch/prog_lua.t9"), 0);
    CHECK_EQ(tc_hints_zone(), 0);
    CHECK_EQ(tc_height(), ph);
    CHECK_EQ(launch("build/launch/data_hints.t9"), 0);
    CHECK_EQ(tc_hints_zone(), zone);
    CHECK_EQ(tc_height(), ph - zone);
    CHECK_EQ(launch("build/launch/data_hints_how.t9"), 0);
    CHECK_EQ(strcmp(tc_help_running()->how, "Play it"), 0);
    CHECK_EQ(tc_hints_zone(), zone);
    CHECK_EQ(launch("build/launch/data_ok.t9"), 0);
    CHECK_EQ(tc_hints_zone(), 0);

    ranged_reads = 0;
    CHECK_EQ(launch("build/launch/exp_blobs.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(strcmp(tc_program_id(), "expprog"), 0);
    CHECK_EQ(slot(0), 4.0f);
    CHECK_EQ(slot(1), 6000.0f); CHECK_EQ(slot(2), 97.0f);
    CHECK_EQ(slot(3), 1024.0f); CHECK_EQ(slot(4), 255.0f);
    CHECK_EQ(slot(5), 1.0f);
    CHECK_EQ(slot(6), 1.0f);
    CHECK_EQ(slot(7), 3000.0f); CHECK_EQ(slot(8), 189.0f); CHECK_EQ(slot(9), 1.0f);
    CHECK_EQ(slot(10), 6000.0f);
    CHECK_EQ(slot(11), 97 + 108 + 112 + 104 + 97 + 32 + 97 + 108 + 112 + 104 + 97 + 32 + 97 + 108 + 112 + 104 + 97 + 32 + 97 + 108);
    CHECK_EQ(slot(12), 1.0f); CHECK_EQ(slot(13), 97.0f);
    CHECK_EQ(slot(14), 1.0f);
    CHECK_EQ(slot(15), 189.0f); CHECK_EQ(slot(16), 32.0f);
    /* Expected ranged reads per step: a repeated blob costs 0. Other blobs read the cart tables (not cached) and then the blob stream. */
    CHECK_EQ(ranged_reads, 2u + 2u + 2u + 2u + 3u + 2u + 2u + 2u + 0u + 2u + 2u);
    CHECK_EQ(data_whole_reads, 0u);
    CHECK(ranged_bytes > 0 && ranged_bytes < 6000 + 1024 + 3000 + 6000 + 4096);
    /* Boards without PSRAM run the engine on a 16 KB task stack. Pointers on a 64-bit host are twice the size of pointers on a 32-bit chip. */
    stack_paint();
    const int stack_launch = launch("build/launch/exp_blobs.t9");
    const size_t stack_bytes = stack_used();
    printf("launch of a program that reads blobs of data carts: %zu bytes of stack\n", stack_bytes);
    CHECK_EQ(stack_launch, 0);
    CHECK(stack_bytes < 16384);
    CHECK_EQ(launch("build/launch/exp_huge.t9"), 0);
    CHECK_EQ(slot(0), 0.0f); CHECK_EQ(slot(1), 1.0f);
    test_many_carts(20);
    test_many_carts(100);
    unload_many();

    ranged_reads = 0; ranged_bytes = 0; data_whole_reads = 0;
    CHECK_EQ(launch("build/launch/dr_game.t9"), 0);
    CHECK(tc_run_error() == NULL);
    int32_t r[7];
    uint8_t bytes[28];
    CHECK_EQ(tc_save_get(0, (uint8_t *)r, 28), 0);
    CHECK_EQ(tc_save_get(28, bytes, 28), 0);
    CHECK_EQ(r[0], 8); CHECK_EQ(memcmp(bytes, "\0\1\2\3\4\5\6\7", 8), 0);
    CHECK_EQ(r[1], 4); CHECK_EQ(memcmp(bytes + 8, "\140\141\142\143", 4), 0);
    CHECK_EQ(r[2], 0);
    CHECK_EQ(r[3], -1);
    CHECK_EQ(r[4], 8);
    for (int i = 0; i < 8; i++) CHECK_EQ(bytes[16 + i], (uint8_t)((1000 + i) % 4000 * 7 % 251));
    CHECK_EQ(r[5], 4); CHECK_EQ(memcmp(bytes + 24, "GAME", 4), 0);
    CHECK_EQ(r[6], -1);
    CHECK_EQ(data_whole_reads, 0u);
    CHECK(ranged_reads >= 2u);

    CHECK_EQ(launch("build/launch/data_ok.t9"), 0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(strcmp(tc_program_id(), "cartprog/data_ok"), 0);
    CHECK_EQ(tc_save_get(0, save, 6), 0);
    CHECK_EQ(memcmp(save, "Dhello", 6), 0);
    CHECK(count_ink() > 20);
    CHECK_EQ(launch("build/launch/data_other.t9"), 0);
    CHECK_EQ(strcmp(tc_program_id(), "cartprog/data_other"), 0);
    CHECK_EQ(tc_save_put(100, "Zother", 6), 0);
    CHECK_EQ(launch("build/launch/data_ok.t9"), 0);
    CHECK_EQ(tc_save_get(100, save, 6), 0);
    CHECK_EQ(memcmp(save, "\0\0\0\0\0\0", 6), 0);
    CHECK_EQ(launch("build/launch/data_other.t9"), 0);
    CHECK_EQ(tc_save_get(100, save, 6), 0);
    CHECK_EQ(memcmp(save, "Zother", 6), 0);
    static const struct { const char *file, *name; int kept; } longs[] = {
        { "data_long1", "gggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggg", 42 },
        { "data_long2", "gggggggggggggggggggggggggggggggggggggggggggggggggggggggggggghhhh", 42 },
        { "data_utf8", "a\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9", 41 },
    };
    char want[TC_SAVE_ID_MAX + 1], id1[TC_SAVE_ID_MAX + 1] = "";
    for (int i = 0; i < 3; i++) {
        char path[64];
        snprintf(path, sizeof path, "build/launch/%s.t9", longs[i].file);
        CHECK_EQ(launch(path), 0);
        snprintf(want, sizeof want, "cartprog/%.*s~%08x", longs[i].kept, longs[i].name, (unsigned)tc_crc32_update(0, (const uint8_t *)longs[i].name, (uint32_t)strlen(longs[i].name)));
        CHECK_EQ(strcmp(tc_program_id(), want), 0);
        if (i == 0) strcpy(id1, tc_program_id());
        if (i == 1) CHECK(strcmp(tc_program_id(), id1) != 0);
    }

    CHECK_EQ(launch("build/launch/file_tst.t9"), 0);
    CHECK_EQ(strcmp(tc_program_id(), "cartprog/file_tst"), 0);
    CHECK_EQ(tc_save_get(0, save, 6), 0);
    CHECK_EQ(memcmp(save, "F0xyz1", 6), 0);
    CHECK_EQ(launch("build/launch/file_bin2.t9"), 0);
    CHECK_EQ(tc_save_get(0, save, 6), 0);
    CHECK_EQ(memcmp(save, "F1xyz1", 6), 0);
    expect_error("build/launch/file_big3.t9", TC_LAUNCH_DATA_REFUSED, "does not take a file of this kind");
    CHECK_EQ(launch("build/launch/file_nope.t9"), 0);
    CHECK_EQ(tc_save_get(0, save, 6), 0);
    CHECK_EQ(memcmp(save, "F0xyz1", 6), 0);
    expect_error("build/launch/file_noexport.t9", TC_LAUNCH_DATA_REFUSED, "does not export cart_file");

    expect_error("build/launch/data_refused.t9", TC_LAUNCH_DATA_REFUSED, "refused the cart data (code 7)");
    expect_error("build/launch/data_toobig.t9", TC_LAUNCH_DATA_REFUSED, "too big");
    expect_error("build/launch/data_nohost.t9", TC_LAUNCH_NO_PROGRAM, "'nosuch' is not installed");
    expect_error("build/launch/data_lua_target.t9", TC_LAUNCH_NOT_A_PROGRAM, "not a WASM program cart");
    expect_error("build/launch/data_plain.t9", TC_LAUNCH_DATA_REFUSED, "cart_buffer");

    expect_error("build/launch/data_badsig.t9", TC_LAUNCH_DATA_REFUSED, "cart_buffer(i32) -> i32");
    expect_error("build/launch/data_over_pool.t9", TC_LAUNCH_DATA_REFUSED, "too big");
    expect_error("build/launch/data_over_file.t9", TC_LAUNCH_NO_ROOM, "data cart: TC_CART_NO_ROOM");
    expect_good_boot();

    test_ranged_carts();
    test_block_sizes();
    test_aot_launch();
    test_has_fast();
    test_has_fast();
    test_wasm_traits();

    expect_error("build/launch/bad_crc.t9", TC_LAUNCH_BAD_CART, "TC_CART_CRC");
    expect_error("build/launch/truncated.t9", TC_LAUNCH_BAD_CART, "TC_CART_TRUNCATED");
    expect_error("build/launch/garbage.t9", TC_LAUNCH_BAD_CART, "TC_CART_BAD_MAGIC");
    expect_error("build/launch/prog_big.t9", TC_LAUNCH_NO_ROOM, "TC_CART_NO_ROOM");
    expect_error("build/launch/prog_badwasm.t9", TC_LAUNCH_START_FAILED, "wasm:");
    CHECK(tc_run_error() != NULL);
    CHECK(count_ink() > 50);
    expect_good_boot();
}
