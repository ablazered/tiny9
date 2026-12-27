#include <stdlib.h>
#include "run_host.h"

static uint32_t leb(uint8_t *o, uint32_t v) {
    uint32_t n = 0;
    do { uint8_t b = v & 0x7f; v >>= 7; o[n++] = (uint8_t)(b | (v ? 0x80 : 0)); } while (v);
    return n;
}

uint32_t section(uint8_t *o, int id, const uint8_t *body, uint32_t len) {
    uint32_t n = 0;
    o[n++] = (uint8_t)id;
    n += leb(o + n, len);
    memcpy(o + n, body, len);
    return n + len;
}

int wasm_memory_max;                                  /* In pages. */
int wasm_memory_min = 1;

uint32_t wasm_module(uint8_t *out, const wasm_body *bodies, int n, int import_nosuch) {
    static uint8_t tmp[1 << 16];
    uint32_t o = 0, t;
    memcpy(out, "\0asm\1\0\0\0", 8);
    o = 8;
    o += section(out + o, 1, (const uint8_t *)"\1\x60\0\0", 4);
    if (import_nosuch) o += section(out + o, 2, (const uint8_t *)"\1\3env\6nosuch\0\0", 14);
    t = 0;
    tmp[t++] = (uint8_t)n;
    memset(tmp + t, 0, (size_t)n);
    o += section(out + o, 3, tmp, t + (uint32_t)n);
    if (wasm_memory_max) o += section(out + o, 5, (const uint8_t[]){ 1, 1, (uint8_t)wasm_memory_min, (uint8_t)wasm_memory_max }, 4);
    t = 0;
    tmp[t++] = 3;
    static const char *const names[3] = { "init", "update", "draw" };
    for (int i = 0; i < 3; i++) {
        tmp[t++] = (uint8_t)strlen(names[i]);
        memcpy(tmp + t, names[i], strlen(names[i]));
        t += (uint32_t)strlen(names[i]);
        tmp[t++] = 0;
        tmp[t++] = (uint8_t)(i + import_nosuch);
    }
    o += section(out + o, 7, tmp, t);
    if (n == 4) {
        tmp[0] = (uint8_t)(3 + import_nosuch);
        o += section(out + o, 8, tmp, 1);
    }
    t = leb(tmp, (uint32_t)n);
    for (int i = 0; i < n; i++) {
        t += leb(tmp + t, bodies[i].len + 2);
        tmp[t++] = 0;
        memcpy(tmp + t, bodies[i].code, bodies[i].len);
        t += bodies[i].len;
        tmp[t++] = 0x0b;
    }
    o += section(out + o, 10, tmp, t);
    return o;
}

int wasm_fails(const uint8_t *bin, uint32_t len) {
    tc_set_scale(1);
    if (tc_run_wasm(bin, len) == 0)
        for (uint32_t now = 0; now < 100 && !tc_run_error(); now += 17) tc_advance(now);
    return tc_run_error() != NULL;
}

static int module_fails(const wasm_body *b, int n, int import) {
    static uint8_t m[1 << 17];
    return wasm_fails(m, wasm_module(m, b, n, import));
}

static uint8_t log_module[256];
static uint32_t log_module_len;

static void run_log_module(void) { wasm_fails(log_module, log_module_len); }

static void build_log_module(void) {
    static const uint8_t types[] = { 2, 0x60, 2, 0x7f, 0x7f, 0, 0x60, 0, 0 }, imports[] = { 1, 3, 'e', 'n', 'v', 6, 'p', 'r', 'i', 'n', 't', 'h', 0, 0 }, funcs[] = { 3, 1, 1, 1 }, mem[] = { 1, 0, 1 };
    static const uint8_t exports[] = { 3, 4, 'i', 'n', 'i', 't', 0, 1, 6, 'u', 'p', 'd', 'a', 't', 'e', 0, 2, 4, 'd', 'r', 'a', 'w', 0, 3 };
    static const uint8_t code[] = { 3, 8, 0, 0x41, 16, 0x41, 10, 0x10, 0, 0x0b, 2, 0, 0x0b, 2, 0, 0x0b };   /* Address 16, not 0: wasm3 treats address 0 as a null pointer. */
    static const uint8_t data[] = { 1, 0, 0x41, 16, 0x0b, 10, 'l', 'o', 'g', ' ', 'f', 'r', 'o', 'm', ' ', 'c' };
    uint32_t o = 8;
    memcpy(log_module, "\0asm\1\0\0\0", 8);
    o += section(log_module + o, 1, types, sizeof types);
    o += section(log_module + o, 2, imports, sizeof imports);
    o += section(log_module + o, 3, funcs, sizeof funcs);
    o += section(log_module + o, 5, mem, sizeof mem);
    o += section(log_module + o, 7, exports, sizeof exports);
    o += section(log_module + o, 10, code, sizeof code);
    o += section(log_module + o, 11, data, sizeof data);
    log_module_len = o;
}

