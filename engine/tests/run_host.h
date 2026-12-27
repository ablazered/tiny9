#ifndef RUN_HOST_H
#define RUN_HOST_H
#include "test.h"
#include "run.h"
#include "lua_p8.h"                                       /* For tc_p8_soft_error_count. A fault inside a callback skips the frame and is not a tc_run_error. */

uint8_t *slurp(const char *path, uint32_t *len);         /* Returns the whole file with a NUL byte appended. Exits when the file is missing. */
uint32_t fnv(const uint8_t *p, size_t n);
int lua_fails(const char *src);                          /* Loads the program and runs about 6 frames. Returns 1 when the program ends in an error. */
int wasm_fails(const uint8_t *bin, uint32_t len);
int error_has(const char *what);

/* Builds a WASM module exporting init, update, draw. A 4th function is start. Bodies omit the final end. import_nosuch imports function 0. */
typedef struct { const uint8_t *code; uint32_t len; } wasm_body;
uint32_t wasm_module(uint8_t *out, const wasm_body *bodies, int n, int import_nosuch);
uint32_t section(uint8_t *o, int id, const uint8_t *body, uint32_t len);
void test_untrusted(void);
void test_sleep(void);

void test_lua_limits(void);
void test_lua_alloc(void);
void test_lua_busy(void);
void test_lua_idle(void);
void test_wasm_limits(void);
void test_launch(void);
void test_relaunch(void);
void test_aot_cart(void);
void test_board_carts(void);
void test_board(void);
void test_blobs(void);
void test_p8(const char *checks_path);
void test_pico8(void);
void test_array(const char *checks_path);
void test_algo(void);
void test_receive(void);
void test_help(void);
void test_fx(void);
void test_sheet(const char *checks_path);
/* run() starts with all buttons released. step() runs until tc_frame() reaches target and returns the loudest audio sample. */
void release(void);
void run(const char *src);
int step(uint32_t mask, uint32_t target);
void capture(void (*f)(void));
extern char console[8192];
int occurrences(const char *needle);
float slot(int i);
void test_graphics(void);
void test_columns(void);
void test_terrain_run(void);
void test_columns_auto(void);
void test_planet(void);
void test_grid(void);
void test_grid_edges(void);
void test_par(void);
void test_grid_mixed(void);
void test_grid_open(void);
void test_grid_spr(void);
void test_grid_wall(void);
void test_grid_auto(void);
void test_grid_portal(void);
void test_hints(void);
void test_battery(void);
void test_icons(void);
void test_ls027b7dh01(void);
void test_panels(void);
void test_api_parity(void);
void test_api_emulators(void);
void test_api_engine(void);
void test_api_no_sheets(void);
void test_api_names(void);
#endif
