#include "p8.h"
#include "p8_c.h"
#include <stdint.h>
#include <string.h>
#include "gfx_cost.h"
#include "run.h"
#include "tc_state.h"
#include "gray.h"

/* Dither level 0..16 per color, based on the luminance (0.299 R + 0.587 G + 0.114 B) of the PICO-8 palette. Fills use a 4x4 Bayer dither. Text, pset and lines are solid ink from INK_LEVEL up. */
static const uint8_t LEVEL[16] = {0, 3, 5, 6, 7, 6, 13, 16, 6, 11, 14, 9, 9, 8, 11, 14};
enum { INK_LEVEL = 5 };

static const uint8_t TONE[16] = {0, 22, 34, 44, 53, 44, 98, 127, 43, 86, 110, 70, 71, 63, 83, 108};

uint8_t p8_pal[16];
static TC_STATE int pen = 7, cur_x, cur_y, last_x, last_y, mark_frames, line_up;   /* line_up is set by line() without arguments. The next line(x, y) then only moves the end point. */
static uint16_t fillpat;                     /* PICO-8 fillp pattern: 4x4 bits, MSB first. A set bit leaves the pixel unchanged. */
static int forced, forced_opaque;            /* pattern(id) with id 1..8 replaces the dither in all drawing functions. fillp_opaque(on) paints the other pixels of the pattern as paper. */
static uint8_t forced_ink[8];

static void set_fillp(unsigned p);

void p8_draw_reset(void) {
    pen = 7; cur_x = cur_y = last_x = last_y = mark_frames = line_up = 0; set_fillp(0); forced = forced_opaque = 0;
    for (int i = 0; i < 16; i++) p8_pal[i] = (uint8_t)i;
}

int p8_pen(void) { return pen; }
static int color_of(int c) { return c >= P8_SHADE && c < P8_SHADE + 256 ? c : c & 15; }
int p8_ink(int c) { return p8_shade(c) >= INK_LEVEL; }
void p8_set_pen(int c) { pen = color_of(c); }
static int tone_of(int c) { c = color_of(c); return c >= P8_SHADE ? (c - P8_SHADE) >> 1 : TONE[p8_pal[c]]; }
int p8_shade(int c) { c = color_of(c); return c >= P8_SHADE ? (c - P8_SHADE) * 17 >> 8 : LEVEL[p8_pal[c]]; }

static uint8_t skip_row[8];
static void set_fillp(unsigned p) {
    fillpat = (uint16_t)p;
    for (int y = 0; y < 8; y++) {
        int nib = (fillpat >> (12 - 4 * (y & 3))) & 15;
        skip_row[y] = (uint8_t)(nib << 4 | nib);
    }
}

void p8_tc_color(int c) { if (tc_on_gray()) { tc_color(1); tc.tone = tone_of(c); } else tc_color(p8_shade(c) >= INK_LEVEL); }

void p8_sheet_pen(void) { if (tc_on_gray()) p8_tc_color(pen); }

void p8_solid(void) {
    p8_tc_color(pen);
    if (forced) { tc_fillp_custom(forced_ink); tc_fillp_opaque(forced_opaque); }
    else { tc_fillp(0); tc_fillp_opaque(0); }
    tc_fillp_skip(skip_row);
}

static uint8_t bayer_row[17][8];
static int bayer_ready;
static void bayer(int level, uint8_t pat[8]) {
    if (!bayer_ready) {
        for (int l = 0; l < 17; l++)
            for (int y = 0; y < 8; y++) {
                bayer_row[l][y] = 0;
                for (int x = 0; x < 8; x++) if (tc_bayer4[y & 3][x & 3] < l) bayer_row[l][y] |= (uint8_t)(0x80 >> x);
            }
        bayer_ready = 1;
    }
    memcpy(pat, bayer_row[level < 0 ? 0 : level > 16 ? 16 : level], 8);
}

/* border: 0..15 is a color, 16..65535 is a fillp pattern (a 1 bit is paper). */
int p8_screen(int w, int h, int border) {
    uint8_t pat[8];
    if (border < 0 || border > 0xFFFF) return -1;
    if (tc_set_screen(w, h)) return -1;
    if (border < 16) bayer(p8_shade(border), pat);
    else for (int y = 0; y < 8; y++) { int nib = (border >> (12 - 4 * (y & 3))) & 15; pat[y] = (uint8_t)~(nib << 4 | nib); }
    tc_set_border(pat);
    return 0;
}

void p8_dither(void) {
    uint8_t pat[8];
    if (tc_on_gray()) { p8_solid(); return; }
    if (forced) {
        memcpy(pat, forced_ink, 8);
        tc_color(p8_shade(pen) >= INK_LEVEL);
        tc_fillp_opaque(forced_opaque);
    } else {
        bayer(p8_shade(pen), pat);
        tc_color(1);
        tc_fillp_opaque(1);
    }
    tc_fillp_custom(pat);
    tc_fillp_skip(skip_row);
}

