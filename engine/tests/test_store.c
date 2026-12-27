#include "cart_test.h"
#include "store.h"

int cart_failures;

/* This test does not link gfx.c, so it defines the board and memory block itself, sized for the catalog's maxima. */
const tc_board *tc_board_cur = TC_BOARD_FIRST;
const tc_blocks *tc_arena_blocks(void) {
    static _Alignas(16) uint8_t pool[TC_BOARD_MAX_POOL], file[TC_BOARD_MAX_FILE], scratch[TC_BOARD_MAX_BODY], data[TC_BOARD_MAX_BODY];
    static const tc_blocks b = { .pool = pool, .file = file, .scratch = scratch, .data = data };
    return &b;
}

typedef struct { char key[TC_STORE_KEY_MAX + 1]; uint8_t *data; uint32_t len; int builtin; } file_t;
static file_t files[1200];
static int nfiles, fail_put, fail_delete, puts_done;
static uint32_t free_bytes;

static file_t *file_of(const char *key) {
    for (int i = 0; i < nfiles; i++) if (!strcmp(files[i].key, key)) return &files[i];
    return NULL;
}

static void add_file(const char *key, const uint8_t *d, uint32_t n, int builtin) {
    file_t *f = file_of(key);
    if (!f) f = &files[nfiles++];
    free(f->data);
    snprintf(f->key, sizeof f->key, "%s", key);
    f->data = malloc(n);
    memcpy(f->data, d, n);
    f->len = n; f->builtin = builtin;
}

void tc_host_store_list(tc_store_item_fn item) {
    for (int i = 0; i < nfiles; i++) item(files[i].key, files[i].builtin, files[i].data, files[i].data[10] | files[i].data[11] << 8, files[i].len);
}
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    file_t *f = file_of(key);
    if (!f || f->len > cap) return -1;
    memcpy(buf, f->data, f->len);
    return (int32_t)f->len;
}
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) {
    if (fail_put) return -1;
    add_file(key, buf, len, 0);
    puts_done++;
    return 0;
}
int tc_host_store_put_from(const char *key, uint32_t len, tc_cart_read_fn rd, void *ctx) {
    if (fail_put) return -1;
    uint8_t *all = malloc(len);
    for (uint32_t at = 0; at < len; at += 4000) {
        uint32_t n = len - at < 4000 ? len - at : 4000;
        if (rd(ctx, at, all + at, n) != (int32_t)n) { free(all); return -1; }
    }
    add_file(key, all, len, 0);
    free(all);
    puts_done++;
    return 0;
}
int tc_host_store_delete(const char *key) {
    file_t *f = file_of(key);
    if (fail_delete || !f || f->builtin == TC_STORE_BUILTIN) return -1;
    free(f->data);
    *f = files[--nfiles];
    files[nfiles].data = NULL;
    return 0;
}
uint32_t tc_host_store_free(void) { return free_bytes; }

static void reset(void) {
    for (int i = 0; i < nfiles; i++) free(files[i].data);
    memset(files, 0, sizeof files);
    nfiles = fail_put = fail_delete = puts_done = 0;
    free_bytes = 1u << 20;
}

static uint8_t buf[TC_BOARD_MAX_POOL + 4096];

static uint32_t make(int type, const char *name, const char *target, const char *id, long ver, const char *body) {
    uint8_t tlv[7] = {TC_CART_TLV_VERSION, 4, 0};
    memcpy(tlv + 3, &(uint32_t){(uint32_t)ver}, 4);
    spec_t s = {(uint8_t)type, 0, 0, 1, name, target, id, tlv, ver < 0 ? 0 : 7, (const uint8_t *)body, (uint32_t)strlen(body)};
    return mk_cart(buf, &s);
}
static uint32_t prog(const char *id, long ver, const char *body) { return make(TC_CART_LUA, id, "", id, ver, body); }
static uint32_t data(const char *target, const char *name, long ver, const char *body) { return make(TC_CART_DATA, name, target, "", ver, body); }
static int install(uint32_t n) { return tc_cart_install(buf, n); }