/* why is a part of the expected error message, or NULL for a valid module. The module has only () -> () functions and one memory page. */
static void test_checked(void) {
    static const struct { const char *code; int len; const char *why; } cases[] = {
#define C(code, why) { code, sizeof code - 1, why }
        C("\x6a", "operand missing"), C("\x41\1\x6a\x1a", "operand missing"), C("\x41\1\x43\0\0\0\0\x6a\x1a", "another type"), C("\x42\1\xa8\x1a", "another type"),
        C("\x41\1", "operands left"), C("\x02\x7f\x0b\x1a", "operand missing"), C("\x02\x40\x41\1\x0b", "operands left"), C("\x41\1\x02\x40\x1a\x0b", "operand missing"),
        C("\x41\1\x04\x7f\x41\1\x0b\x1a", "without else"), C("\x02\x40\x05\x0b", "else without if"), C("\x0c\1", "branch to a block"), C("\x02\x7f\x0c\0\x0b\x1a", "operand missing"),
        C("\x02\x40\x02\x7f\x41\1\x41\1\x0e\1\0\1\x0b\x1a\x0b", "labels of a branch table"), C("\x41\0\x0e\xff\xff\xff\xff\x0f", "more items than bytes"),
        C("\x20\0\x1a", "local that does not exist"), C("\x23\0\x1a", "global that does not exist"), C("\x10\x7f", "call of a function"), C("\x41\0\x11\0\0", "table that does not exist"),
        C("\x41\0\x28\3\0\x1a", "alignment"), C("\x41\0\x28\2\xff\xff\xff\xff\x7f\x1a", "out of range"), C("\x41\0\x28\2\x80\x80\x80\x80\x80\0\x1a", "too long"),
        C("\x02\0\x0b", "parameters or several results"), C("\x06", "unknown instruction"), C("\xfc\x08\0\0", "unknown instruction"), C("\xfd\0", "unknown instruction"), C("\x0b\1", "after the end"), C("\x43\0", "ends too early"),
        C("\x02\x40\x0c\0\x6a\x1a\x0b", NULL), C("\x02\x7f\x41\5\x0c\0\x1b\x0b\x1a", NULL), C("\x02\x40\0\x43\0\0\0\0\x6a\x0b", "another type"),
        C("\x41\0\x28\2\0\x1a\x02\x7d\x41\1\x43\0\0\0\0\x0c\0\x0b\x1a", NULL),
#undef C
    };
    const wasm_body N = { (const uint8_t *)"\1", 1 };
    wasm_memory_max = 1;
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
        const int failed = module_fails((wasm_body[]){ { (const uint8_t *)cases[i].code, (uint32_t)cases[i].len }, N, N }, 3, 0);
        if (failed != !!cases[i].why || (failed && cases[i].why && !error_has(cases[i].why))) printf("  case %u: %s\n", i, failed ? tc_run_error() : "accepted");
        CHECK_EQ(failed, !!cases[i].why);
        if (failed && cases[i].why) CHECK(error_has(cases[i].why));
    }
    static uint8_t m[1 << 17];
    const uint32_t len = wasm_module(m, (wasm_body[]){ N, N, N }, 3, 1);
    for (uint32_t n = 0; n < len; n++) { uint8_t *cut = malloc(n ? n : 1); memcpy(cut, m, n); CHECK(wasm_fails(cut, n)); free(cut); }
    wasm_memory_max = 0;
}