void p8_take_color(lua_State *L, int i) { if (!lua_isnoneornil(L, i)) pen = color_of(p8_int(L, i)); }

void p8_cls(int c);
void p8_cls(int c) {
    uint8_t row[8];
    c = color_of(c);
    const int level = c < 16 ? LEVEL[c] : p8_shade(c);
    bayer(level, row);
    tc_scale();
    tc_clip_reset();
    if (tc_on_gray()) { tc_cls_epoch++; tc_gray_cls(c < 16 ? TONE[c] : tone_of(c)); cur_x = cur_y = 0; return; }
    tc_cls_epoch++;                                                  /* A new cls epoch invalidates the column depth buffer (cols.h). */
    tc_chip_acc.pixels += (uint32_t)tc.stride * (uint32_t)tc.h * TC_COST_CLS_BYTE_64THS / 64;
    for (int y = 0; y < tc.h; y++) memset(&tc.fbp[y * tc.stride], row[y & 7], (size_t)tc.stride);
    if (tc.maskp) memset(tc.maskp, level || tc.maskp == TC_OVER ? 0xFF : 0x00, (size_t)tc.stride * (size_t)tc.h);
    cur_x = cur_y = 0;
}

static int d_cls(lua_State *L) { p8_cls(lua_isnoneornil(L, 1) ? 0 : p8_int(L, 1)); return 0; }
static int d_color(lua_State *L) { pen = lua_isnoneornil(L, 1) ? 7 : color_of(p8_int(L, 1)); return 0; }

static int d_pset(lua_State *L) {
    p8_take_color(L, 3);
    p8_c_psetc(p8_int(L, 1), p8_int(L, 2), pen);
    return 0;
}

static int d_invert(lua_State *L) {
    lua_pushboolean(L, tc_invert(lua_gettop(L) == 0 ? -1 : p8_int(L, 1) != 0));
    return 1;
}
static int d_pget(lua_State *L) { lua_pushinteger(L, p8_c_pget(p8_int(L, 1), p8_int(L, 2))); return 1; }

static int d_line(lua_State *L) {
    p8_draw_call();
    int x0 = last_x, y0 = last_y, x1, y1, w = 1;
    if (lua_gettop(L) == 0) { line_up = 1; return 0; }
    if (lua_gettop(L) >= 4) { x0 = p8_int(L, 1); y0 = p8_int(L, 2); x1 = p8_int(L, 3); y1 = p8_int(L, 4); p8_take_color(L, 5); w = p8_int(L, 6); line_up = 0; }
    else {
        x1 = p8_int(L, 1); y1 = p8_int(L, 2); p8_take_color(L, 3);
        if (line_up) { line_up = 0; last_x = x1; last_y = y1; return 0; }
    }
    p8_c_line(x0, y0, x1, y1, w);
    last_x = x1; last_y = y1;
    return 0;
}

static int d_rect(lua_State *L) { p8_draw_call(); int x0 = p8_int(L, 1), y0 = p8_int(L, 2), x1 = p8_int(L, 3), y1 = p8_int(L, 4); p8_take_color(L, 5); p8_c_rect(x0, y0, x1, y1); return 0; }
static int d_rectfill(lua_State *L) { p8_draw_call(); int x0 = p8_int(L, 1), y0 = p8_int(L, 2), x1 = p8_int(L, 3), y1 = p8_int(L, 4); p8_take_color(L, 5); p8_c_rectfill(x0, y0, x1, y1); return 0; }

static int radius(lua_State *L) { return lua_isnoneornil(L, 3) ? 4 : p8_int(L, 3); }
static int d_circ(lua_State *L) { p8_draw_call(); int x = p8_int(L, 1), y = p8_int(L, 2), r = radius(L); p8_take_color(L, 4); p8_c_circ(x, y, r); return 0; }
static int d_circfill(lua_State *L) { p8_draw_call(); int x = p8_int(L, 1), y = p8_int(L, 2), r = radius(L); p8_take_color(L, 4); p8_c_circfill(x, y, r); return 0; }

