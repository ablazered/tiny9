#include "run_host.h"
#include "hib.h"

static int taken;
static void take_request(void) { taken = tc_hibernate_requested(); }

static void frames(uint32_t n) {
    static uint32_t t;
    for (uint32_t i = 0; i < n; i++) tc_advance(t += 34);
}

static void lua_case(const char *src, int expect_errors, int expect_logs) {
    release();
    tc_set_scale(1);
    CHECK_EQ(tc_run_lua(src, (uint32_t)strlen(src)), 0);
    frames(3);
    CHECK_EQ(tc_hibernate_requested(), 0);
    const uint32_t before = tc_lua_heap_used();
    const int errors = tc_p8_soft_error_count();
    tc_hibernate_request();
    capture(take_request);
    CHECK_EQ(taken, 1);
    CHECK_EQ(occurrences("[tiny9] slept\n"), expect_logs);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(tc_p8_soft_error_count() - errors, expect_errors);
    CHECK(tc_lua_heap_used() + 20000 < before);
    capture(take_request);
    CHECK_EQ(taken, 0);
    CHECK_EQ(occurrences("slept"), 0);
    frames(2);
    CHECK(tc_run_error() == NULL);
}

static const uint8_t wasm_types[] = { 2, 0x60, 2, 0x7f, 0x7f, 0, 0x60, 0, 0 }, wasm_imports[] = { 1, 3, 'e', 'n', 'v', 6, 'p', 'r', 'i', 'n', 't', 'h', 0, 0 };
static const uint8_t wasm_mem[] = { 1, 0, 1 }, wasm_data[] = { 1, 0, 0x41, 16, 0x0b, 5, 's', 'l', 'e', 'p', 't' };

/* sleep_type 1 is () -> () and 0 is (i32, i32) -> (). code is a function body without the local declarations and the final end. */
static uint32_t sleep_module(uint8_t *out, const uint8_t *code, uint32_t len, int sleep_type) {
    const uint8_t funcs[] = { 4, 1, 1, 1, (uint8_t)sleep_type };
    static const uint8_t exports[] = { 4, 4, 'i', 'n', 'i', 't', 0, 1, 6, 'u', 'p', 'd', 'a', 't', 'e', 0, 2, 4, 'd', 'r', 'a', 'w', 0, 3, 5, 's', 'l', 'e', 'e', 'p', 0, 4 };
    uint8_t body[64] = { 4, 2, 0, 0x0b, 2, 0, 0x0b, 2, 0, 0x0b, (uint8_t)(len + 2), 0 };
    memcpy(body + 12, code, len);
    body[12 + len] = 0x0b;
    uint32_t o = 8;
    memcpy(out, "\0asm\1\0\0\0", 8);
    o += section(out + o, 1, wasm_types, sizeof wasm_types);
    o += section(out + o, 2, wasm_imports, sizeof wasm_imports);
    o += section(out + o, 3, funcs, sizeof funcs);
    o += section(out + o, 5, wasm_mem, sizeof wasm_mem);
    o += section(out + o, 7, exports, sizeof exports);
    o += section(out + o, 10, body, 13 + len);
    o += section(out + o, 11, wasm_data, sizeof wasm_data);
    return o;
}

static void wasm_case(const uint8_t *bin, uint32_t len, int expect_logs, int expect_error) {
    tc_set_scale(1);
    CHECK_EQ(tc_run_wasm(bin, len), 0);
    frames(3);
    capture(take_request);
    CHECK_EQ(taken, 0);
    CHECK_EQ(occurrences("slept"), 0);
    tc_hibernate_request();
    capture(take_request);
    CHECK_EQ(taken, 1);
    CHECK_EQ(occurrences("[tiny9] slept\n"), expect_logs);
    CHECK_EQ(tc_run_error() != NULL, expect_error);
    capture(take_request);
    CHECK_EQ(taken, 0);
    CHECK_EQ(occurrences("slept"), 0);
}

void test_sleep(void) {
    lua_case("big = {} for i = 1, 4000 do big[i] = {i, i} end\n"
             "function _sleep() big = nil printh('slept') end\n"
             "function _update() end function _draw() cls(0) end", 0, 1);
    lua_case("big = {} for i = 1, 4000 do big[i] = {i, i} end\n"
             "function _sleep() big = nil printh('slept') error('boom') end\n"
             "function _update() end function _draw() cls(0) end", 1, 1);
    lua_case("big = {} for i = 1, 4000 do big[i] = {i, i} end big = nil\n"
             "function _update() end function _draw() cls(0) end", 0, 0);

    static uint8_t m[512];
    static const uint8_t say[] = { 0x41, 16, 0x41, 5, 0x10, 0 }, spin[] = { 0x03, 0x40, 0x0c, 0x00, 0x0b }, nop[] = { 0x01 };
    uint32_t len = sleep_module(m, say, sizeof say, 1);
    wasm_case(m, len, 1, 0);
    len = sleep_module(m, spin, sizeof spin, 1);
    wasm_case(m, len, 0, 1);
    CHECK(error_has("time budget"));
    len = sleep_module(m, nop, sizeof nop, 0);
    wasm_case(m, len, 0, 0);
    static uint8_t plain[256];
    wasm_body n = { nop, 1 };
    len = wasm_module(plain, (wasm_body[]){ n, n, n }, 3, 0);
    wasm_case(plain, len, 0, 0);
}
