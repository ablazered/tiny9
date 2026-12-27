#ifndef TC_LUA_P8_H
#define TC_LUA_P8_H
#include <stdint.h>
struct lua_State;

/* Call before the program is loaded. Returns NULL, or the error text of the Lua prelude (an engine bug). */
const char *tc_p8_open(struct lua_State *L, const char *src, uint32_t len);
/* Call after the program's chunk runs. Sets the frame rate (60 with _update60, else 30). Returns NULL, or why the program cannot run. */
const char *tc_p8_resolve(struct lua_State *L);
int tc_p8_fps(void);
void tc_p8_start(void);           /* time() counts from this call. */
/* Handles a frame callback error: logs each message once with the source line and starts the corner mark. */
void tc_p8_soft_error(const char *callback, const char *msg, const char *src, uint32_t len);
int tc_p8_soft_error_count(void);
const char *tc_p8_soft_error_text(void);   /* First line of the last frame error, NULL when there was none. */
void tc_p8_api(struct lua_State *L, int check);   /* check 0: save the registered API functions. check 1: after the top level and _init, record the functions that the program replaced. */
void tc_p8_frame_end(void);
/* Return malloc'd repaired text (the caller frees) or NULL. _syntax: the program does not load. _entry: no _init/_update/_draw. */
char *tc_p8_repair_syntax(struct lua_State *L, const char *src, uint32_t len, uint32_t *out_len, const char **what);
char *tc_p8_repair_entry(const char *src, uint32_t len, uint32_t *out_len);
void (*tc_p8_parse_notes(void (*hook)(const char *, int)))(const char *, int);
/* Runs a flip() loop as a coroutine. Returns NULL, or the error and traceback on L's stack. Call loop_step per draw, loop_forget after lua_close. */
const char *tc_p8_run_top(struct lua_State *L, void (*prep)(struct lua_State *));
const char *tc_p8_loop_step(struct lua_State *L, void (*prep)(struct lua_State *));
int tc_p8_loop_alive(void);
void tc_p8_loop_forget(void);
#endif