static const tc_store_entry *entry(const char *key) {
    int n = tc_store_scan();
    for (int i = 0; i < n; i++) if (!strcmp(tc_store_entry_at(i)->key, key)) return tc_store_entry_at(i);
    return NULL;
}
static int stored_equals(const char *key, uint32_t n) {
    file_t *f = file_of(key);
    return f && f->len == n && !memcmp(f->data, buf, n);
}

static void test_install_basics(void) {
    reset();
    uint32_t n = prog("hello", -1, "print(1)");
    memset(buf + n, 0x77, 16);
    CHECK(tc_cart_install(buf, n + 16) == TC_INSTALL_NEW);
    CHECK(stored_equals("p/hello", n));
    const tc_store_entry *e = entry("p/hello");
    CHECK(e && e->version == 0 && !e->builtin && e->type == TC_CART_LUA && e->file_len == n && e->user_len == n);
    CHECK(install(n) == TC_INSTALL_SAME && puts_done == 1);
    CHECK(strstr(tc_store_message(), "already") != NULL);
}

static void test_refusals(void) {
    reset();
    uint32_t n = prog("hello", 1, "print(1)");
    buf[n - 1] ^= 1;
    CHECK(install(n) == TC_INSTALL_BAD_CART && strstr(tc_store_message(), "CRC"));
    n = prog("hello", 1, "print(1)");
    buf[TC_CART_FIXED_LEN + 1] ^= 1;
    CHECK(install(n) == TC_INSTALL_BAD_CART && strstr(tc_store_message(), "CRC"));
    n = prog("hello", 1, "print(1)");
    buf[21] ^= 1;
    CHECK(install(n) == TC_INSTALL_BAD_CART);
    n = prog("hello", 1, "print(1)");
    CHECK(tc_cart_install(buf, n - 3) == TC_INSTALL_BAD_CART);
    CHECK(tc_cart_install((const uint8_t *)"not a cart", 10) == TC_INSTALL_BAD_CART);
    n = prog("hello", 1, "print(1)");
    buf[8] = 2; buf[9] = 0;
    CHECK(install(n) == TC_INSTALL_TOO_NEW);
    uint8_t twice[] = {1, 4, 0, 1, 0, 0, 0, 1, 4, 0, 2, 0, 0, 0}, wrong_len[] = {1, 3, 0, 1, 0, 0};
    spec_t s = {TC_CART_LUA, 0, 0, 1, "x", "", "x", twice, sizeof twice, (const uint8_t *)"a", 1};
    n = mk_cart(buf, &s);
    CHECK(install(n) == TC_INSTALL_BAD_CART);
    s.tlv = wrong_len; s.tlv_len = sizeof wrong_len;
    n = mk_cart(buf, &s);
    CHECK(install(n) == TC_INSTALL_BAD_CART);
    n = prog("launcher", 1, "x");
    CHECK(install(n) == TC_INSTALL_RESERVED);
    n = make(TC_CART_WASM, "Launcher", "", "launcher", 9, "x");
    CHECK(install(n) == TC_INSTALL_RESERVED);
    CHECK(nfiles == 0 && puts_done == 0);
    n = data("chip8", "launcher", 0, "x");
    CHECK(install(n) == TC_INSTALL_NEW);
}

static void test_quota(void) {
    reset();
    uint32_t n = prog("a", 1, "0123456789");
    free_bytes = n - 1;
    CHECK(install(n) == TC_INSTALL_NO_SPACE && nfiles == 0);
    free_bytes = n;
    CHECK(install(n) == TC_INSTALL_NEW);
    free_bytes = 0;
    n = prog("a", 2, "0123456789");
    CHECK(install(n) == TC_INSTALL_REPLACED);
    n = prog("a", 3, "0123456789ABCDEF");
    CHECK(install(n) == TC_INSTALL_NO_SPACE && entry("p/a")->version == 2);
    static char big[TC_BOARD_MAX_POOL + 8];
    memset(big, 'x', sizeof big - 1);
    free_bytes = 1u << 30;
    n = prog("big", 1, big);
    CHECK(install(n) == TC_INSTALL_TOO_BIG);
}