static int d_camera(lua_State *L) { tc_camera(p8_int(L, 1), p8_int(L, 2)); return 0; }
static int d_clip(lua_State *L) {
    if (lua_isnoneornil(L, 1)) tc_clip_reset();
    else {
        int x = p8_int(L, 1), y = p8_int(L, 2), w = p8_int(L, 3), h = p8_int(L, 4);
        if (lua_toboolean(L, 5)) {
            int x1 = x + w < tc.clip_x1 ? x + w : tc.clip_x1, y1 = y + h < tc.clip_y1 ? y + h : tc.clip_y1;
            x = x > tc.clip_x0 ? x : tc.clip_x0; y = y > tc.clip_y0 ? y : tc.clip_y0;
            w = x1 > x ? x1 - x : 0; h = y1 > y ? y1 - y : 0;
        }
        tc_clip(x, y, w, h);
    }
    return 0;
}
static int d_fillp(lua_State *L) { set_fillp((unsigned)p8_int(L, 1) & 0xFFFF); return 0; }
unsigned p8_fillp_get(void) { return fillpat; }
void p8_fillp_set(unsigned p) { set_fillp(p & 0xFFFF); }
void p8_fillp_opaque(int on) { forced_opaque = on != 0; }
static int d_fillp_opaque(lua_State *L) { p8_fillp_opaque(p8_int(L, 1)); return 0; }
void p8_pattern(int id) {
    forced = id > 0;
    if (forced) { tc_fillp(id); memcpy(forced_ink, tc.pat, 8); }
}
static int d_pattern(lua_State *L) { p8_pattern(p8_int(L, 1)); return 0; }

static int d_font(lua_State *L) {
    if (lua_type(L, 1) == LUA_TSTRING) p8_note_line(L, "font-text", "font(n) selects the font (0, 1, 2, or 3 after font_sheet); draw text with print(s, x, y, c)");
    else if (!lua_isnoneornil(L, 1) && tc_font(p8_int(L, 1)) != p8_int(L, 1)) p8_note_line(L, "font-id", "font(n): n is 0 (6x10), 1 (6x12), 2 (8x16), or 3 once font_sheet(i, first) set it; the font is unchanged");
    lua_pushinteger(L, tc_font(-1));
    return 1;
}

static int d_cursor(lua_State *L) { cur_x = p8_int(L, 1); cur_y = p8_int(L, 2); p8_take_color(L, 3); return 0; }

void p8_set_cursor(int x, int y) { cur_x = x; cur_y = y; }
void p8_cursor(int *x, int *y) { *x = cur_x; *y = cur_y; }

static int d_print(lua_State *L) {
    p8_draw_call();
    int n = lua_gettop(L), x = cur_x, y = cur_y, lines = 1, align = 0;
    if (n == 0) return 0;
    if (n == 2) p8_take_color(L, 2);
    else if (n >= 3) { x = p8_int(L, 2); y = p8_int(L, 3); p8_take_color(L, 4); align = p8_align(L, 5); }
    lua_pushcfunction(L, p8_tostr);
    lua_pushvalue(L, 1);
    lua_call(L, 1, 1);
    const char *s = lua_tostring(L, -1);
    for (const char *c = s; *c; c++)
        if ((unsigned char)*c < 16 && *c != '\n') {
            int r = p8_text(L, s, x, y, n >= 3);
            lua_pushinteger(L, r);
            return 1;
        }
    int right = p8_c_print(s, x, y, align);
    for (const char *p = s; *p; p++) lines += *p == '\n';
    cur_x = n >= 3 ? x : cur_x;
    cur_y = y + lines * tc_font_h();
    lua_pushinteger(L, right);
    return 1;
}

void p8_draw_mark(void) {
    int cam_x = tc.cam_x, cam_y = tc.cam_y, c0 = tc.clip_x0, c1 = tc.clip_x1, r0 = tc.clip_y0, r1 = tc.clip_y1, w = tc_width();
    if (mark_frames <= 0) return;
    if ((--mark_frames >> 3) & 1) return;
    tc_camera(0, 0);
    tc_clip_reset();
    tc_fillp(0); tc_fillp_opaque(0); tc_fillp_skip((const uint8_t[8]){0});
    tc_color(1);
    tc_rectfill(w - 9, 1, 8, 8);
    tc_color(0);
    tc_line(w - 6, 2, w - 6, 5);
    tc_pset(w - 6, 7, 0);
    tc.cam_x = cam_x; tc.cam_y = cam_y; tc.clip_x0 = c0; tc.clip_x1 = c1; tc.clip_y0 = r0; tc.clip_y1 = r1;
}

void p8_mark_on(void) { mark_frames = 120; }

static const luaL_Reg draw_funcs[] = {
    {"cls", d_cls}, {"color", d_color}, {"pset", d_pset}, {"pget", d_pget}, {"line", d_line}, {"rect", d_rect}, {"rectfill", d_rectfill},
    {"circ", d_circ}, {"circfill", d_circfill}, {"camera", d_camera}, {"clip", d_clip},
    {"fillp", d_fillp}, {"invert", d_invert}, {"pattern", d_pattern}, {"fillp_opaque", d_fillp_opaque}, {"cursor", d_cursor}, {"print", d_print}, {"font", d_font},
    {NULL, NULL}
};

void p8_draw_open(lua_State *L) {
    p8_draw_reset();
    lua_pushglobaltable(L);
    luaL_setfuncs(L, draw_funcs, 0);
    lua_pop(L, 1);
    p8_sprite_open(L);
    p8_shapes_open(L);
}
