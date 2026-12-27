/* Console timeline. Restore replays the recorded buttons and pokes from the first frame. A fixed seed and clock make the replay deterministic. */
#include <stdlib.h>
#include <string.h>
#include "console.h"
#include "tc.h"
#include "run.h"
#include "cart.h"

Con con;

void line_free(Line *l) {
    for (int i = 0; i < l->np; i++) free(l->pokes[i].text);
    free(l->masks); free(l->pokes);
    memset(l, 0, sizeof *l);
}
static void line_copy(Line *d, const Line *s) {
    line_free(d);
    d->n = d->cap = s->n; d->np = d->cappk = s->np;
    d->masks = s->n ? memcpy(malloc(sizeof(uint32_t) * (size_t)s->n), s->masks, sizeof(uint32_t) * (size_t)s->n) : NULL;
    d->pokes = s->np ? malloc(sizeof(Poke) * (size_t)s->np) : NULL;
    for (int i = 0; i < s->np; i++) { d->pokes[i].frame = s->pokes[i].frame; d->pokes[i].text = strdup(s->pokes[i].text); }
}
void log_pull(void) { if (con.host.log_take) con.host.log_take(&con.log); }

static void push_mask(uint32_t m) {
    Line *l = &con.line;
    if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 1024; l->masks = realloc(l->masks, sizeof(uint32_t) * (size_t)l->cap); }
    l->masks[l->n++] = m;
}
static void step(uint32_t mask) {
    tc_set_buttons(mask & TC_BTN_ALL);
    int upd = 0;
    for (int tries = 0; tries < 8 && upd <= 0; tries++) upd = sim_tick(&con.clk, con.r.fps);
    if (upd > 0) { sim_note_frame(&con.r, &con.clk); push_mask(mask & TC_BTN_ALL); }
    con.seen_frame = tc_frame();
}
int con_owned(void) { return con.loaded && !con.r.load_failed && tc_frame() == con.seen_frame; }

int play_load(const char *name, Buf *out) {
    if (name) snprintf(con.name, sizeof con.name, "%s", name);
    log_pull(); con.log.n = 0;
    line_free(&con.line);
    con.live_acc = 0;
    if (sim_load((const char *)con.src.p, con.src.n, con.profile, 0x5EED, &con.r, &con.clk) < 0) { buf_fmt(out, "error: unknown board '%s' (tiny9 boards lists them)\n", con.profile); return 1; }
    con.loaded = 1; con.seen_frame = tc_frame();
    log_pull();
    if (con.r.load_failed) { buf_fmt(out, "load error: %s\n", con.r.load_msg); return 1; }
    return 0;
}

static int lua_from_cart(Buf *b, Buf *err) {
    tc_cart_info ci;
    int e = tc_cart_parse(b->p, (uint32_t)b->n, &ci);
    if (e) { buf_fmt(err, "error: not a readable cartridge (%s)\n", tc_cart_err_name(e)); return 1; }
    uint8_t *body = ci.raw_len <= (1u << 20) ? malloc(ci.raw_len + 1) : NULL;
    if (ci.type != TC_CART_LUA || (ci.flags & TC_CART_FLAG_BLOBS) || !body || tc_cart_body(&ci, body, ci.raw_len)) { free(body); buf_str(err, "error: only plain Lua cartridges (no blobs, under 1 MB) can be loaded into the console\n"); return 1; }
    b->n = 0; buf_put(b, body, ci.raw_len); free(body);
    return 0;
}
static const char *base_name(const char *p) {
    const char *s = p;
    for (const char *c = p; *c && *c != '?' && *c != '#'; c++) if (*c == '/' || *c == '\\') s = c + 1;
    return s;
}
int play_open(const char *arg, Buf *out) {
    Buf b = {0};
    if (!*arg) { buf_str(out, "error: load needs a file or URL\n"); return 1; }
    if (!con.host.read_src || con.host.read_src(arg, &b)) { buf_fmt(out, "error: cannot read %s\n", arg); buf_free(&b); return 1; }
    if (b.n >= 4 && !memcmp(b.p, "TCRT", 4) && lua_from_cart(&b, out)) { buf_free(&b); return 1; }
    buf_free(&con.src); con.src = b;
    char nm[120]; snprintf(nm, sizeof nm, "%.119s", base_name(arg)); char *q = strpbrk(nm, "?#"); if (q) *q = 0;
    con.nsnaps = 0;
    if (play_load(nm, out)) return 1;
    buf_fmt(out, "loaded %s: %zu bytes, %s %dx%d, %d fps\n", con.name, con.src.n, con.profile, con.r.w, con.r.h, con.r.fps);
    return 0;
}

