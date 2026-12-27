/* Tests which host tables a cart's machine code accepts (the entry the firmware's loader calls). */
#include <stdio.h>
#include "../aot/tc_aot.h"

typedef struct { int unused; } w2c_prog;
static const tc_aot_host *H;
static w2c_prog inst, env;
static uint32_t fuel;
static tc_aot_prog prog;
static int started;
static void wasm2c_prog_instantiate(w2c_prog *i, w2c_prog *e) { (void)i; (void)e; started++; }
static uint32_t *w2c_prog_0x5F_fuel(w2c_prog *i) { (void)i; return &fuel; }
#include "../aot/glue_entry.c"

static int opens(uint32_t abi, uint32_t count) {
    tc_aot_host h = { .abi = abi, .api_count = count };
    void *box[2] = { &h, NULL };
    started = 0;
    tc_aot_entry(0, (char **)box);
    return box[1] == (void *)&prog && started == 1 && H == &h;
}

int main(void) {
    int bad = 0;
    if (!opens(TC_AOT_ABI, TC_AOT_API_COUNT)) { bad++; puts("FAIL: the table the cart was built for is refused"); }
    if (!opens(TC_AOT_ABI, TC_AOT_API_COUNT + 1)) { bad++; puts("FAIL: a longer table (a later engine) is refused"); }
    if (opens(TC_AOT_ABI, TC_AOT_API_COUNT - 1)) { bad++; puts("FAIL: a shorter table is accepted"); }
    if (opens(TC_AOT_ABI + 1, TC_AOT_API_COUNT)) { bad++; puts("FAIL: another ABI is accepted"); }
    if (!bad) puts("test_aot_entry: all passed");
    return bad != 0;
}