void test_wasm_limits(void) {
    static const uint8_t nop[] = { 0x01 }, spin[] = { 0x03, 0x40, 0x0c, 0x00, 0x0b }, recurse[] = { 0x10, 0x01 };
    static const uint8_t spin_if[] = { 0x03, 0x40, 0x41, 0x01, 0x0d, 0x00, 0x0b };
    static const uint8_t calls_missing[] = { 0x10, 0x00 };
    const wasm_body N = { nop, 1 };

    CHECK(!module_fails((wasm_body[]){ N, N, N }, 3, 0));
    CHECK(module_fails((wasm_body[]){ N, { spin, sizeof spin }, N }, 3, 0));
    CHECK(error_has("time budget"));
    CHECK(module_fails((wasm_body[]){ N, { spin_if, sizeof spin_if }, N }, 3, 0));
    CHECK(error_has("time budget"));
    CHECK(module_fails((wasm_body[]){ N, { recurse, sizeof recurse }, N }, 3, 0));
    CHECK(module_fails((wasm_body[]){ N, N, { spin, sizeof spin } }, 3, 0));
    CHECK(module_fails((wasm_body[]){ N, N, N, { spin, sizeof spin } }, 4, 0));
    CHECK(error_has("time budget"));
    CHECK(!module_fails((wasm_body[]){ N, N, N, N }, 4, 0));

    static const uint8_t accepted[] = {
        0x41, 0x80, 0x01, 0xC0, 0x41, 0x80, 0x7f, 0x47, 0x04, 0x40, 0x00, 0x0b,                                          /* i32.extend8_s(128) != -128 */
        0x43, 0xF9, 0x02, 0x15, 0x50, 0xFC, 0x00, 0x41, 0xff, 0xff, 0xff, 0xff, 0x07, 0x47, 0x04, 0x40, 0x00, 0x0b,      /* i32.trunc_sat_f32_s(1e10) != 2147483647 */
        0x41, 0x10, 0x41, 0xAB, 0x01, 0x41, 0x08, 0xFC, 0x0B, 0x00, 0x41, 0x20, 0x41, 0x10, 0x41, 0x08, 0xFC, 0x0A, 0x00, 0x00,   /* memory.fill(16, 171, 8), memory.copy(32, 16, 8) */
        0x41, 0x27, 0x2D, 0x00, 0x00, 0x41, 0xAB, 0x01, 0x47, 0x04, 0x40, 0x00, 0x0b };
    wasm_memory_max = 1;
    CHECK(!module_fails((wasm_body[]){ { accepted, sizeof accepted }, N, N }, 3, 0));
    wasm_memory_max = 0;

    static const uint8_t grow[] = { 0x41, 0x1b, 0x40, 0x00, 0x41, 0x7f, 0x46, 0x04, 0x40, 0x00, 0x0b,
                                    0x41, 0x01, 0x40, 0x00, 0x41, 0x7f, 0x47, 0x04, 0x40, 0x00, 0x0b };
    const uint32_t cap = tc_lua_mem_cap;
    tc_lua_mem_cap = 28u * 65536u;
    wasm_memory_max = 32;
    CHECK(!module_fails((wasm_body[]){ { grow, sizeof grow }, N, N }, 3, 0));
    wasm_memory_max = 0;
    tc_lua_mem_cap = cap;

    static const uint8_t grow_heap[] = { 0x41, 0x28, 0x40, 0x00, 0x41, 0x7f, 0x46, 0x04, 0x40, 0x00, 0x0b,
                                         0x41, 0x01, 0x40, 0x00, 0x41, 0x7f, 0x47, 0x04, 0x40, 0x00, 0x0b };
    tc_lua_mem_cap = 2624u * 1024u;
    wasm_memory_max = 64;
    CHECK(!module_fails((wasm_body[]){ { grow_heap, sizeof grow_heap }, N, N }, 3, 0));
    wasm_memory_min = 41;
    wasm_memory_max = 41;
    CHECK(!module_fails((wasm_body[]){ N, N, N }, 3, 0));
    wasm_memory_min = 42;
    wasm_memory_max = 42;
    CHECK(module_fails((wasm_body[]){ N, N, N }, 3, 0));
    CHECK(error_has("over the board's budget"));
    wasm_memory_min = 1;
    wasm_memory_max = 0;
    tc_lua_mem_cap = cap;

    /* A refused memory.grow leaving the memory as it is, also for a page count that wraps the sum, is from upstream #498. */
    static const uint8_t grow_wrap[] = { 0x41, 0x7f, 0x40, 0x00, 0x41, 0x7f, 0x47, 0x04, 0x40, 0x00, 0x0b,
                                         0x3f, 0x00, 0x41, 0x02, 0x47, 0x04, 0x40, 0x00, 0x0b };
    wasm_memory_min = 2; wasm_memory_max = 4;
    CHECK(!module_fails((wasm_body[]){ { grow_wrap, sizeof grow_wrap }, N, N }, 3, 0));
    wasm_memory_min = 1; wasm_memory_max = 0;
    test_checked();

    build_log_module();
    capture(run_log_module);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(occurrences("[tiny9] log from c\n"), 1);

    CHECK(module_fails((wasm_body[]){ { calls_missing, sizeof calls_missing }, N, N }, 3, 1));
    CHECK(error_has("cannot be used"));
    CHECK(error_has("missing") || error_has("lookup") || error_has("import"));

    static const uint8_t calls_draw[] = { 0x10, 0x02 }, trap[] = { 0x00 };
    CHECK(module_fails((wasm_body[]){ N, { calls_draw, sizeof calls_draw }, { trap, sizeof trap } }, 3, 0));
    CHECK(error_has("called from"));

    static uint8_t deep[60000];
    for (const int *d = (const int[]){ 100, 200, 300, 1000, 20000, 0 }; *d; d++) {
        int depth = *d;
        for (int i = 0; i < depth; i++) { deep[2 * i] = 0x02; deep[2 * i + 1] = 0x40; deep[2 * depth + i] = 0x0b; }
        wasm_body body = { deep, (uint32_t)(3 * depth) };
        int fails = module_fails((wasm_body[]){ N, body, N }, 3, 0);
        printf("nesting %d: %s\n", depth, fails ? tc_run_error() : "ok");
        CHECK_EQ(fails, depth > 250);
        if (depth > 250) CHECK(error_has("nested too deeply"));
    }

    static uint8_t big[600000];
    CHECK_EQ(tc_run_wasm(big, sizeof big), -1);
    CHECK(error_has("512 KB"));
    CHECK_EQ(tc_run_wasm(big, 200000), -1);
    CHECK(!error_has("512 KB"));
}
