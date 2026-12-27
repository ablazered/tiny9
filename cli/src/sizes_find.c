/* Findings of `check --sizes` per screen size, as JSON and text. The first run (smallest screen) is the baseline. */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "sizes.h"

enum { MIN_INKED_FRAMES = 30 };
#define BAND_EMPTY_NOW 0.6
#define BAND_USED_BASE 0.4      /* An empty band (one flat color) is a finding only if the band is flat in less than this share of frames at the smallest size */
#define COST_SLACK 1.25
#define COST_FLOOR_US 4000
enum { OVER_MORE = 20 };
static const char *const EDGE[4] = { "left", "top", "right", "bottom" };

static void say(SizeRun *r, int error, const char *kind, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
static void say(SizeRun *r, int error, const char *kind, const char *fmt, ...) {
    if (r->nfind == MAX_FINDINGS) return;
    Finding *f = &r->finding[r->nfind++];
    f->error = error; snprintf(f->kind, sizeof f->kind, "%s", kind);
    va_list ap; va_start(ap, fmt); vsnprintf(f->msg, sizeof f->msg, fmt, ap); va_end(ap);
}
static const char *base_name(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
static const char *site_file(const SizesCtx *c, const char *file) { return !strcmp(file, "prog") ? base_name(c->path) : file; }
static double frac(const SimResult *s, int e) { return s->ink_frames ? (double)s->band_empty[e] / s->ink_frames : 0; }
static int band_px(const SimResult *s, int e) { return e % 2 == 0 ? s->screen_w / 6 : s->screen_h / 6; }

static void judge_sites(const SizesCtx *c, SizeRun *r) {
    char list[300] = ""; int quiet = 0, texts = 0;
    for (int i = 0; i < r->watch.n; i++) {
        const WatchSite *s = &r->watch.site[i];
        if (s->text && s->partly) {
            if (texts++ < 6) say(r, 1, "text-cut", "%s:%d %s() draws text that the screen edge cuts: %ld calls (%ld cut, %ld fully outside), first at %d,%d-%d,%d on a %dx%d screen", site_file(c, s->file), s->line, s->call, s->calls, s->partly, s->fully, s->box[0], s->box[1], s->box[2], s->box[3], s->screen[0], s->screen[1]);
            continue;
        }
        if (quiet++ < 4) snprintf(list + strlen(list), sizeof list - strlen(list), "%s%s:%d %s() x%ld", quiet > 1 ? ", " : "", site_file(c, s->file), s->line, s->call, s->calls);
    }
    if (quiet) say(r, 0, "outside", "%d call sites draw outside the screen of the %dx%d display (%ld calls in all): %s%s", quiet, r->w, r->h, r->watch.outside, list, quiet > 4 ? ", ..." : "");
    if (r->watch.lost) say(r, 0, "outside", "%ld more calls outside the screen came from call sites past the first %d", r->watch.lost, WATCH_SITES);
}
static void judge_bands(const SizesCtx *c, const SizeRun *base, SizeRun *r) {
    if (c->decl.mode == SCREEN_FIXED || r->run.ink_frames < MIN_INKED_FRAMES || base->run.ink_frames < MIN_INKED_FRAMES) return;
    for (int e = 0; e < 4; e++)
        if (frac(&r->run, e) >= BAND_EMPTY_NOW && frac(&base->run, e) < BAND_USED_BASE)
            say(r, 1, "empty-band", "the %s %d px of the program's %dx%d screen on the %dx%d display (a sixth) stay one flat color in %.0f%% of the frames; on the %dx%d display the same band was flat in %.0f%%: the layout does not use the extra %s space",
                EDGE[e], band_px(&r->run, e), r->run.screen_w, r->run.screen_h, r->w, r->h, 100 * frac(&r->run, e), base->w, base->h, 100 * frac(&base->run, e), e % 2 ? "height" : "width");
}
static void judge_cost(const SizeRun *base, SizeRun *r) {
    if (!r->cost_comparable || !base->cost_comparable) return;
    if (r->run.over_budget > 2 * base->run.over_budget + OVER_MORE)
        say(r, 0, "cost-growth", "%u of %d frames cost more than the %.1f ms budget, against %u on the %dx%d screen (the worst frame %.1f ms against %.1f ms)", r->run.over_budget, r->run.timed_frames, r->run.budget_us / 1000.0, base->run.over_budget, base->w, base->h, r->run.us_max / 1000.0, base->run.us_max / 1000.0);
    if (base->run.us_max == 0 || r->run.us_max < COST_FLOOR_US) return;
    double grow = (double)r->run.us_max / base->run.us_max, area = ((double)r->w * r->h) / ((double)base->w * base->h);
    if (grow > area * COST_SLACK)
        say(r, 0, "cost-growth", "the worst frame costs %.1f ms (frame %u), %.1fx the %.1f ms of the %dx%d screen, for %.1fx the screen area: the cost grows faster than the area", r->run.us_max / 1000.0, r->run.worst_frame, grow, base->run.us_max / 1000.0, base->w, base->h, area);
}
void sizes_judge(const SizesCtx *c, SizeRun *runs, int n) {
    const SizeRun *cost_base = NULL;                        /* Cost baseline: the smallest resized display. A catalog board has its own panel and chip, so board cost is not comparable. */
    for (int i = 0; i < n && !cost_base; i++) if (runs[i].cost_comparable) cost_base = &runs[i];
    for (int i = 0; i < n; i++) {
        SizeRun *r = &runs[i];
        Buf why = {0};
        report_pass(&r->rep, &why);
        for (char *p = strtok(why.p ? (char *)why.p : (char *)"", "\n"); p; p = strtok(NULL, "\n")) say(r, 1, "problem", "%.380s", p);
        buf_free(&why);
        if (r->run.load_failed) continue;
        judge_sites(c, r);
        if (i > 0) judge_bands(c, &runs[0], r);
        if (cost_base && cost_base != r) judge_cost(cost_base, r);
    }
}
int sizes_errors(const SizeRun *runs, int n) {
    int e = 0;
    for (int i = 0; i < n; i++) for (int k = 0; k < runs[i].nfind; k++) e += runs[i].finding[k].error;
    return e;
}

static const char *kind_name(int k) { return k == SZ_MIN ? "minimum" : k == SZ_LIST ? "list" : "board"; }
static const char *mode_name(int m) { return m == SCREEN_MIN ? "min" : m == SCREEN_FIXED ? "fixed" : "none"; }
static const char *line_of(const SizesCtx *c, const char *file, int line, size_t *n) {
    const char *p = c->prog->src, *end = p + c->prog->len;
    if (strcmp(file, "prog")) return NULL;
    for (int cur = 1; cur < line && p < end; cur++) { const char *e = memchr(p, '\n', (size_t)(end - p)); if (!e) return NULL; p = e + 1; }
    const char *nl = memchr(p, '\n', (size_t)(end - p));
    *n = (size_t)((nl ? nl : end) - p);
    return p < end ? p : NULL;
}
void sizes_json(const SizesCtx *c, const SizeRun *runs, int n, const char *skipped, Buf *o) {
    buf_str(o, "{\"tiny9\":\"" TINYK_VERSION "\",\"game\":"); json_str(o, c->path, strlen(c->path));
    buf_fmt(o, ",\"declared_screen\":{\"mode\":\"%s\",\"w\":%d,\"h\":%d,\"hint_zone\":%s},\"minimum\":{\"w\":%d,\"h\":%d,\"declared\":%s},\"base_board\":", mode_name(c->decl.mode), c->decl.w, c->decl.h, c->decl.hints ? "true" : "false", c->min_w, c->min_h, c->decl.mode != SCREEN_NONE ? "true" : "false");
    json_str(o, c->base_id, strlen(c->base_id));
    buf_str(o, ",\"skipped\":"); json_str(o, skipped, strlen(skipped));
    int errors = sizes_errors(runs, n), warnings = 0;
    for (int i = 0; i < n; i++) for (int k = 0; k < runs[i].nfind; k++) warnings += !runs[i].finding[k].error;
    buf_fmt(o, ",\"pass\":%s,\"errors\":%d,\"warnings\":%d,\"sizes\":[", errors ? "false" : "true", errors, warnings);
    for (int i = 0; i < n; i++) {
        const SizeRun *r = &runs[i]; const SimResult *s = &r->run;
        buf_fmt(o, "%s{\"width\":%d,\"height\":%d,\"asked_by\":\"%s\",\"board\":", i ? "," : "", r->w, r->h, kind_name(r->kind));
        json_str(o, r->id, strlen(r->id));
        buf_fmt(o, ",\"board_kind\":\"%s\"", r->real ? "catalog" : "resized");
        if (!r->real) { buf_str(o, ",\"resized_from\":"); json_str(o, c->base_id, strlen(c->base_id)); }
        buf_fmt(o, ",\"cost_comparable\":%s,\"frames_run\":%d,\"load_failed\":%s", r->cost_comparable ? "true" : "false", s->frames_run, s->load_failed ? "true" : "false");
        buf_fmt(o, ",\"chip\":{\"worst_ms\":%.3f,\"worst_frame\":%u,\"avg_ms\":%.3f,\"frames_over_budget\":%u,\"budget_ms\":%.2f}", s->us_max / 1000.0, s->worst_frame, s->timed_frames ? (double)s->us_sum / s->timed_frames / 1000.0 : 0.0, s->over_budget, s->budget_us / 1000.0);
        buf_fmt(o, ",\"inked_frames\":%d,\"flat_edge_band_share\":{", s->ink_frames);
        for (int e = 0; e < 4; e++) buf_fmt(o, "%s\"%s\":%.3f", e ? "," : "", EDGE[e], frac(s, e));
        buf_fmt(o, "},\"drawing_outside\":{\"calls_seen\":%ld,\"calls_outside\":%ld,\"calls_lost\":%ld,\"sites\":[", r->watch.draws, r->watch.outside, r->watch.lost);
        for (int k = 0; k < r->watch.n; k++) {
            const WatchSite *w = &r->watch.site[k]; size_t sl = 0; const char *sp = line_of(c, w->file, w->line, &sl);
            buf_str(o, k ? ",{\"file\":" : "{\"file\":"); json_str(o, site_file(c, w->file), strlen(site_file(c, w->file)));
            buf_fmt(o, ",\"line\":%d,\"call\":\"%s\",\"text\":%s,\"calls\":%ld,\"partly\":%ld,\"fully\":%ld,\"first_box\":[%d,%d,%d,%d],\"screen\":[%d,%d],\"source\":", w->line, w->call, w->text ? "true" : "false", w->calls, w->partly, w->fully, w->box[0], w->box[1], w->box[2], w->box[3], w->screen[0], w->screen[1]);
            if (sp) json_str(o, sp, sl > 160 ? 160 : sl); else buf_str(o, "null");
            buf_str(o, "}");
        }
        buf_str(o, "]},\"findings\":[");
        for (int k = 0; k < r->nfind; k++) {
            buf_fmt(o, "%s{\"level\":\"%s\",\"kind\":\"%s\",\"message\":", k ? "," : "", r->finding[k].error ? "error" : "warning", r->finding[k].kind);
            json_str(o, r->finding[k].msg, strlen(r->finding[k].msg)); buf_str(o, "}");
        }
        buf_str(o, "],\"screenshot\":"); if (r->shot[0]) json_str(o, r->shot, strlen(r->shot)); else buf_str(o, "null");
        buf_str(o, "}");
    }
    buf_str(o, "]}\n");
}
void sizes_text(const SizesCtx *c, const SizeRun *runs, int n, const char *skipped, Buf *o) {
    buf_fmt(o, "tiny9 check --sizes %s  (%s; minimum %dx%d %s; every size in a fresh process; a display that a catalog board has runs on that board, any other is %s with that display and no panel bus)\n", c->path, c->prog->kind_text, c->min_w, c->min_h,
            c->decl.mode == SCREEN_MIN ? "declared" : c->decl.mode == SCREEN_FIXED ? "(fixed screen, declared)" : "assumed: no `-- screen:` line", c->base_id);
    buf_str(o, "screen     from     board                       worst ms  over  flat bands L/T/R/B %  outside  verdict\n");
    for (int i = 0; i < n; i++) {
        const SizeRun *r = &runs[i]; const SimResult *s = &r->run;
        int err = 0; for (int k = 0; k < r->nfind; k++) err += r->finding[k].error;
        buf_fmt(o, "%4dx%-4d  %-7s  %-26s  %7.1f  %4u  %3.0f/%3.0f/%3.0f/%3.0f      %7ld  %s\n", r->w, r->h, kind_name(r->kind), r->real ? r->id : "resized base", s->us_max / 1000.0, s->over_budget, 100 * frac(s, 0), 100 * frac(s, 1), 100 * frac(s, 2), 100 * frac(s, 3), r->watch.outside, err ? "ERROR" : r->nfind ? "warnings" : "ok");
    }
    for (int i = 0; i < n; i++) for (int k = 0; k < runs[i].nfind; k++)
        buf_fmt(o, "%s %dx%d [%s]: %s\n", runs[i].finding[k].error ? "ERROR  " : "WARNING", runs[i].w, runs[i].h, runs[i].finding[k].kind, runs[i].finding[k].msg);
    if (skipped[0]) buf_fmt(o, "skipped (smaller than the minimum): %s\n", skipped);
    int errors = sizes_errors(runs, n);
    buf_fmt(o, "RESULT: %s (%d errors)\nscreenshots: size-<W>x<H>.png and sizes.json in the output folder\n", errors ? "FAIL" : "PASS", errors);
}
