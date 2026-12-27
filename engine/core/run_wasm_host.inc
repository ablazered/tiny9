/* Weak hooks for a host (the web page) that runs the module instead of wasm3. Load returns 0 (not taken), 1 (taken) or 2 (taken, emulated). */
__attribute__((weak)) int tc_host_wasm_load(const uint8_t *bin, uint32_t len, int traits, uint32_t heap_bytes) { (void)bin; (void)len; (void)traits; (void)heap_bytes; return 0; }
__attribute__((weak)) int tc_host_wasm_call(int what) { (void)what; return 0; }            /* what: 0 init, 1 update, 2 draw, 3 sleep. The sleep export is optional. */
__attribute__((weak)) int tc_host_wasm_data(const uint8_t *body, uint32_t len, int file_kind) { (void)body; (void)len; (void)file_kind; return 0; }   /* Returns 0, a positive refusal code or a TC_DATA_* code. */
__attribute__((weak)) void tc_host_wasm_unload(void) {}
__attribute__((weak)) uint32_t tc_host_wasm_memory(void) { return 0; }
__attribute__((weak)) void tc_host_wasm_memory_limit(uint32_t bytes) { (void)bytes; }
__attribute__((weak)) int tc_host_wasm_fast(int native) { return native; }                /* has("fast"): true for machine code on a board. True on the web page if the browser compiles the program or the chip is not modeled. */

static int native;
static int traits_next;
void tc_run_wasm_traits(int traits) { traits_next = traits; }

static void nat_init(void) { tc_host_wasm_call(0); }
static void nat_update(void) {
    if (tc_run_error()) tc_run_error_update();
    else {
        tc_timer_tick();
        tc_host_wasm_call(1);
    }
}
static void nat_draw(void) {
    if (!tc_run_error()) tc_host_wasm_call(2);
    if (tc_run_error()) tc_run_draw_error();
}
static void nat_sleep(void) { if (!tc_run_error()) tc_host_wasm_call(3); }
static const tc_program native_program = { nat_init, nat_update, nat_draw };

/* bin is NULL when the module is not in memory. In that case, the host can run only the machine code staged by the launch. */
static int native_load(const uint8_t *bin, uint32_t len, int traits) { return tc_host_wasm_load(bin, len, traits, tc_lua_mem_cap - tc_arena_leased_bytes()); }
static void native_run(int kind) {
    native = 1;
    tc_chip_unmetered(kind);
    tc_run(&native_program);
    tc_run_sleep(nat_sleep);
}

static void native_release(void) {
    if (!native) return;
    tc_host_wasm_unload();
    native = 0;
    tc_chip_unmetered(0);
}
