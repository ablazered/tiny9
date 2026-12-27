/* `check --sizes`: counts, per call site, Lua drawing calls whose box is not inside the screen. */
#include <math.h>
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "tinyk.h"
#include "run.h"
#include "p8.h"
#include "sheet.h"
#include "algo_cost.h"

typedef enum { K_POINT, K_LINE, K_CORNERS, K_HLINE, K_XYWH, K_CIRC, K_TRI, K_SPR, K_SSPR, K_BLIT, K_TEXT, K_TEXT_SCALED, K_CAMERA, K_SCREEN } Kind;
static const struct { const char *name; Kind kind; } WATCHED[] = {
    {"pset", K_POINT}, {"psetc", K_POINT}, {"line", K_LINE}, {"rect", K_CORNERS}, {"rectfill", K_CORNERS}, {"oval", K_CORNERS}, {"ovalfill", K_CORNERS}, {"hline", K_HLINE},
    {"rect_wh", K_XYWH}, {"rectfill_wh", K_XYWH}, {"rrect", K_XYWH}, {"rrectfill", K_XYWH}, {"circ", K_CIRC}, {"circfill", K_CIRC}, {"tri", K_TRI}, {"trifill", K_TRI},
    {"spr", K_SPR}, {"sspr", K_SSPR}, {"blit", K_BLIT}, {"print", K_TEXT}, {"text_scaled", K_TEXT_SCALED}, {"camera", K_CAMERA}, {"screen", K_SCREEN},
};
static Watch *cur;
static int cam_x, cam_y;

static int num(lua_State *L, int i, int *v) {
    if (lua_type(L, i) != LUA_TNUMBER) return 0;
    double d = lua_tonumber(L, i);
    *v = d < -1e9 ? -1000000000 : d > 1e9 ? 1000000000 : (int)floor(d);
    return 1;
}
static int get(lua_State *L, int first, int n, int *v) {
    for (int i = 0; i < n; i++) if (!num(L, first + i, &v[i])) return 0;
    return 1;
}
static int field(lua_State *L, int idx, const char *key) {
    int v = 0;
    lua_getfield(L, idx, key);
    num(L, -1, &v);
    lua_pop(L, 1);
    return v;
}

static int box_of(lua_State *L, Kind k, int n, int b[4], int *tol) {
    int a[8] = {0}, c;
    *tol = 0;
    switch (k) {
    case K_POINT: if (!get(L, 1, 2, a)) return 0; b[0] = b[2] = a[0]; b[1] = b[3] = a[1]; return 1;
    case K_LINE: case K_CORNERS: if (n < 4 || !get(L, 1, 4, a)) return 0; b[0] = a[0] < a[2] ? a[0] : a[2]; b[2] = a[0] < a[2] ? a[2] : a[0]; b[1] = a[1] < a[3] ? a[1] : a[3]; b[3] = a[1] < a[3] ? a[3] : a[1];
        if (k == K_LINE && num(L, 6, &c) && c > 1) { if (c > 4096) c = 4096; b[0] -= c / 2; b[1] -= c / 2; b[2] += (c - 1) / 2; b[3] += (c - 1) / 2; }
        return 1;
    case K_HLINE: if (!get(L, 1, 3, a)) return 0; b[0] = a[0] < a[1] ? a[0] : a[1]; b[2] = a[0] < a[1] ? a[1] : a[0]; b[1] = b[3] = a[2]; return 1;
    case K_XYWH: if (!get(L, 1, 4, a) || a[2] < 1 || a[3] < 1) return 0; b[0] = a[0]; b[1] = a[1]; b[2] = a[0] + a[2] - 1; b[3] = a[1] + a[3] - 1; return 1;
    case K_CIRC: if (!get(L, 1, 2, a)) return 0; c = 4; num(L, 3, &c); b[0] = a[0] - c; b[1] = a[1] - c; b[2] = a[0] + c; b[3] = a[1] + c; return 1;
    case K_TRI:
        if (!get(L, 1, 6, a)) return 0;
        b[0] = b[2] = a[0]; b[1] = b[3] = a[1];
        for (int i = 2; i < 6; i += 2) { if (a[i] < b[0]) b[0] = a[i]; if (a[i] > b[2]) b[2] = a[i]; if (a[i + 1] < b[1]) b[1] = a[i + 1]; if (a[i + 1] > b[3]) b[3] = a[i + 1]; }
        return 1;
    case K_SPR: {
        int w, h;
        if (!get(L, 2, 2, a)) return 0;
        if (lua_type(L, 1) == LUA_TUSERDATA) { w = field(L, 1, "w"); h = field(L, 1, "h"); }
        else if (lua_type(L, 1) == LUA_TNUMBER) {
            const tc_sheet *sh = tc_sheet_current();
            int wt = 1, ht = 1;
            num(L, 4, &wt); num(L, 5, &ht);
            w = (sh ? sh->tw : 8) * (wt < 1 ? 1 : wt); h = (sh ? sh->th : 8) * (ht < 1 ? 1 : ht);
        } else return 0;
        b[0] = a[0]; b[1] = a[1]; b[2] = a[0] + w - 1; b[3] = a[1] + h - 1;
        return w > 0 && h > 0;
    }
    case K_SSPR: {
        int dw, dh;
        if (!get(L, 1, 6, a)) return 0;
        dw = a[2]; dh = a[3];
        num(L, 7, &dw); num(L, 8, &dh);
        b[0] = a[4]; b[1] = a[5]; b[2] = a[4] + dw - 1; b[3] = a[5] + dh - 1;
        return dw > 0 && dh > 0;
    }
    case K_BLIT: if (!get(L, 2, 4, a) || a[0] < 1 || a[1] < 1) return 0; b[0] = a[2]; b[1] = a[3]; b[2] = a[2] + a[0] - 1; b[3] = a[3] + a[1] - 1; return 1;
    case K_TEXT: case K_TEXT_SCALED: {
        int sx = 1, sy = 1, align = 0;
        if ((k == K_TEXT && n < 3) || (lua_type(L, 1) != LUA_TSTRING && lua_type(L, 1) != LUA_TNUMBER) || !get(L, 2, 2, a)) return 0;
        if (k == K_TEXT) align = p8_align(L, 5);
        lua_pushvalue(L, 1);
        const char *s = lua_tostring(L, -1);
        int lines = 1;
        for (const char *p = s; *p; p++) { if ((unsigned char)*p < 16 && *p != '\n') { lua_pop(L, 1); return 0; } lines += *p == '\n'; }   /* P8SCII control codes move the cursor, so the box is unknown. */
        int w = tc_text_width(s);
        lua_pop(L, 1);
        if (k == K_TEXT_SCALED) { sx = 1; num(L, 4, &sx); sy = sx; num(L, 6, &sy); sx = sx < 1 ? 1 : sx > 8 ? 8 : sx; sy = sy < 1 ? 1 : sy > 8 ? 8 : sy; }
        *tol = sx > sy ? sx : sy;                           /* The edge row and column of a glyph cell can be blank. Text counts as cut only when more than one font pixel is past an edge. */
        if (align == 1) a[0] -= w / 2; else if (align == 2) a[0] -= w;
        b[0] = a[0]; b[1] = a[1]; b[2] = a[0] + w * sx - 1; b[3] = a[1] + lines * tc_font_h() * sy - 1;
        return w > 0;
    }
    case K_CAMERA: case K_SCREEN: break;
    }
    return 0;
}

