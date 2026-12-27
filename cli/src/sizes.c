#include <stdlib.h>
#include <string.h>
#include "sizes.h"

enum { DEFAULT_MIN_W = 400, DEFAULT_MIN_H = 240 };
static const char *DEFAULT_LIST = "min,400x240,432x256,480x320,512x384,640x480,boards";

static int fits(const SizesCtx *c, int w, int h) {
    int zone = c->decl.mode != SCREEN_NONE && c->decl.hints && h > TC_HINTS_ZONE_H ? TC_HINTS_ZONE_H : 0;   /* Without a screen declaration the minimum is a display size, so no hint zone is subtracted. */
    if (c->decl.mode == SCREEN_FIXED) return tc_fit_scale(w, h - zone, c->decl.w, c->decl.h) > 0;
    return w >= c->min_w && h - zone >= c->min_h;
}

static int size_token(const char *t, size_t n, int *w, int *h) {
    char buf[24];
    if (n >= sizeof buf) return 0;
    memcpy(buf, t, n); buf[n] = 0;
    char *x = strchr(buf, 'x'), *e;
    if (!x) return 0;
    long a = strtol(buf, &e, 10), b = strtol(x + 1, &e, 10);
    if (e == x + 1 || *e || a < 1 || b < 1 || a > 4096 || b > 4096) return 0;
    *w = (int)a; *h = (int)b;
    return 1;
}
int sizes_list_ok(const char *list) {
    int w, h;
    for (const char *t = list; *t;) {
        size_t n = strcspn(t, ",");
        if (!(n == 3 && !strncmp(t, "min", 3)) && !(n == 6 && !strncmp(t, "boards", 6)) && !size_token(t, n, &w, &h)) return 0;
        t += n + (t[n] == ',');
    }
    return 1;
}

static int program_fits(const Program *p, const tc_board *b) {
    tc_cart_info ci;
    if (p->kind == SIM_CART && !tc_cart_parse(p->bin, (uint32_t)p->bin_len, &ci)) return ci.flags & TC_CART_FLAG_RANGED ? ci.total_len <= b->store : ci.raw_len <= b->pool && ci.load_len <= b->file_max;
    return p->kind != SIM_LUA || p->len <= b->pool;
}

/* Boards with equal displays can differ in pool size. Preference: the base board, a board that the program fits, the first match (its run reports the failure). */
static const tc_board *real_board(const tc_board *base, const Program *prog, int w, int h) {
    if (base->w == w && base->h == h) return base;
    const tc_board *first = NULL;
    for (int i = 0; i < TC_CATALOG_COUNT; i++) {
        const tc_board *b = &tc_catalog[i];
        if (b->w != w || b->h != h || !strcmp(b->panel, "null")) continue;
        if (program_fits(prog, b)) return b;
        if (!first) first = b;
    }
    return first;
}
static void add(SizeRun *runs, int *n, int max, int w, int h, int kind, const tc_board *real) {
    for (int i = 0; i < *n; i++) if (runs[i].w == w && runs[i].h == h) return;
    if (*n == max) return;
    memset(&runs[*n], 0, sizeof runs[*n]);
    runs[*n].w = w; runs[*n].h = h; runs[*n].kind = kind; runs[*n].id = real ? real->id : NULL; runs[*n].real = real != NULL; runs[*n].cost_comparable = real == NULL;
    (*n)++;
}
static int by_area(const void *a, const void *b) {
    const SizeRun *x = a, *y = b;
    long ax = (long)x->w * x->h, ay = (long)y->w * y->h;
    return ax < ay ? -1 : ax > ay ? 1 : x->w - y->w;
}

