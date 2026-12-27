/* Runtime support for wasm2c output in the cart. Loops count down the exported __fuel to enforce the time budget. */
static const tc_aot_host *H;
static w2c_prog inst;
static struct w2c_env { int dummy; } env;
uint32_t wasm_rt_call_stack_depth;

void wasm_rt_trap(wasm_rt_trap_t code) { H->trap((int)code); for (;;) {} }
void wasm_rt_allocate_memory(wasm_rt_memory_t *m, uint64_t initial, uint64_t max, bool is64, uint32_t page_size) {
    m->page_size = page_size; m->is64 = is64; m->pages = initial; m->max_pages = max; m->size = initial * page_size;
    m->data = H->mem_alloc((size_t)m->size);           /* Memory accesses are not bounds-checked. */
    if (!m->data && m->size) wasm_rt_trap(WASM_RT_TRAP_OOB);
}
uint64_t wasm_rt_grow_memory(wasm_rt_memory_t *m, uint64_t delta) {   /* Memory may move on growth, so generated code must reread m->data at every access. */
    uint64_t old = m->pages;
    if (delta > m->max_pages - old) return (uint64_t)-1;
    if (!delta) return old;
    uint8_t *p = H->mem_grow(m->data, (size_t)m->size, (size_t)((old + delta) * m->page_size));
    if (!p) return (uint64_t)-1;
    m->data = p; m->pages = old + delta; m->size = m->pages * m->page_size;
    return old;
}
void wasm_rt_free_memory(wasm_rt_memory_t *m) { H->mem_free(m->data); m->data = NULL; }
void wasm_rt_allocate_funcref_table(wasm_rt_funcref_table_t *t, uint32_t elements, uint32_t max) {
    t->size = elements; t->max_size = max;
    t->data = H->mem_alloc((size_t)elements * sizeof(wasm_rt_funcref_t));
    if (!t->data) wasm_rt_trap(WASM_RT_TRAP_OOB);
}
void wasm_rt_free_funcref_table(wasm_rt_funcref_table_t *t) { H->mem_free(t->data); t->data = NULL; }
bool wasm_rt_is_initialized(void) { return true; }

#define MEM (inst.w2c_memory.data)
#define SIZE ((uint32_t)inst.w2c_memory.size)
static const uint8_t *P(uint32_t p, uint32_t n) { if ((uint64_t)p + n > SIZE) wasm_rt_trap(WASM_RT_TRAP_OOB); return MEM + p; }
static const uint8_t *SPRITE(uint32_t p, uint32_t w, uint32_t h) {
    if (w < 1 || h < 1 || w > 65535 || h > 65535) wasm_rt_trap(WASM_RT_TRAP_OOB);
    return P(p, h * ((w + 7) >> 3));
}
static uint8_t *p_memory(uint32_t *size) { *size = SIZE; return MEM; }