static WatchSite *site_of(Watch *w, const char *file, int line, const char *call) {
    for (int i = 0; i < w->n; i++) if (w->site[i].line == line && !strcmp(w->site[i].call, call) && !strcmp(w->site[i].file, file)) return &w->site[i];
    if (w->n == WATCH_SITES) return NULL;
    WatchSite *s = &w->site[w->n++];
    memset(s, 0, sizeof *s);
    snprintf(s->file, sizeof s->file, "%s", file); snprintf(s->call, sizeof s->call, "%s", call); s->line = line;
    return s;
}
static int caller(lua_State *L, char *file, size_t cap) {
    lua_Debug ar;
    for (int lvl = 1; lvl < 12 && lua_getstack(L, lvl, &ar); lvl++) {
        lua_getinfo(L, "Sl", &ar);
        if (ar.what[0] == 'C' || !strcmp(ar.source, "=p8") || ar.currentline < 1) continue;
        snprintf(file, cap, "%s", ar.short_src);
        return ar.currentline;
    }
    snprintf(file, cap, "(engine)");
    return 0;
}

static void observe(lua_State *L, Kind k, const char *name, int n) {
    int b[4], tol;
    if (!box_of(L, k, n, b, &tol)) return;
    cur->draws++;
    int W = tc_width(), H = tc_height();
    b[0] -= cam_x; b[2] -= cam_x; b[1] -= cam_y; b[3] -= cam_y;
    if (b[0] >= -tol && b[1] >= -tol && b[2] < W + tol && b[3] < H + tol) return;
    int fully = b[2] < 0 || b[3] < 0 || b[0] >= W || b[1] >= H;
    char file[40];
    int line = caller(L, file, sizeof file);
    WatchSite *s = site_of(cur, file, line, name);
    cur->outside++;
    if (!s) { cur->lost++; return; }
    if (!s->calls) { memcpy(s->box, b, sizeof b); s->screen[0] = W; s->screen[1] = H; }
    s->text = tol > 0;
    s->calls++;
    if (fully) s->fully++; else s->partly++;
}

static int wrapped(lua_State *L) {
    Kind k = (Kind)lua_tointeger(L, lua_upvalueindex(2));
    int n = lua_gettop(L), v[2];
    if (k == K_CAMERA) { cam_x = cam_y = 0; if (num(L, 1, &v[0])) cam_x = v[0]; if (num(L, 2, &v[1])) cam_y = v[1]; }
    else if (k == K_SCREEN) cam_x = cam_y = 0;
    else if (cur) {
        tc_chip_work acc = tc_chip_acc;
        uint32_t algo = tc_algo_work;
        observe(L, k, lua_tostring(L, lua_upvalueindex(3)), n);
        tc_chip_acc = acc;
        tc_algo_work = algo;
    }
    lua_CFunction f = lua_tocfunction(L, lua_upvalueindex(1));
    if (f && !lua_getupvalue(L, lua_upvalueindex(1), 1)) return f(L);   /* A C function without upvalues can run on the stack of this call. This avoids a second call into C and a deeper call level. */
    lua_settop(L, n);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    if (tc_chip_acc.ccalls) tc_chip_acc.ccalls--;   /* The program makes one call into C. The inner call of the wrapper must not be counted. */
    lua_call(L, n, LUA_MULTRET);
    return lua_gettop(L);
}
static void install(lua_State *L) {
    cam_x = cam_y = 0;
    for (size_t i = 0; i < sizeof WATCHED / sizeof *WATCHED; i++) {
        lua_getglobal(L, WATCHED[i].name);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        lua_pushinteger(L, WATCHED[i].kind);
        lua_pushstring(L, WATCHED[i].name);
        lua_pushcclosure(L, wrapped, 3);
        lua_setglobal(L, WATCHED[i].name);
    }
}
void watch_on(Watch *w) { memset(w, 0, sizeof *w); cur = w; tc_lua_wrap = install; }
void watch_off(void) { cur = NULL; tc_lua_wrap = NULL; }