void play_frame_line(Buf *out) {
    uint32_t h = con.r.nhashes ? con.r.hashes[con.r.nhashes - 1] : 0;
    int ink = 0; const uint8_t *s = tc_screen();
    for (int i = 0, n = tc_phys_bytes(); i < n; i++) ink += __builtin_popcount(s[i]);
    buf_fmt(out, "frame %u, screen %08x, ink %d px\n", tc_frame(), h, ink);
    if (tc_run_error()) buf_fmt(out, "game error: %s\n", tc_lua_error_detail() ? tc_lua_error_detail() : tc_run_error());
}
int play_run(int frames, uint32_t mask, Buf *out) {
    if (!con.loaded || con.r.load_failed) { buf_str(out, "error: no game is loaded (load <file|url>)\n"); return 1; }
    if (!con_owned()) { buf_str(out, "error: the page started another program since the game was loaded; load it again\n"); return 1; }
    if (frames < 0 || frames > MAX_FRAMES) { buf_fmt(out, "error: frames must be 0..%d\n", MAX_FRAMES); return 1; }
    for (int i = 0; i < frames; i++) step(mask);
    log_pull();
    play_frame_line(out);
    return 0;
}
int play_live(uint32_t dt_ms, uint32_t mask) {
    if (!con_owned()) return -1;
    con.live_acc += (dt_ms > 250 ? 250 : dt_ms) * (uint32_t)con.r.fps;
    int n = 0;
    for (; con.live_acc >= 1000 && n < 5; n++, con.live_acc -= 1000) step(mask);
    if (n == 5) con.live_acc = 0;
    return n;
}

int play_save(const char *name, Buf *out) {
    if (!con.loaded || con.r.load_failed) { buf_str(out, "error: no game is loaded\n"); return 1; }
    if (!*name || strlen(name) >= sizeof con.snaps[0].name) { buf_str(out, "error: save needs a short name\n"); return 1; }
    Snap *s = NULL;
    for (int i = 0; i < con.nsnaps; i++) if (!strcmp(con.snaps[i].name, name)) s = &con.snaps[i];
    if (!s && con.nsnaps == MAX_SNAPS) { buf_fmt(out, "error: at most %d saves\n", MAX_SNAPS); return 1; }
    if (!s) { s = &con.snaps[con.nsnaps++]; memset(s, 0, sizeof *s); snprintf(s->name, sizeof s->name, "%s", name); }
    line_copy(&s->line, &con.line);
    buf_fmt(out, "saved '%s' at frame %d\n", name, s->line.n);
    return 0;
}
int play_restore(const char *name, Buf *out) {
    Snap *s = NULL;
    for (int i = 0; i < con.nsnaps; i++) if (!strcmp(con.snaps[i].name, name)) s = &con.snaps[i];
    if (!s) { buf_fmt(out, "error: no save named '%s'\n", name); return 1; }
    Line want = {0};
    line_copy(&want, &s->line);
    if (play_load(NULL, out)) { line_free(&want); return 1; }
    int k = 0, bad = 0;
    for (int f = 0; f <= want.n; f++) {
        for (; k < want.np && want.pokes[k].frame == f; k++) { Buf e = {0}; bad |= con_poke(want.pokes[k].text, &e); buf_free(&e); }
        if (f < want.n) step(want.masks[f]);
    }
    line_free(&con.line);
    con.line = want;
    log_pull();
    buf_fmt(out, "restored '%s' at frame %d%s\n", name, con.line.n, bad ? " (a poke failed on replay)" : "");
    return 0;
}
int play_poke(const char *name, const char *value, Buf *out) {
    Buf stmt = {0};
    buf_fmt(&stmt, "%s = %s", name, value);
    int bad = con_poke((char *)stmt.p, out);
    if (!bad) {
        Line *l = &con.line;
        if (l->np == l->cappk) { l->cappk = l->cappk ? l->cappk * 2 : 16; l->pokes = realloc(l->pokes, sizeof(Poke) * (size_t)l->cappk); }
        l->pokes[l->np].frame = l->n; l->pokes[l->np++].text = strdup((char *)stmt.p);
        buf_fmt(out, "poked %s = %s\n", name, value);
    }
    buf_free(&stmt);
    return bad;
}