static void test_full(void) {
    reset();
    char id[16], key[20];
    for (int i = 0; i < 100; i++) { snprintf(id, sizeof id, "b%d", i); add_file(id, buf, prog(id, 1, "b"), 1); }
    for (int i = 0; i < 1000; i++) {
        snprintf(id, sizeof id, "p%d", i);
        CHECK(install(prog(id, 1, "x")) == TC_INSTALL_NEW);
    }
    CHECK(install(prog("b3", 2, "newer")) == TC_INSTALL_REPLACED);
    CHECK(tc_store_scan() == 1100 && entry("p/b3")->has_builtin && entry("p/p999")->version == 1);
    CHECK(install(prog("p3", 2, "x")) == TC_INSTALL_REPLACED);
    free_bytes = 0;
    CHECK(install(prog("one-more", 1, "x")) == TC_INSTALL_NO_SPACE);

    reset();
    for (int i = 0; i < 57; i++) { snprintf(id, sizeof id, "b%d", i); add_file(id, buf, prog(id, 1, "b"), 1); }
    for (int i = 0; i < 7; i++) { snprintf(id, sizeof id, "p%d", i); snprintf(key, sizeof key, "p/%s", id); add_file(key, buf, prog(id, 1, "u"), 0); }
    CHECK(tc_store_scan() == 64 && install(prog("after", 1, "x")) == TC_INSTALL_NEW && tc_store_scan() == 65);
}

static void test_versions(void) {
    reset();
    uint32_t n = prog("g", 5, "five");
    CHECK(install(n) == TC_INSTALL_NEW);
    n = prog("g", 5, "FIVE");
    CHECK(install(n) == TC_INSTALL_CONFLICT);
    n = prog("g", 4, "four");
    CHECK(install(n) == TC_INSTALL_OLDER);
    n = prog("g", -1, "none");
    CHECK(install(n) == TC_INSTALL_OLDER);
    CHECK(entry("p/g")->version == 5);
    n = prog("g", 6, "six");
    CHECK(install(n) == TC_INSTALL_REPLACED);
    CHECK(stored_equals("p/g", n) && entry("p/g")->version == 6 && nfiles == 1);
    n = prog("g", 0xFFFFFFFFL, "max");
    CHECK(install(n) == TC_INSTALL_REPLACED && entry("p/g")->version == 0xFFFFFFFFu);
    reset();
    CHECK(install(prog("h", -1, "a")) == TC_INSTALL_NEW);
    CHECK(install(prog("h", -1, "b")) == TC_INSTALL_CONFLICT);
    n = make(TC_CART_WASM, "h", "", "h", 1, "w");
    CHECK(install(n) == TC_INSTALL_REPLACED && entry("p/h")->type == TC_CART_WASM);
}

static void test_data_identity(void) {
    reset();
    CHECK(install(data("chip8", "Game A", 0, "a0")) == TC_INSTALL_NEW);
    CHECK(install(data("chip8", "Game B", 0, "b0")) == TC_INSTALL_NEW);
    CHECK(install(data("other", "Game A", 0, "x0")) == TC_INSTALL_NEW);
    CHECK(install(prog("chip8", 0, "program")) == TC_INSTALL_NEW);
    CHECK(tc_store_scan() == 4);
    CHECK(install(data("chip8", "Game A", 1, "a1")) == TC_INSTALL_REPLACED);
    CHECK(install(data("chip8", "Game A", 1, "a1!")) == TC_INSTALL_CONFLICT);
    CHECK(install(data("chip8", "Game A", 0, "a0")) == TC_INSTALL_OLDER);
    CHECK(tc_store_scan() == 4);
    const tc_store_entry *e = entry("d/chip8/Game A");
    CHECK(e && e->version == 1 && !strcmp(e->target, "chip8") && e->type == TC_CART_DATA);
}

static void test_layers(void) {
    reset();
    uint32_t n = prog("lines", -1, "builtin");
    add_file("lines", buf, n, 1);
    CHECK(tc_store_scan() == 1 && entry("lines")->builtin);
    CHECK(install(prog("lines", -1, "other")) == TC_INSTALL_CONFLICT);
    n = prog("lines", -1, "builtin");
    CHECK(install(n) == TC_INSTALL_SAME && nfiles == 1);
    n = prog("lines", 2, "user v2");
    CHECK(install(n) == TC_INSTALL_REPLACED);
    CHECK(tc_store_scan() == 1);
    const tc_store_entry *e = entry("p/lines");
    CHECK(e && !e->builtin && e->has_builtin && e->version == 2);
    CHECK(tc_store_delete("p/lines") == 0);
    e = entry("lines");
    CHECK(e && e->builtin && e->version == 0 && nfiles == 1);
    CHECK(tc_store_delete("lines") == TC_DELETE_BUILTIN && nfiles == 1);
}

