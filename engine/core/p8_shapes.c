#include "gfx_cost.h"
#include "p8.h"
#include "sheet.h"
#include "tc.h"
#include "tc_state.h"

static int inset(int r, int i) {
    if (i >= r) return 0;
    int d = r - i, c = 0;
    while ((c + 1) * (c + 1) <= r * r - d * d) c++;
    return r - c;
}

static int cut(int r, int h, int i) { return i < r ? inset(r, i) : h - 1 - i < r ? inset(r, h - 1 - i) : 0; }

static void rrect(lua_State *L, int filled) {
    int x = p8_int(L, 1), y = p8_int(L, 2), w = p8_int(L, 3), h = p8_int(L, 4), r = p8_int(L, 5);
    if (!lua_isnoneornil(L, 6)) p8_set_pen(p8_int(L, 6));
    if (w < 1 || h < 1) return;
    if (r < 0) r = 0;
    if (r > (w < h ? w : h) / 2) r = (w < h ? w : h) / 2;
    if (filled) p8_dither(); else p8_solid();
    for (int i = 0; i < h; i++) {
        int k = cut(r, h, i), l = x + k, e = x + w - 1 - k;
        if (filled || i == 0 || i == h - 1) { if (l <= e) tc_hline(l, e, y + i); continue; }
        int up = cut(r, h, i - 1), down = cut(r, h, i + 1), m = up > down ? up : down;
        if (m < k) m = k;
        if (x + m >= x + w - 1 - m) { tc_hline(l, e, y + i); continue; }
        tc_hline(l, x + m, y + i);
        tc_hline(x + w - 1 - m, e, y + i);
    }
}
static int d_rrect(lua_State *L) { rrect(L, 0); return 0; }
static int d_rrectfill(lua_State *L) { rrect(L, 1); return 0; }

static int oval_row(const int b[4], int y, int *l, int *r) {
    if (y < b[1] || y > b[3]) return 0;
    tc_chip_acc.pixels += TC_COST_OVAL_ROW;
    double rx = (b[2] - b[0] + 1) / 2.0, ry = (b[3] - b[1] + 1) / 2.0, cx = (b[0] + b[2]) / 2.0, dy = (y - (b[1] + b[3]) / 2.0) / ry;
    double t = 1.0 - dy * dy;
    if (t < 0) return 0;
    double dx = rx * sqrt(t);
    *l = (int)ceil(cx - dx);
    *r = (int)floor(cx + dx);
    return *l <= *r;
}

void p8_oval_box(int x0, int y0, int x1, int y1, int filled) {
    int x, y, w, h, b[4], l, r, ya, yb;
    x = x0 < x1 ? x0 : x1; y = y0 < y1 ? y0 : y1;
    w = (x0 < x1 ? x1 - x0 : x0 - x1) + 1; h = (y0 < y1 ? y1 - y0 : y0 - y1) + 1;
    b[0] = x; b[1] = y; b[2] = x + w - 1; b[3] = y + h - 1;
    ya = b[1] > tc.clip_y0 + tc.cam_y ? b[1] : tc.clip_y0 + tc.cam_y;
    yb = b[3] < tc.clip_y1 - 1 + tc.cam_y ? b[3] : tc.clip_y1 - 1 + tc.cam_y;
    if (filled) p8_dither(); else p8_solid();
    for (int row = ya; row <= yb; row++) {
        int l1, r1, l2, r2;
        if (!oval_row(b, row, &l, &r)) continue;
        if (filled || !oval_row(b, row - 1, &l1, &r1) || !oval_row(b, row + 1, &l2, &r2)) { tc_hline(l, r, row); continue; }
        int a = l1 > l2 ? l1 : l2, e = r1 < r2 ? r1 : r2;
        if (a > e) { tc_hline(l, r, row); continue; }
        tc_hline(l, a - 1 < l ? l : a - 1 > r ? r : a - 1, row);
        tc_hline(e + 1 > r ? r : e + 1 < l ? l : e + 1, r, row);
    }
}

static void oval(lua_State *L, int filled) {
    int x0 = p8_int(L, 1), y0 = p8_int(L, 2), x1 = p8_int(L, 3), y1 = p8_int(L, 4);
    p8_take_color(L, 5);
    p8_oval_box(x0, y0, x1, y1, filled);
}
static int d_oval(lua_State *L) { oval(L, 0); return 0; }
static int d_ovalfill(lua_State *L) { oval(L, 1); return 0; }


/* The draw palette affects shapes, pixels, lines and text. Sprites have one color and are not affected. */
static void other_palette(lua_State *L, int p) {
    if (p == 1) p8_note_line(L, "pal-display", "pal(c0, c1, 1): there is no display palette on Tiny9 (a 1-bit screen cannot re-map what is drawn); only pal(c0, c1) for the draw palette");
    else p8_note_line(L, "pal-secondary", "pal(c0, c1, 2): there is no secondary palette on Tiny9 (fillp draws one color and leaves the other pixels as they are)");
}

static int d_pal(lua_State *L) {
    int p = lua_type(L, 1) == LUA_TTABLE ? p8_int(L, 2) : p8_int(L, 3);
    if (lua_isnoneornil(L, 1) || (lua_type(L, 1) != LUA_TTABLE && lua_isnoneornil(L, 2))) {
        if (p == 0 || lua_isnoneornil(L, 1)) for (int i = 0; i < 16; i++) p8_pal[i] = (uint8_t)i;
        if (lua_isnoneornil(L, 1)) tc_sheet_palt_reset();
        return 0;
    }
    if (p != 0) { other_palette(L, p); return 0; }
    if (lua_type(L, 1) == LUA_TTABLE) {
        for (int c = 0; c < 16; c++) {
            lua_geti(L, 1, c);
            if (c == 0 && lua_isnil(L, -1)) { lua_pop(L, 1); lua_geti(L, 1, 16); }
            if (!lua_isnil(L, -1)) p8_pal[c] = (uint8_t)(p8_int(L, -1) & 15);
            lua_pop(L, 1);
        }
        return 0;
    }
    p8_pal[p8_int(L, 1) & 15] = (uint8_t)(p8_int(L, 2) & 15);
    return 0;
}

void p8_shapes_open(lua_State *L) {
    static const luaL_Reg funcs[] = {{"rrect", d_rrect}, {"rrectfill", d_rrectfill}, {"oval", d_oval}, {"ovalfill", d_ovalfill}, {"pal", d_pal}, {NULL, NULL}};
    lua_pushglobaltable(L);
    luaL_setfuncs(L, funcs, 0);
    lua_pop(L, 1);
}
