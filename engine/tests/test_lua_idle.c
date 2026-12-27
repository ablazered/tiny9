#include "run_host.h"

static uint64_t fake_us;
uint64_t tc_host_now_us(void) { return fake_us += 20; }

static const char prog[] = "function _init() keep = {} for i = 1, 3000 do keep[i] = {i} end end "
                           "function _update() for i = 1, 300 do local t = {i, i + 1} end end function _draw() end";

static uint32_t run_frames(int idle, uint32_t *most, uint32_t *total) {
    CHECK_EQ(tc_run_lua(prog, sizeof prog - 1), 0);
    *most = *total = 0;
    for (uint32_t i = 0, now = 0; i < 600; i++) {
        now += 17;
        tc_advance(now);
        if (!idle) continue;
        const uint32_t n = tc_idle();
        if (n > *most) *most = n;
        *total += n;
    }
    return tc_lua_heap_peak();
}

void test_lua_idle(void) {
    uint32_t most, total;
    const uint32_t alone = run_frames(0, &most, &total);
    tc_lua_collect();
    const uint32_t live = tc_lua_heap_used();
    const uint32_t with = run_frames(1, &most, &total);
    CHECK(alone > live + live * 4 / 10);
    CHECK(alone < live + live * 7 / 10);
    CHECK(with < alone);
    CHECK(total > 0);
    CHECK(most <= TC_GC_IDLE_STEPS_MAX);

    CHECK_EQ(tc_run_lua(prog, sizeof prog - 1), 0);
    for (uint32_t i = 0, now = 0; i < 100; i++) {
        now += 17;
        tc_advance(now);
        fake_us += 1000000;
        CHECK_EQ(tc_idle(), 0);
    }
}

static const char busy_prog[] = "function _init() keep = {} for i = 1, 20000 do keep[i] = {i, i} end end "
                                "function _update() for i = 1, 600 do local t = {i, i + 1, i + 2} end end function _draw() end";

void test_lua_busy(void) {
    const uint32_t cap = tc_lua_mem_cap;
    tc_lua_mem_cap = 16u << 20;
    CHECK_EQ(tc_run_lua(busy_prog, sizeof busy_prog - 1), 0);
    tc_lua_collect();
    const uint32_t live = tc_lua_heap_used();
    CHECK(live > 1400u * 1024);
    for (uint32_t i = 0, now = 0; i < 600; i++) {
        now += 17;
        tc_advance(now);
    }
    CHECK(tc_lua_heap_peak() < live + live * 6 / 10);
    tc_lua_mem_cap = cap;
}