static void test_with_image(void) {
    reset();
    uint32_t n = prog("lines", 1, "image");
    add_file("p/lines", buf, n, TC_STORE_WITH_IMAGE);
    n = prog("chip8", -1, "system");
    add_file("chip8", buf, n, TC_STORE_BUILTIN);
    CHECK(tc_store_scan() == 2);
    const tc_store_entry *e = entry("p/lines");
    CHECK(e && e->builtin == TC_STORE_WITH_IMAGE && !e->has_builtin && e->user_len == e->file_len);
    CHECK(install(prog("lines", 1, "image")) == TC_INSTALL_SAME);
    CHECK(install(prog("lines", 2, "user v2")) == TC_INSTALL_REPLACED);
    e = entry("p/lines");
    CHECK(e && e->builtin == TC_STORE_USER && e->version == 2);
    CHECK(tc_store_delete("p/lines") == 0 && !file_of("p/lines"));
    CHECK(tc_store_scan() == 1);
    CHECK(tc_store_delete("chip8") == TC_DELETE_BUILTIN && file_of("chip8"));
    add_file("p/lines", buf, prog("lines", 1, "image"), TC_STORE_WITH_IMAGE);
    CHECK(tc_store_delete("p/lines") == 0 && !file_of("p/lines"));
}

static void test_delete(void) {
    reset();
    CHECK(install(make(TC_CART_WASM, "CHIP-8", "", "chip8", 0, "prog")) == TC_INSTALL_NEW);
    CHECK(install(data("chip8", "Game A", 0, "a")) == TC_INSTALL_NEW);
    CHECK(install(data("chip8", "Game B", 0, "b")) == TC_INSTALL_NEW);
    CHECK(install(data("other", "Game C", 0, "c")) == TC_INSTALL_NEW);
    CHECK(tc_store_delete("p/nosuch") == TC_DELETE_NOT_FOUND);
    fail_delete = 1;
    CHECK(tc_store_delete("p/chip8") == TC_DELETE_FAILED && file_of("p/chip8"));
    fail_delete = 0;
    CHECK(tc_store_delete("p/chip8") == 2);
    CHECK(!file_of("p/chip8") && file_of("d/chip8/Game A") && file_of("d/chip8/Game B"));
    CHECK(tc_store_delete("d/chip8/Game A") == 0 && tc_store_delete("d/other/Game C") == 0);
    CHECK(tc_store_scan() == 1);
}

static void test_interrupted_write(void) {
    reset();
    uint32_t n1 = prog("g", 1, "version one");
    CHECK(install(n1) == TC_INSTALL_NEW);
    uint8_t one[256];
    memcpy(one, buf, n1);
    fail_put = 1;
    uint32_t n2 = prog("g", 2, "version two");
    CHECK(install(n2) == TC_INSTALL_PUT_FAILED);
    CHECK(file_of("p/g")->len == n1 && !memcmp(file_of("p/g")->data, one, n1));
    CHECK(entry("p/g")->version == 1);
    CHECK(install(prog("fresh", 1, "x")) == TC_INSTALL_PUT_FAILED && tc_store_scan() == 1);
    fail_put = 0;
    CHECK(install(n2 = prog("g", 2, "version two")) == TC_INSTALL_REPLACED);
    CHECK(stored_equals("p/g", n2));
}

static void test_program_lookup(void) {
    reset();
    uint32_t n = make(TC_CART_WASM, "CHIP-8", "", "chip8", 0, "wasm bytes");
    CHECK(install(n) == TC_INSTALL_NEW);
    CHECK(install(data("chip8", "chip8", 0, "data")) == TC_INSTALL_NEW);
    uint32_t len = 0;
    const uint8_t *p = tc_store_program("chip8", &len, NULL);
    CHECK(p && len == n && p[5] == TC_CART_WASM);
    CHECK(tc_store_program("nosuch", &len, NULL) == NULL);
    CHECK(tc_store_program("Game", &len, NULL) == NULL);
}

