#ifndef TC_P8_H
#define TC_P8_H
#include <math.h>
#include <stdint.h>
#include "lua.h"
#include "lauxlib.h"
#include "p8_c.h"
#include "tc.h"
#include "gfx_cost.h"

/* A missing or non-number argument is 0 (true is 1). Fractions are floored. Values are limited to +-1e9. Extra arguments are ignored. */
float p8_num(lua_State *L, int i);
int p8_int(lua_State *L, int i);
int32_t p8_floor_i32(float f);           /* floor(f) limited to the int32 range. NaN gives 0. */
int32_t p8_i32(lua_State *L, int i);
void p8_push(lua_State *L, float v);     /* Pushes v as an integer when v is whole, so 3 prints as 3 and indexes tables as 3. */

static inline void p8_draw_call(void) { tc_chip_acc.pixels += TC_COST_DRAW_CALL; }
void p8_note(const char *key, const char *msg);   /* Calls p8_log once per key per program. */
int p8_prog_line(lua_State *L);
void p8_note_line(lua_State *L, const char *tag, const char *text);
extern int p8_running;                   /* 0 while the program is loading. time() is 0 during loading because the frame counter belongs to the previous program. */
#define TC_POINTER_NOTE "no mouse on Tiny9: use a d-pad cursor"
void p8_reset(void);

void p8_nil_open(lua_State *L);          /* Makes nil count as 0 in arithmetic and comparisons, and as "nil" in concatenation (..). */
extern uint8_t p8_pal[16];
int p8_ink(int c);
int p8_pen(void);
enum { P8_SHADE = 256 };                 /* shade(v) is a color with the gray level v, 0..255. */
void p8_sheet_pen(void);                 /* Call before drawing a sheet. On the grayscale framebuffer, the ink of the sheet is the gray of the pen. */
void p8_tc_color(int c);
int p8_shade(int c);                     /* Dither level 0..16 of color c after the draw palette. Text, lines and outlines are ink from level 5. */
int p8_align(lua_State *L, int i);
void p8_solid(void);
void p8_dither(void);
unsigned p8_fillp_get(void);
void p8_fillp_set(unsigned p);
void p8_oval_box(int x0, int y0, int x1, int y1, int filled);   /* oval and ovalfill in the pen color. The corners are inclusive and can be in any order. */
void p8_take_color(lua_State *L, int i);
void p8_set_cursor(int x, int y);
void p8_cursor(int *x, int *y);
int p8_text(lua_State *L, const char *s, int x, int y, int at_xy);   /* Prints with P8SCII control codes, moves the cursor and returns the rightmost x. */
void p8_shapes_open(lua_State *L);
int p8_sprite_image(lua_State *L, int idx, tc_image *im);
void p8_gfx_open(lua_State *L);
void p8_sprite_open(lua_State *L);
void p8_draw_open(lua_State *L);
void p8_mark_on(void);                   /* Show the corner mark for the next 120 frames. Called when a frame is skipped. */
extern const uint32_t p8_btn_bit[];
void p8_ext_open(lua_State *L);
extern const luaL_Reg p8_math_funcs[];
int p8_std_random(lua_State *L);
int p8_std_randomseed(lua_State *L);
int p8_tostr(lua_State *L);
extern const luaL_Reg p8_sys_funcs[];
void p8_draw_mark(void);
#endif