int sizes_plan(const Opts *o, const SizesCtx *c, SizeRun *runs, int max, char *skipped, size_t skipcap) {
    const char *list = o->size_list ? o->size_list : DEFAULT_LIST;
    int n = 0, w, h;
    const tc_board *base = board_lookup(o->profile);
    skipped[0] = 0;
    for (const char *t = list; *t;) {
        size_t k = strcspn(t, ",");
        if (k == 3 && !strncmp(t, "min", 3)) {
            int zone = c->decl.mode != SCREEN_NONE && c->decl.hints ? TC_HINTS_ZONE_H : 0;
            add(runs, &n, max, c->min_w, c->min_h + zone, SZ_MIN, real_board(base, c->prog, c->min_w, c->min_h + zone));
        } else if (k == 6 && !strncmp(t, "boards", 6)) {
            for (int i = 0; i < TC_CATALOG_COUNT; i++) {
                const tc_board *b = &tc_catalog[i];
                if (fits(c, b->w, b->h)) add(runs, &n, max, b->w, b->h, SZ_BOARD, b);
                else snprintf(skipped + strlen(skipped), skipcap - strlen(skipped), "%s%s (%dx%d: smaller than the game's minimum)", skipped[0] ? ", " : "", b->id, b->w, b->h);
            }
        } else if (size_token(t, k, &w, &h)) {
            if (c->decl.mode == SCREEN_NONE || fits(c, w, h)) add(runs, &n, max, w, h, SZ_LIST, real_board(base, c->prog, w, h));
            else snprintf(skipped + strlen(skipped), skipcap - strlen(skipped), "%s%dx%d (smaller than the game's minimum)", skipped[0] ? ", " : "", w, h);
        }
        t += k + (t[k] == ',');
    }
    qsort(runs, (size_t)n, sizeof *runs, by_area);
    return n;
}

int cmd_sizes(const Opts *o) {
    Loaded game;
    if (o->shell) { fprintf(stderr, "tiny9: --sizes does not take --shell\n"); return 2; }
    if (loaded_open(o, &game)) return 2;
    const char *dir = o->out ? o->out : "tiny9-out";
    if (make_dir(dir)) { fprintf(stderr, "tiny9: cannot create %s\n", dir); return 2; }
    SizesCtx c = { o->game, &game.prog, {0}, DEFAULT_MIN_W, DEFAULT_MIN_H, board_lookup(o->profile)->id };
    program_screen(&game.prog, &c.decl);
    if (c.decl.mode != SCREEN_NONE) { c.min_w = c.decl.w; c.min_h = c.decl.h; }
    static SizeRun runs[MAX_SIZES];
    char skipped[600];
    int n = sizes_plan(o, &c, runs, MAX_SIZES, skipped, sizeof skipped);
    if (!n) { fprintf(stderr, "tiny9: no screen of the list fits the game's minimum (%dx%d)\n", c.min_w, c.min_h); loaded_free(&game); return 2; }
    for (int i = 0; i < n; i++) {
        char label[24];
        snprintf(label, sizeof label, "%dx%d", runs[i].w, runs[i].h);
        runs[i].id = strdup(runs[i].id ? runs[i].id : label);
    }
    Buf engine_log = {0};
    int rc = 0;
    for (int i = 0; i < n && !rc; i++) {                    /* Each size runs in its own process, so every run starts from the same core state as a standalone check. */
        SizeRun *r = &runs[i];
        SizePaths p;
        sizes_paths(dir, r->w, r->h, &p);
        snprintf(r->shot, sizeof r->shot, "%s", p.shot);
        char *log = NULL;
        if (sizes_spawn(o, dir, r) || sizes_collect(dir, r, &log)) { fprintf(stderr, "tiny9: the run on the %dx%d display failed (the process reported above)\n", r->w, r->h); rc = 2; free(log); break; }
        buf_str(&engine_log, log);
        r->rep.run = r->run; r->rep.path = o->game; r->rep.src = game.prog.src; r->rep.len = game.prog.len; r->rep.profile = r->id; r->rep.log = log;
        program_report(&game.prog, &r->rep);
        r->rep.max_words = o->max_words;
        if (strstr(log, "repaired:")) syntax_error(r->rep.src, r->rep.len, r->rep.syntax_msg, sizeof r->rep.syntax_msg);
    }
    char logp[400];
    snprintf(logp, sizeof logp, "%s/engine.log", dir);
    file_write(logp, engine_log.p ? engine_log.p : (const uint8_t *)"", engine_log.n);
    buf_free(&engine_log);
    int errors = 0;
    if (!rc) {
        sizes_judge(&c, runs, n);
        errors = sizes_errors(runs, n);
        Buf js = {0}, tx = {0};
        char jp[400]; snprintf(jp, sizeof jp, "%s/sizes.json", dir);
        sizes_json(&c, runs, n, skipped, &js);
        file_write(jp, js.p, js.n);
        sizes_text(&c, runs, n, skipped, &tx);
        fprintf(stdout, "%s", o->json ? (char *)js.p : (char *)tx.p);
        buf_free(&js); buf_free(&tx);
    }
    for (int i = 0; i < n; i++) { sim_free(&runs[i].run); free((void *)runs[i].rep.log); free((void *)runs[i].id); }
    loaded_free(&game);
    return rc ? rc : errors > 0;
}