static void test_history_rows(void) {
    reset();
    uint32_t n = prog("g", 3, "three");
    CHECK(install(n) == TC_INSTALL_NEW);
    uint8_t three[256];
    memcpy(three, buf, n);
    add_file("h/g/3", three, n, 0);
    uint32_t n2 = prog("g", 2, "two");
    add_file("h/g/2", buf, n2, 0);
    CHECK(tc_store_scan() == 3 && entry("p/g")->version == 3);
    CHECK(entry("h/g/2") && entry("h/g/2")->version == 2 && entry("h/g/3")->version == 3 && !strcmp(entry("h/g/2")->id, "g"));
    uint32_t len = 0;
    const uint8_t *p = tc_store_program("g", &len, NULL);
    CHECK(p && len == n && !memcmp(p, three, n));
    CHECK(install(prog("g", 4, "four")) == TC_INSTALL_REPLACED && entry("p/g")->version == 4);
    CHECK(tc_store_delete("h/g/2") == 0 && !file_of("h/g/2") && file_of("p/g"));
    reset();
    for (int v = 1; v <= 60; v++) { char row[20]; snprintf(row, sizeof row, "h/g/%d", v); add_file(row, buf, prog("g", v, "v"), 0); }
    CHECK(tc_store_scan() == 60 && entry("h/g/60")->version == 60);
}

static uint32_t read_fixture(const char *path) {
    FILE *f = fopen(path, "rb");
    uint32_t n = f ? (uint32_t)fread(buf, 1, sizeof buf, f) : 0;
    if (f) fclose(f);
    return n;
}

static void test_blob_carts(void) {
    reset();
    uint32_t n = read_fixture("build/launch/exp_blobs.t9");
    CHECK(n > 0 && install(n) == TC_INSTALL_NEW);
    const tc_store_entry *e = entry("d/expprog/Expansion A");
    CHECK(e && e->type == TC_CART_DATA && (e->flags & TC_CART_FLAG_PACKS));
    n = read_fixture("build/launch/exp_blobs.t9");
    buf[n - 1] ^= 1;
    CHECK(install(n) == TC_INSTALL_BAD_CART);
    n = read_fixture("build/launch/exp_huge.t9");
    CHECK(n > 0 && install(n) == TC_INSTALL_TOO_BIG);
    CHECK(strstr(tc_store_message(), "together") != NULL);
}

