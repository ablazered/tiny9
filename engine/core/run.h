#ifndef TC_RUN_H
#define TC_RUN_H
#include "tc.h"

/* Only the first failure of a program is recorded. A failure stops the program callbacks. */
void tc_run_fail(const char *runtime, const char *msg);
const char *tc_run_error(void);
const char *tc_lua_error_detail(void);   /* Full Lua error message with traceback (up to 2 KB). NULL when the failure is not a Lua failure. */
void tc_run_clear_error(void);
void tc_run_draw_error(void);

int tc_run_abort(const char *runtime, const char *msg);

/* Draws a w*h sprite with rows packed MSB first. The caller checks the data size. */
void tc_api_blit(const uint8_t *bits, int w, int h, int x, int y, int flags);

enum { TC_MAX_SPRITE = 65535 };

/* Sets the system menu place of the next program. tc_run resets the place to TC_PLACE_GAME. A failed program counts as TC_PLACE_NO_GAME. */
enum { TC_PLACE_GAME, TC_PLACE_SHELL, TC_PLACE_NO_GAME };
void tc_place_stage(int place);

/* Set the program id before tc_run_lua or tc_run_wasm. */
/* Save key: cart id, or "<target>/<name>" for a data cart. TC_SAVE_ID_MAX leaves room for a host prefix (device: "p/" + id, at most 63). */
enum { TC_SAVE_ID_MAX = 60 };
void tc_set_program_id(const char *id);
const char *tc_program_id(void);
const char *tc_sys_last(void);           /* Id of the program that ran before the shell. NULL when the shell started first or after itself. */

/* Sets the logical screen of the next programs. 0 x 0 is the display without the hint zone. Loaders apply the size before the program runs. */
void tc_run_start_screen(int w, int h);
void tc_run_apply_start_screen(void);

/* Unlike tc_run_lua, records no restart call. extend(L), if not NULL, runs after base API registration and before the program loads. */
struct lua_State;
int tc_run_lua_ext(const char *src, uint32_t len, void (*extend)(struct lua_State *));
int tc_run_lua_shell(const char *src, uint32_t len, void (*extend)(struct lua_State *));   /* For the shell. The code stays in the heap, because the receiver may lease the pool while the shell runs. */

/* data("name") reads blobs at base + the table offsets. base and table must stay valid while the program runs. */
struct tc_blob_table;
int tc_run_lua_data(const char *src, uint32_t len, const uint8_t *base, const struct tc_blob_table *table);

int tc_shell_run(const char *src, uint32_t len);
int tc_shell_c_run(void);
/* Cart reception by sound: request, then feed 48 kHz mono while push48 returns 1 (0: input not wanted or cart complete). Flush at end of input. */
void tc_shell_rx_request(void);
int tc_shell_rx_push48(const int16_t *s, int n);
int tc_shell_rx_flush(void);
int tc_shell_rx_active(void);

/* Loaders call this on return, after success or failure. Restart repeats the outermost call. p must stay valid while the program runs. */
void tc_restart_note(int (*again)(const void *p, uint32_t n), const void *p, uint32_t n);

uint32_t tc_lua_heap_used(void);
/* Total bytes allocated in the Lua heap since program start, garbage included. The count wraps at 4 GB. */
uint32_t tc_lua_alloc_total(void);
/* Monotonic host clock in microseconds. The weak default returns 0 (no clock), which disables garbage collection in idle time. */
uint64_t tc_host_now_us(void);
/* Runs GC steps within budget_us, with an overrun of at most one step. Returns the step count, at most TC_GC_IDLE_STEPS_MAX. */
enum { TC_GC_IDLE_STEPS_MAX = 64 };
uint32_t tc_lua_idle(uint32_t budget_us);
void tc_lua_collect(void);
void tc_lua_unload(void);
void tc_wasm_unload(void);
uint32_t tc_wasm_memory_bytes(void);
void tc_wasm_memory_limit(uint32_t bytes);   /* Limit for memory.grow. The limit is never below the memory that the program holds. */
enum { TC_WASM_OPENS = 1, TC_WASM_HEAVY = 2 };
void tc_run_wasm_traits(int traits);     /* TC_WASM_* traits of the next tc_run_wasm. The web page runs a program that has a trait on the page's own engine. */
uint32_t tc_lua_heap_peak(void);
/* Lua heap in device (32-bit) bytes, for 64-bit hosts. Set tc_lua_dev_accounting = 1 before the load to apply the heap limit to this figure. */
extern int tc_lua_dev_accounting;
uint32_t tc_lua_heap_device(void);
void tc_lua_heap_sample(void);
uint32_t tc_lua_heap_device_peak(void);
uint32_t tc_lua_pool_used(void);
uint32_t tc_lua_code_in_heap(void);

/* Profiler hook for every call, every return and every 1000 VM instructions. Set the hook before the program runs. NULL has no cost. */
struct lua_State; struct lua_Debug;
extern void (*tc_lua_probe)(struct lua_State *S, struct lua_Debug *ar);

/* Optional hook, called once per program start, after the API is registered and before the program code runs. The host may replace globals. */
extern void (*tc_lua_wrap)(struct lua_State *S);

void tc_run_error_update(void);

#endif
