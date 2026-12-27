/* Tests the "like the chip" mode: the fixed-step timer follows the modeled frame cost. */
#include "chip_harness.h"
#include "gfx_cost.h"

static int frames_in(int mode, uint32_t ops, int fps, uint32_t ms_total) {
    tc_chip_set_mode(mode);
    work_ops = ops;
    updates = draws = 0;
    restart(&work_prog);
    tc_set_fps(fps);
    now = 1000;
    for (uint32_t t = 0; t <= ms_total; t++) tc_advance(1000 + t);
    CHECK(mode != TC_CHIP_ENFORCE || draws == updates);
    return updates;
}

static uint32_t ops_for(uint32_t us) { return (uint32_t)((uint64_t)us * 1000 / tc_chip_coeff_ns(TC_CHIP_LUA)); }

void test_chip_enforce(void) {
    uint32_t present = us_of(tc_phys_bytes() / TC_PRESENT_COPY_DIV, TC_CHIP_PRESENT) + us_of(1, TC_CHIP_FRAME), big = ops_for(40600 - present);
    uint32_t cost = us_of(big, TC_CHIP_LUA) + present;
    CHECK(cost > 40000 && cost < 41200);
    CHECK_EQ(frames_in(TC_CHIP_OFF, big, 60, 10000), 601);
    CHECK_EQ(frames_in(TC_CHIP_SHOW, big, 60, 10000), 601);
    CHECK_EQ(tc_chip_frame_cost().total_us, cost);
    int frames = frames_in(TC_CHIP_ENFORCE, big, 60, 10000);
    CHECK_EQ(frames, 10000000 / (int)cost + 1);
    CHECK_EQ(frames_in(TC_CHIP_ENFORCE, big, 30, 10000), 10000000 / (int)cost + 1);
    CHECK_EQ(frames_in(TC_CHIP_ENFORCE, ops_for(10000), 60, 10000), 601);
    CHECK_EQ(frames_in(TC_CHIP_ENFORCE, 0, 30, 10000), 301);
    uint32_t mid = ops_for(19600 - present), cost2 = us_of(mid, TC_CHIP_LUA) + present;
    CHECK(cost2 > 19000 && cost2 < 20200);
    CHECK_EQ(frames_in(TC_CHIP_ENFORCE, mid, 60, 10000), 10000000 / (int)cost2 + 1);

    CHECK_EQ(frames_in(TC_CHIP_ENFORCE, 0, 50, 10000), 501);
    uint32_t fit = ops_for(19000 - present), over = ops_for(21000 - present), cost_over = us_of(over, TC_CHIP_LUA) + present;
    CHECK(us_of(fit, TC_CHIP_LUA) + present < 20000 && cost_over > 20000);
    CHECK_EQ(frames_in(TC_CHIP_ENFORCE, fit, 50, 10000), 501);
    CHECK_EQ(frames_in(TC_CHIP_ENFORCE, over, 50, 10000), 10000000 / (int)cost_over + 1);

    tc_chip_set_mode(TC_CHIP_ENFORCE);
    work_ops = big;
    updates = 0;
    restart(&work_prog);
    for (uint32_t t = 0; t <= 10000; t += 17) tc_advance(1000 + t);
    CHECK_EQ(updates, 9996000 / (int)cost + 1);
    tc_chip_set_mode(TC_CHIP_OFF);
}