static uint8_t pattern(uint32_t i) { uint32_t x = i * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (uint8_t)(x >> 24); }     /* Same byte pattern as in tests/ranged_prog.c and tests/run.sh. */
static uint8_t *ranged_cart(uint32_t body_len, uint32_t *n, int min_engine) {
    uint8_t *body = malloc(body_len), *out = malloc(body_len + 512);
    for (uint32_t i = 0; i < body_len; i++) body[i] = pattern(i);
    spec_t s = {TC_CART_DATA, TC_CART_FLAG_RANGED, 0, (uint16_t)min_engine, "Big ROM", "emu", "", NULL, 0, body, body_len};
    *n = mk_cart(out, &s);
    free(body);
    return out;
}
static uint32_t max_piece, pieces;
static int32_t reader(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) {
    max_piece = n > max_piece ? n : max_piece;
    pieces++;
    memcpy(dst, (const uint8_t *)ctx + off, n);
    return (int32_t)n;
}
static void test_ranged(void) {
    CHECK(tc_board_now()->file_max == 448u * 1024u && tc_board_now()->body_max == 1216u * 1024u);
    static const uint32_t sizes[] = { 768u * 1024u, 1024u * 1024u, 4u << 20 };
    for (int k = 0; k < 3; k++) {
        reset();
        free_bytes = 8u << 20;
        uint32_t n;
        uint8_t *cart = ranged_cart(sizes[k], &n, 1), *data_window = tc_arena_data();
        const uint32_t window = TC_BOARD_MAX_FILE;
        memset(data_window, 0xA5, window);
        uint32_t hl = cart[10] | (uint32_t)cart[11] << 8;
        CHECK(n > tc_board_now()->file_max);
        max_piece = pieces = 0;
        CHECK(tc_cart_install_ranged(cart, hl, n, reader, cart) == TC_INSTALL_NEW);
        CHECK(max_piece > 0 && max_piece <= 65536u && pieces >= sizes[k] / 65536u);
        file_t *f = file_of("d/emu/Big ROM");
        CHECK(f && f->len == n && !memcmp(f->data, cart, n));
        for (uint32_t i = 0; i < window; i++) if (data_window[i] != 0xA5) { CHECK(!"the data window is untouched"); break; }
        const tc_store_entry *e = entry("d/emu/Big ROM");
        CHECK(e && e->file_len == n && (e->flags & TC_CART_FLAG_RANGED) && e->raw_len == sizes[k]);
        CHECK(tc_cart_install_ranged(cart, hl, n, reader, cart) == TC_INSTALL_SAME && puts_done == 1);

        cart[hl + 700000] ^= 1;
        CHECK(tc_cart_install_ranged(cart, hl, n, reader, cart) == TC_INSTALL_BAD_CART && strstr(tc_store_message(), "CRC") && puts_done == 1);
        cart[hl + 700000] ^= 1;
        CHECK(tc_cart_install_ranged(cart, hl, n - 1, reader, cart) == TC_INSTALL_BAD_CART);
        reset();
        free_bytes = 500u * 1024u;
        CHECK(tc_cart_install_ranged(cart, hl, n, reader, cart) == TC_INSTALL_NO_SPACE && !nfiles);
        fail_put = 1; free_bytes = 8u << 20;
        CHECK(tc_cart_install_ranged(cart, hl, n, reader, cart) == TC_INSTALL_PUT_FAILED && !nfiles);
        free(cart);
    }
    reset();
    uint32_t n = prog("hello", 1, "print(1)");
    CHECK(tc_cart_install_ranged(buf, buf[10] | (uint32_t)buf[11] << 8, n, reader, buf) == TC_INSTALL_BAD_CART);
    uint32_t small;
    uint8_t *cart = ranged_cart(5000, &small, 1);
    CHECK(tc_cart_install(cart, small) == TC_INSTALL_NEW && file_of("d/emu/Big ROM") && file_of("d/emu/Big ROM")->len == small);
    free(cart);
}

static void test_aot_part(void) {
    reset();
    free_bytes = 8u << 20;
    FILE *f = fopen("build/aot/cart_aot_big.t9", "rb");
    CHECK(f != NULL);
    if (!f) return;
    uint8_t *cart = malloc(2u << 20);
    uint32_t n = (uint32_t)fread(cart, 1, 2u << 20, f);
    fclose(f);
    tc_cart_info ci;
    CHECK(!tc_cart_parse(cart, n, &ci) && ci.total_len == n && ci.load_len < tc_board_now()->file_max && n > tc_board_now()->pool);
    CHECK(tc_cart_install(cart, ci.load_len) == TC_INSTALL_BAD_CART && !nfiles);
    cart[n - 2] ^= 1;
    CHECK(tc_cart_install(cart, n) == TC_INSTALL_BAD_CART && strstr(tc_store_message(), "CRC") && !nfiles);
    cart[n - 2] ^= 1;
    CHECK(tc_cart_install(cart, n) == TC_INSTALL_NEW && file_of("p/cart_aot_big") && file_of("p/cart_aot_big")->len == n);
    const tc_store_entry *e = entry("p/cart_aot_big");
    CHECK(e && e->file_len == n && e->load_len == ci.load_len);
    uint32_t len = 0;
    const char *key = NULL;
    const uint8_t *p = tc_store_program("cart_aot_big", &len, &key);
    CHECK(p && len == ci.load_len && !memcmp(p, cart, len) && key && !strcmp(key, "p/cart_aot_big"));
    free(cart);
}

int main(void) {
    test_aot_part();
    test_ranged();
    test_blob_carts();
    test_install_basics();
    test_refusals();
    test_quota();
    test_full();
    test_versions();
    test_data_identity();
    test_layers();
    test_with_image();
    test_delete();
    test_interrupted_write();
    test_program_lookup();
    test_history_rows();
    printf(cart_failures ? "test_store: %d FAILED\n" : "test_store: all passed\n", cart_failures);
    return cart_failures != 0;
}
