/* print with the P8SCII control codes that the PICO-8 manual describes in appendix A. */
#include <stdio.h>
#include <string.h>
#include "p8.h"
#include "tc.h"

typedef struct {
    int x, y, home_x, home_y, max_x, bg, underline, invert, wide, tall, tab;
    lua_State *L;
} pen_state;

static int param(const char **p) {
    int c = (unsigned char)**p;
    if (!c) return 0;
    (*p)++;
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : 0;
}

static void absent(pen_state *st, const char *what) {
    char key[40], msg[160];
    snprintf(key, sizeof key, "p8scii:%s", what);
    snprintf(msg, sizeof msg, "print(\"\\%s\"): this P8SCII code does not exist on Tiny9 and is skipped", what);
    (void)st;
    p8_note(key, msg);
}

static int scale(const pen_state *st) { return st->wide && st->tall ? 2 : 1; }

static void run(pen_state *st, const char *s, size_t n) {
    char buf[256];
    while (n) {
        size_t m = n < sizeof buf - 1 ? n : (size_t)(tc_utf8_cut(s, (int)sizeof buf - 1) ? tc_utf8_cut(s, (int)sizeof buf - 1) : 1);
        memcpy(buf, s, m);
        buf[m] = 0;
        if (st->wide != st->tall) absent(st, st->wide ? "^w" : "^t");
        int k = scale(st), w = tc_text_width(buf) * k, h = tc_font_h() * k, pen = p8_pen();
        if (st->bg >= 0 || st->invert) {
            p8_set_pen(st->invert ? pen : st->bg);
            p8_dither();
            tc_rectfill(st->x, st->y, w, h);
            p8_set_pen(pen);
        }
        if (st->invert) p8_set_pen(0);
        p8_solid();
        tc_text_scaled(buf, st->x, st->y, k, k);
        if (st->underline) tc_line(st->x, st->y + h - 1, st->x + w - 1, st->y + h - 1);
        p8_set_pen(pen);
        st->x += w;
        if (st->x > st->max_x) st->max_x = st->x;
        s += m;
        n -= m;
    }
}

static int hexval(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0; }

static void glyph(pen_state *st, const unsigned char rows[8]) {
    p8_solid();
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++)
            if (rows[r] >> c & 1) tc_pset(st->x + c, st->y + r, tc_get_color());
    st->x += 8;
    if (st->x > st->max_x) st->max_x = st->x;
}

static const char *special(pen_state *st, const char *p) {
    int off = 0, c = (unsigned char)*p;
    if (!c) return p;
    p++;
    if (c == '-') { off = 1; c = (unsigned char)*p; if (!c) return p; p++; }
    switch (c) {
    case 'c': p8_cls(param(&p)); st->x = st->home_x = 0; st->y = st->home_y = 0; return p;
    case 'g': st->x = st->home_x; st->y = st->home_y; return p;
    case 'h': st->home_x = st->x; st->home_y = st->y; return p;
    case 'j': { int a = param(&p), b = param(&p); st->x = a * 4; st->y = b * 4; return p; }
    case 's': st->tab = param(&p); return p;
    case 'u': st->underline = !off; return p;
    case 'i': st->invert = !off; return p;
    case '#': st->bg = off ? -1 : st->bg >= 0 ? st->bg : 0; return p;
    case 'w': st->wide = !off; return p;
    case 't': st->tall = !off; return p;
    case 'p': st->wide = st->tall = !off; return p;
    case 'b': case '=': return p;                              /* The Tiny9 font has no padding or stripes. */
    case '.': case ',': case ':': case ';': {
        unsigned char rows[8] = {0};
        int hex = c == ':' || c == ';';
        for (int i = 0; i < 8 && *p; i++) {
            if (hex) { rows[i] = (unsigned char)(hexval(p[0]) << 4 | hexval(p[1])); p += p[1] ? 2 : 1; }
            else rows[i] = (unsigned char)*p++;
        }
        glyph(st, rows);
        return p;
    }
    case 'r': case 'd': case 'x': case 'y': { char k[3] = {'^', (char)c, 0}; param(&p); absent(st, k); return p; }
    case 'o': param(&p); param(&p); param(&p); absent(st, "^o"); return p;
    case '@': case '!': absent(st, "^@"); return p + strlen(p);   /* Raw memory writes. */
    default:
        if (c >= '1' && c <= '9') { absent(st, "^1"); return p; }
        return p;
    }
}

int p8_text(lua_State *L, const char *s, int x, int y, int at_xy) {
    pen_state st = {x, y, x, y, x, -1, 0, 0, 0, 0, 4 * tc_font_w(), L};
    if (!at_xy) { int hx, hy; p8_cursor(&hx, &hy); st.home_x = hx; }
    for (const char *p = s; *p;) {
        const char *q = p;
        while ((unsigned char)*q >= 16) q++;
        if (q > p) { run(&st, p, (size_t)(q - p)); p = q; continue; }
        int c = (unsigned char)*p++;
        switch (c) {
        case 0: p = s + strlen(s); break;
        case 1: { int n = param(&p); if ((unsigned char)*p >= 16) { char ch[2] = {*p++, 0}; while (n-- > 0) run(&st, ch, 1); } break; }
        case 2: st.bg = param(&p); break;
        case 3: st.x += param(&p) - 16; break;
        case 4: st.y += param(&p) - 16; break;
        case 5: { int a = param(&p), b = param(&p); st.x += a - 16; st.y += b - 16; break; }
        case 6: p = special(&st, p); break;
        case 7: lua_getglobal(L, "sfx"); lua_pushstring(L, "blip"); if (lua_pcall(L, 1, 0, 0) != LUA_OK) lua_pop(L, 1); break;
        case 8: st.x -= tc_font_w() * scale(&st); break;
        case 9: st.x = st.home_x + ((st.x - st.home_x) / st.tab + 1) * st.tab; break;
        case 10: st.x = st.home_x; st.y += tc_font_h() * scale(&st); break;
        case 11: param(&p); absent(&st, "v"); break;
        case 12: p8_set_pen(param(&p)); break;                  /* The foreground color stays set after print, as in PICO-8. */
        case 13: st.x = st.home_x; break;
        case 14: absent(&st, "014"); break;
        default: break;
        }
    }
    if (!at_xy) p8_set_cursor(st.home_x, st.y + tc_font_h() * scale(&st));
    else p8_set_cursor(x, st.y + tc_font_h() * scale(&st));
    return st.max_x;
}
