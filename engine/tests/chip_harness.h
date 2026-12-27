#ifndef CHIP_HARNESS_H
#define CHIP_HARNESS_H
#include "test.h"
#include "run.h"
#include "tc_state.h"
#define H_UNUSED __attribute__((unused))

static H_UNUSED uint32_t now;
static H_UNUSED int step(uint32_t ms) { now += ms; return tc_advance(now); }
static H_UNUSED void restart(const tc_program *p) { tc_set_buttons(0); tc_input_latch(); tc_run(p); now = 1000; }

static H_UNUSED uint32_t work_ops;
static H_UNUSED int updates, draws;
static H_UNUSED void w_update(void) { updates++; tc_chip_acc.lua_ops += work_ops; }
static H_UNUSED void w_draw(void) { draws++; }
static H_UNUSED const tc_program work_prog = { NULL, w_update, w_draw };

static H_UNUSED uint32_t us_of(uint32_t units, int kind) { return (uint32_t)(((uint64_t)units * tc_chip_coeff_ns(kind) + 500) / 1000); }
void test_chip_enforce(void);
void test_chip_panel(void);
#endif
