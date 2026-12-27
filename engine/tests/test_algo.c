#include <math.h>
#include <stdlib.h>
#include "run_host.h"
#include "cart.h"
#include "wasm3.h"

extern int32_t m3_fuel;
uint32_t det_noise(uint32_t seed, int32_t octaves, int32_t falloff, int32_t x, int32_t y, int32_t z);
uint32_t det_ray(uint32_t seed, uint32_t x, uint32_t y, uint32_t dx, uint32_t dy, uint32_t maxd);
uint32_t det_ray_float(int32_t which);
void test_algo_cost(void);
void test_rnd(void);
void test_math(void);
void test_algo_box(void);
void test_geom(void);
void test_xform(void);
void test_sort(void);
void test_dlist(void);

static const char *program;

static void run_program(void) {
    run(program);
    step(0, 40);
}

static void test_checks(void) {
    uint32_t a, b, c, d;
    const char *va = (const char *)slurp("build/algo/vectors.lua", &a), *vb = (const char *)slurp("tests/algo_checks_basic.lua", &b),
               *vc = (const char *)slurp("tests/algo_checks_grid.lua", &c), *vd = (const char *)slurp("tests/algo_checks_bulk.lua", &d);
    char *all = malloc((size_t)a + b + c + d + 6);
    memcpy(all, va, a); all[a] = '\n';
    memcpy(all + a + 1, vb, b); all[a + 1 + b] = '\n';
    memcpy(all + a + b + 2, vd, d); all[a + b + d + 2] = '\n';
    memcpy(all + a + b + d + 3, vc, c); all[a + b + c + d + 3] = 0;
    program = all;
    const uint32_t board_heap = tc_lua_mem_cap;
    tc_lua_mem_cap = 16u << 20;
    capture(run_program);
    tc_lua_mem_cap = board_heap;
    if (strstr(console, "error in") || tc_run_error()) printf("%s%s\n", tc_run_error() ? tc_run_error() : "", console);
    CHECK(!strstr(console, "error in") && !tc_run_error());
    CHECK_EQ((int)slot(1), 1);
    printf("test_algo: %d checks of algo_checks_*.lua passed\n", (int)slot(0));
    CHECK((int)slot(0) > 3000);
    free(all);
}

static uint32_t rng_state = 12345;
static uint32_t rng(void) { rng_state = rng_state * 1664525u + 1013904223u; return rng_state >> 8; }
static uint32_t float_bits(float f) { uint32_t b; memcpy(&b, &f, 4); return b; }

static void test_wasm_identical(void) {
    uint32_t len;
    const uint8_t *bin = slurp("build/algo/det.wasm", &len);
    IM3Environment env = m3_NewEnvironment();
    IM3Runtime rt = m3_NewRuntime(env, 64 * 1024, NULL);
    IM3Module mod;
    IM3Function noise_fn, ray_fn, float_fn;
    M3Result r = m3_ParseModule(env, &mod, bin, len);
    if (!r) r = m3_LoadModule(rt, mod);
    if (r) printf("  det.wasm: %s\n", r);
    CHECK(!r);
    if (r) return;
    CHECK(!m3_FindFunction(&noise_fn, rt, "det_noise") && !m3_FindFunction(&ray_fn, rt, "det_ray") && !m3_FindFunction(&float_fn, rt, "det_ray_float"));
    int noise_bad = 0, ray_bad = 0, hits = 0;
    for (int i = 0; i < 6000; i++) {
        uint32_t seed = rng() * 7, oct = 1 + rng() % 8, fall = 16384 + rng() % 49152, x = rng() % (1 << 22), y = rng() % (1 << 22), z = rng() % (1 << 22);
        uint32_t a = det_noise(seed, (int32_t)oct, (int32_t)fall, (int32_t)x, (int32_t)y, (int32_t)z), b = 0xFFFFFFFFu;
        m3_fuel = 1000000;
        const void *ret[1] = {&b};
        if (m3_CallV(noise_fn, seed, oct, fall, x, y, z) || m3_GetResults(noise_fn, 1, ret)) b = 0xFFFFFFFEu;
        noise_bad += a != b;
    }
    for (int i = 0; i < 20000; i++) {
        uint32_t seed = rng(), xb = float_bits((float)(rng() % 15000) / 1000.0f + 0.01f), yb = float_bits((float)(rng() % 15000) / 1000.0f + 0.01f);
        uint32_t dxb = float_bits((float)((int)(rng() % 2001) - 1000) / 137.0f), dyb = float_bits((float)((int)(rng() % 2001) - 1000) / 91.0f);
        uint32_t mb = float_bits(i % 3 ? 1e30f : 9.5f);
        uint32_t a = det_ray(seed, xb, yb, dxb, dyb, mb), b = 0xFFFFFFFFu, fd = 0, fu = 0, fa = 0, fb = 0;
        m3_fuel = 1000000;
        const void *ret[1] = {&b}, *rf[1] = {&fd};
        if (m3_CallV(ray_fn, seed, xb, yb, dxb, dyb, mb) || m3_GetResults(ray_fn, 1, ret)) b = 0xFFFFFFFEu;
        if (a != b) { ray_bad++; continue; }
        if (!a) continue;
        hits++;
        fa = det_ray_float(0); fb = det_ray_float(1);
        m3_fuel = 1000000;
        rf[0] = &fd;
        if (m3_CallV(float_fn, 0) || m3_GetResults(float_fn, 1, rf)) fd = 0xFFFFFFFEu;
        fu = 0; rf[0] = &fu;
        if (m3_CallV(float_fn, 1) || m3_GetResults(float_fn, 1, rf)) fu = 0xFFFFFFFEu;
        ray_bad += fa != fd || fb != fu;
    }
    CHECK_EQ(noise_bad, 0);
    CHECK_EQ(ray_bad, 0);
    CHECK(hits > 5000);
    printf("test_algo: noise (6000 values) and raycast (20000 rays, %d hits: cell, side, distance and u as float bits) identical natively and as wasm32\n", hits);
    m3_FreeRuntime(rt);
    m3_FreeEnvironment(env);
}

static void test_blob_equal(void) {
    static const uint8_t bytes[4] = {1, 2, 3, 4};
    tc_blob_table t = {.count = 1};
    t.blob[0] = (tc_blob){(const uint8_t *)"seq", 3, 0, 4};
    static const char src[] =
        "local b = data('seq') local a = array(4, 'u8') a:copy(b)\n"
        "dset(0, a:equal(b) and 1 or 0)\n"
        "a[3] = 9 dset(1, a:equal(b) and 0 or 1) dset(2, a:equal(b, 0, 0, 3) and 1 or 0)\n"
        "dset(3, array(2, 'i32'):equal(b, 1, 0, 2) and 0 or 1) dset(4, array(4, 'i16'):equal(b) and 0 or 1)\n"
        "function _draw() end\n";
    release();
    CHECK_EQ(tc_run_lua_data(src, sizeof src - 1, bytes, &t), 0);
    CHECK(tc_run_error() == NULL);
    for (int k = 0; k < 5; k++) CHECK_EQ((int)slot(k), 1);
}

void test_algo(void) {
    test_checks();
    test_blob_equal();
    test_wasm_identical();
    test_algo_cost();
    test_algo_box();
    test_geom();
    test_xform();
    test_sort();
    test_math();
    test_dlist();
    test_rnd();
}
