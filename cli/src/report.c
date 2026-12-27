#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"
#include "help.h"

typedef struct { char kind[16], name[64], msg[200]; } Note;
typedef struct { int count, line; char msg[300], src[200]; } RtErr;
typedef struct { Note notes[64]; int nn; RtErr errs[16]; int ne; } Log;

static void classify(const char *m, Note *n) {
    snprintf(n->msg, sizeof n->msg, "%s", m); n->name[0] = 0;
    const char *p;
    if (strstr(m, "did not load as written; repaired")) { snprintf(n->kind, sizeof n->kind, "repaired"); return; }
    if (!strncmp(m, "data: no blob ", 14)) { snprintf(n->kind, sizeof n->kind, "missing-blob"); return; }
    if ((p = strstr(m, "() is not defined"))) snprintf(n->kind, sizeof n->kind, "undefined");
    else if ((p = strstr(m, "() is not available on Tiny9"))) snprintf(n->kind, sizeof n->kind, "unavailable");
    else if (!strncmp(m, "sfx(\"", 5)) { snprintf(n->kind, sizeof n->kind, "sfx-name"); p = m + 5; }
    else if (!strncmp(m, "music(n)", 8) || !strncmp(m, "spr(n", 5)) { snprintf(n->kind, sizeof n->kind, "unavailable"); p = NULL; snprintf(n->name, sizeof n->name, "%.*s", !strncmp(m, "music", 5) ? 8 : 5, m); return; }
    else { snprintf(n->kind, sizeof n->kind, "other"); return; }
    if (n->kind[0] == 's') { size_t k = strcspn(p, "\""); snprintf(n->name, sizeof n->name, "%.*s", (int)k, p); return; }
    size_t k = (size_t)(p - m); if (k > sizeof n->name - 1) k = sizeof n->name - 1;
    memcpy(n->name, m, k); n->name[k] = 0;
}
static int init_stopped(const char *m) { return !strncmp(m, "_init stopped: ", 15); }
static const char *err_text(const char *m) { return init_stopped(m) ? m : m + 9; }
static void parse_log(const char *log, Log *L) {
    memset(L, 0, sizeof *L);
    char *copy = strdup(log ? log : ""), *save = NULL;
    for (char *ln = strtok_r(copy, "\n", &save); ln; ln = strtok_r(NULL, "\n", &save)) {
        if (!strncmp(ln, "[tiny9] error in _", 18) || !strncmp(ln, "[tiny9] _init stopped: ", 23)) {
            const char *m = ln + 8; int dup = 0;
            for (int i = 0; i < L->ne; i++) if (!strncmp(L->errs[i].msg, m, sizeof L->errs[i].msg - 1)) { L->errs[i].count++; dup = 1; }
            if (!dup && L->ne < 16) { RtErr *e = &L->errs[L->ne++]; e->count = 1; e->line = 0; snprintf(e->msg, sizeof e->msg, "%s", m); }
        } else if (!strncmp(ln, "[tiny9]   ", 10)) {
            RtErr *e = L->ne ? &L->errs[L->ne - 1] : NULL;
            if (e && !e->line && !strncmp(ln + 10, "line ", 5)) { e->line = atoi(ln + 15); const char *c = strchr(ln + 15, ':'); if (c) snprintf(e->src, sizeof e->src, "%s", c + 2 > ln + strlen(ln) ? "" : c + 2); }
        } else if (!strncmp(ln, "[tiny9] ", 8) && L->nn < 64) {
            Note n; classify(ln + 8, &n);
            int dup = 0; for (int i = 0; i < L->nn; i++) if (!strcmp(L->notes[i].msg, n.msg)) dup = 1;
            if (!dup) L->notes[L->nn++] = n;
        }
    }
    free(copy);
}
static int msg_line(const char *m) {
    for (const char *p = m; *p; p++)
        if (*p == ':' && isdigit((unsigned char)p[1])) { char *e; long v = strtol(p + 1, &e, 10); if (*e == ':') return (int)v; }
    return 0;
}
static void excerpt(const Report *r, int line, Buf *o) {
    buf_str(o, "[");
    int cur = 1, first = 1; const char *p = r->src, *end = r->src + r->len;
    while (p <= end && cur <= line + 2) {
        const char *e = memchr(p, '\n', (size_t)(end - p)); if (!e) e = end;
        if (cur >= line - 2) {
            if (!first) buf_str(o, ",");
            first = 0; buf_fmt(o, "{\"line\":%d,\"at\":%s,\"text\":", cur, cur == line ? "true" : "false");
            json_str(o, p, (size_t)(e - p) > 160 ? 160 : (size_t)(e - p)); buf_str(o, "}");
        }
        if (e == end) break;
        p = e + 1; cur++;
    }
    buf_str(o, "]");
}
static int opened_at(const char *m) { const char *p = strstr(m, "at line "); return p ? atoi(p + 8) : 0; }
static void err_obj(const Report *r, const char *msg, Buf *o) {
    int ln = msg_line(msg);
    buf_str(o, "{\"message\":"); json_str(o, msg, strlen(msg)); buf_fmt(o, ",\"line\":%d,\"excerpt\":", ln);
    if (ln) excerpt(r, ln, o); else buf_str(o, "[]");
    if (opened_at(msg)) { buf_fmt(o, ",\"opened_at\":{\"line\":%d,\"excerpt\":", opened_at(msg)); excerpt(r, opened_at(msg), o); buf_str(o, "}"); }
    buf_str(o, "}");
}
static const char *src_line(const Report *r, int line, size_t *n) {
    const char *p = r->src, *end = r->src + r->len;
    for (int cur = 1; cur < line && p < end; cur++) { const char *e = memchr(p, '\n', (size_t)(end - p)); if (!e) return NULL; p = e + 1; }
    const char *e = memchr(p, '\n', (size_t)(end - p));
    *n = (size_t)((e ? e : end) - p);
    return p < end ? p : NULL;
}
static int unknown_fns(const Log *L, Buf *o) {
    int k = 0;
    buf_str(o, "[");
    for (int i = 0; i < L->nn; i++) if (!strcmp(L->notes[i].kind, "undefined") || !strcmp(L->notes[i].kind, "unavailable")) {
        if (k++) buf_str(o, ",");
        json_str(o, L->notes[i].name, strlen(L->notes[i].name));
    }
    buf_str(o, "]");
    return k;
}
static int responsive(const Report *r) { int d = 0, n = r->run.nhashes < r->idle.nhashes ? r->run.nhashes : r->idle.nhashes;
    for (int i = 0; i < n; i++) d += r->run.hashes[i] != r->idle.hashes[i]; return d + abs(r->run.nhashes - r->idle.nhashes); }
static int is_lua(const Report *r) { return !r->kind[0] || !strncmp(r->kind, "Lua", 3); }
static int help_warnings(const SimResult *s, int lua, char out[13][240]) {
    static const char *const key[2] = { "how", "controls" };
    static const int bit[2] = { TC_HELP_HOW, TC_HELP_CONTROLS }, max[2] = { TC_CART_HOW_MAX, TC_CART_CONTROLS_MAX };
    int n = 0;
    char miss[64] = "";
    for (int i = 0; i < 2; i++) if (!(s->help_present & bit[i])) snprintf(miss + strlen(miss), sizeof miss - strlen(miss), "%s%s", miss[0] ? ", " : "", key[i]);
    if (miss[0]) snprintf(out[n++], 240, "no How to play text: %s. %s (ai.md \"Help and capabilities\")", miss, lua ? "Put `-- how: ...` (one short item per line) and `-- controls: A=jump B=fire` comment lines at the top of the file" : "Give the cart's How to play fields: tools/pack.py --how (one short item per line) and --controls");
    for (int i = 0; i < 2; i++) if (s->help_cut & bit[i]) snprintf(out[n++], 240, "the %s text is longer than %d bytes and was cut", key[i], max[i]);
    if (s->help_long) snprintf(out[n++], 240, "long How to play text (first: \"%s\"): each %s is one item of at most %d words, like `Ⓑ ring: dotted blocks turn solid` (ai.md \"Help and capabilities\")", s->help_long_text, lua ? "`-- how:` line" : "line of the cart's how field", TC_HELP_ITEM_WORDS);
    if (s->help_cut & TC_HELP_DIFF) snprintf(out[n++], 240, "the `-- difficulty:` line was dropped: it must be 2 to %d names of up to %d bytes each, %d bytes in all (ai.md \"Difficulty\")", TC_DIFF_NAMES, TC_DIFF_NAME_MAX, TC_CART_DIFF_MAX);
    if (s->diff_unused) snprintf(out[n++], 240, "declares -- difficulty: but never calls difficulty(): the menu shows no Difficulty row until the game reads it; read it where the game uses it, or remove the line (ai.md \"Difficulty\")");
    if (s->hints_missing) snprintf(out[n++], 240, "the game reads 3 or more of the A B X Y buttons and never calls hints(): if their meaning changes between screens, put `-- hints: yes` at the top and call hints{A = \"place\", B = \"delete\"} on each change (ai.md \"Button hints\")");
    if (s->hints_undeclared) snprintf(out[n++], 240, "hints() is called but the program does not declare the hint zone, so nothing is drawn: put `-- hints: yes` at the top of the file; the screen is then 12 rows shorter (ai.md \"Button hints\")");
    if (s->hints_unused) snprintf(out[n++], 240, "declares the hint zone but never calls hints(): the 12 rows at the bottom stay empty, so remove `-- hints: yes` or call hints{...} (ai.md \"Button hints\")");
    if (s->hints_long[0]) snprintf(out[n++], 240, "hints() label \"%.60s\" is longer than 2 words and was cut: each label is a verb of 1 or 2 words (ai.md \"Button hints\")", s->hints_long);
    if (s->flicker_px) snprintf(out[n++], 240, "dots flicker: %d px of fine dots swap ink and paper on every frame: move a dot pattern by an even number of pixels a frame, or fill with solid ink or paper", s->flicker_px);
    if (s->help_cut & TC_HELP_MADE) snprintf(out[n++], 240, "the `-- made-with:` line was dropped: it must be one line of up to %d bytes (ai.md \"Help and capabilities\")", TC_CART_MADE_MAX);
    return n;
}
static int layout_text(const Report *r, char *out, size_t cap) {
    LayoutLits t; memset(&t, 0, sizeof t);
    layout_literals(r->src, r->len, r->path ? r->path : "game", &t);
    for (int i = 0; i < r->nmods; i++) layout_literals(r->mod_src[i], r->mod_len[i], r->mod_name[i], &t);
    return layout_warning(&t, out, cap);
}
static int text_warning(const Report *r, char *out, size_t cap) {
    int mw = r->max_words > 0 ? r->max_words : 6; LongText t; memset(&t, 0, sizeof t);
    long_text(r->src, r->len, r->path, mw, &t);
    for (int i = 0; i < r->nmods; i++) long_text(r->mod_src[i], r->mod_len[i], r->mod_name[i], mw, &t);
    return long_text_warning(&t, mw, out, cap);
}
static double achieved_fps(const SimResult *s) { return s->period_sum_us ? 1e6 * (s->timed_frames ? s->timed_frames : 1) / (double)s->period_sum_us : (double)s->fps; }
static int confined(const SimResult *s) { return s->w >= 400 && s->ink_max > 0 && s->bbox[2] < 128 && s->bbox[3] < 128; }

/* True when the emulator is too slow for the frame budget of the board. This is not a fault of the game. */
static int needs_faster_path(const Report *r) {
    const SimResult *s = &r->run;
    return r->interpreter && !s->estimated && s->timed_frames >= 30 && s->over_budget * 2 > (uint32_t)s->timed_frames && (long)s->us_max > 2 * s->budget_us;
}

static int too_slow(const SimResult *s) { return s->timed_frames >= 30 && s->over_surely * 20 > (uint32_t)s->timed_frames; }

int report_pass(const Report *r, Buf *why) {
    const SimResult *s = &r->run; Log L; parse_log(r->log, &L); int bad = 0;
#define PROB(...) do { bad++; if (why) { buf_fmt(why, __VA_ARGS__); buf_str(why, "\n"); } } while (0)
    if (r->zone_msg[0]) PROB("%s", r->zone_msg);
    if (s->load_failed && r->zone_msg[0]) return 0;
    if (s->load_failed) { PROB("the file does not load: %.200s", s->load_msg); return 0; }
    if (r->syntax_msg[0]) PROB("syntax error (the engine repaired the text and ran it, which hides the real fault): %.200s", r->syntax_msg);
    for (int i = 0; i < L.ne; i++) {
        const char *sep = L.errs[i].src[0] ? " | line: " : "";
        if (init_stopped(L.errs[i].msg)) PROB("%.200s%s%.80s", L.errs[i].msg, sep, L.errs[i].src);
        else PROB("runtime error (%dx): %.200s%s%.80s", L.errs[i].count, err_text(L.errs[i].msg), sep, L.errs[i].src);
    }
    if (s->run_error[0]) PROB("the program stopped: %.200s", s->run_error);
    for (int i = 0; i < L.nn; i++) if (!strcmp(L.notes[i].kind, "undefined") || !strcmp(L.notes[i].kind, "unavailable")) PROB("%s", L.notes[i].msg);
    for (int i = 0; i < L.nn; i++) if (!strcmp(L.notes[i].kind, "missing-blob")) PROB("%s", L.notes[i].msg);
    if (s->heap_cap && s->heap_peak > s->heap_cap) PROB("the Lua heap peaked at %u KB, over the %u KB of this board (device figures: 32-bit pointers; the leases of the program are counted)", (unsigned)(s->heap_peak >> 10), (unsigned)(s->heap_cap >> 10));
    if (s->ink_max == 0 || (s->distinct <= 1 && s->frames_run >= 60)) PROB("the screen is blank or never changes");
    if (confined(s)) PROB("everything is drawn inside the top-left 128x128 (the screen is %dx%d)", s->w, s->h);
    if (s->kbd_stuck) PROB("the system keyboard was open at frame %d and no record of the input script answered it (add `%d text:...; %d done` or `%d cancel` to --keys; `tiny9 docs input`)", s->kbd_stuck - 1, s->kbd_stuck - 1, s->kbd_stuck - 1, s->kbd_stuck - 1);
    if (r->has_input && r->have_idle && responsive(r) == 0) PROB("the screen does not react to the input given");
    if (too_slow(s) && !needs_faster_path(r)) PROB("too slow on the %s chip model: %u of %d frames cost more than the %.1f ms budget (worst %.1f ms at frame %u%s)", r->profile, s->over_surely, s->timed_frames, s->budget_us / 1000.0, s->us_max * (s->estimated ? SIM_EST_LOW / 100.0 : 1) / 1000.0, s->worst_frame, s->estimated ? ", at the low end of the estimate for machine code" : "");
    return bad == 0;
}
static void note_name(int hz, char out[8]) {
    static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int m = 0;
    if (hz > 0) { double x = 69 + 12 * log2(hz / 440.0); m = (int)(x + (x < 0 ? -0.5 : 0.5)); }
    snprintf(out, 8, "%s%d", N[((m % 12) + 12) % 12], m / 12 - 1);
}

static void songs_json(const SimResult *s, Buf *o) {
    buf_str(o, ",\"music\":[");
    for (int k = 0; k < s->nsongs; k++) {
        buf_fmt(o, "%s{\"seconds\":%.2f,\"tracks\":[", k ? "," : "", s->songs[k].ms / 1000.0);
        for (int t = 0, f = 0; t < s->songs[k].ntrk; t++) {
            if (!s->songs[k].notes[t]) continue;
            char lo[8], hi[8];
            note_name(s->songs[k].lo[t], lo); note_name(s->songs[k].hi[t], hi);
            buf_fmt(o, "%s{\"track\":%d,\"notes\":%d,\"low\":\"%s\",\"high\":\"%s\",\"low_hz\":%d,\"high_hz\":%d}", f++ ? "," : "", t + 1, s->songs[k].notes[t], lo, hi, s->songs[k].lo[t], s->songs[k].hi[t]);
        }
        buf_str(o, "]}");
    }
    buf_str(o, "]");
}

static void songs_text(const SimResult *s, Buf *o) {
    for (int k = 0; k < s->nsongs; k++) {
        buf_fmt(o, "music: song %d: %.1f s", k + 1, s->songs[k].ms / 1000.0);
        for (int t = 0; t < s->songs[k].ntrk; t++) {
            if (!s->songs[k].notes[t]) continue;
            char lo[8], hi[8];
            note_name(s->songs[k].lo[t], lo); note_name(s->songs[k].hi[t], hi);
            buf_fmt(o, "; track %d %s..%s (%d notes)", t + 1, lo, hi, s->songs[k].notes[t]);
        }
        buf_str(o, "\n");
    }
}

void report_json(const Report *r, Buf *o) {
    const SimResult *s = &r->run; Log L; parse_log(r->log, &L);
    Buf why = {0}; int pass = report_pass(r, &why);
    buf_str(o, "{\"tiny9\":\"" TINYK_VERSION "\",\"game\":"); json_str(o, r->path, strlen(r->path));
    buf_str(o, ",\"kind\":"); json_str(o, r->kind, strlen(r->kind));
    buf_fmt(o, ",\"min_engine\":%d", r->min_engine);
    buf_fmt(o, ",\"bytes\":%zu,\"board\":\"%s\",\"pass\":%s,\"problems\":[", r->len, r->profile, pass ? "true" : "false");
    int first = 1; for (char *p = strtok((char *)why.p ? (char *)why.p : (char *)"", "\n"); p; p = strtok(NULL, "\n")) { if (!first) buf_str(o, ","); first = 0; json_str(o, p, strlen(p)); }
    buf_str(o, "],\"load_error\":");
    if (!s->load_failed) buf_str(o, "null");
    else err_obj(r, s->load_msg, o);
    buf_str(o, ",\"syntax_error\":"); if (r->syntax_msg[0]) err_obj(r, r->syntax_msg, o); else buf_str(o, "null");
    buf_str(o, ",\"runtime_errors\":[");
    for (int i = 0; i < L.ne; i++) { if (i) buf_str(o, ","); int el = L.errs[i].line ? L.errs[i].line : msg_line(L.errs[i].msg); size_t sl; const char *sp = L.errs[i].src[0] ? NULL : el ? src_line(r, el, &sl) : NULL;
        if (sp) snprintf(L.errs[i].src, sizeof L.errs[i].src, "%.*s", (int)(sl > 160 ? 160 : sl), sp);
        buf_fmt(o, "{\"count\":%d,\"line\":%d,\"message\":", L.errs[i].count, el); json_str(o, err_text(L.errs[i].msg), strlen(err_text(L.errs[i].msg))); buf_str(o, ",\"source\":"); json_str(o, L.errs[i].src, strlen(L.errs[i].src)); buf_str(o, "}"); }
    buf_str(o, "],\"run_error\":"); if (s->run_error[0]) json_str(o, s->run_error, strlen(s->run_error)); else buf_str(o, "null");
    buf_str(o, ",\"tolerance_notes\":[");
    for (int i = 0; i < L.nn; i++) { if (i) buf_str(o, ","); buf_fmt(o, "{\"kind\":\"%s\",\"name\":", L.notes[i].kind); json_str(o, L.notes[i].name, strlen(L.notes[i].name)); buf_str(o, ",\"message\":"); json_str(o, L.notes[i].msg, strlen(L.notes[i].msg));
        const char *at = strstr(L.notes[i].msg, " at line "); size_t sl;
        if (at) { int ln = atoi(at + 9); const char *sp = src_line(r, ln, &sl); buf_fmt(o, ",\"line\":%d,\"source\":", ln); if (sp) json_str(o, sp, sl > 160 ? 160 : sl); else buf_str(o, "null"); }
        buf_str(o, "}"); }
    buf_str(o, "],\"unknown_functions\":"); unknown_fns(&L, o);
    char hw[15][240]; int nhw = s->load_failed ? 0 : help_warnings(s, is_lua(r), hw);
    if (!s->load_failed && ragged_sprites(r->src, r->len, hw[nhw], sizeof hw[nhw])) nhw++;
    if (!s->load_failed && text_warning(r, hw[nhw], sizeof hw[nhw])) nhw++;
    if (!s->load_failed && layout_text(r, hw[nhw], sizeof hw[nhw])) nhw++;
    buf_str(o, ",\"warnings\":[");
    for (int i = 0; i < nhw; i++) { if (i) buf_str(o, ","); json_str(o, hw[i], strlen(hw[i])); }
    buf_str(o, "]");
    if (!s->load_failed) {
        int n = s->timed_frames ? s->timed_frames : 1;
        char est[160] = "null";
        if (s->estimated) snprintf(est, sizeof est, "{\"why\":\"the board runs this program as machine code\",\"board_low\":%.2f,\"board_high\":%.2f}", SIM_EST_LOW / 100.0, SIM_EST_HIGH / 100.0);   /* board_low and board_high are factors on the ms values of the report. */
        buf_fmt(o, ",\"fps\":%d,\"frames_run\":%d,\"chip\":{\"model\":\"%s\",\"budget_ms\":%.2f,\"avg_ms\":%.3f,\"worst_ms\":%.3f,\"worst_frame\":%u,\"frames_over_budget\":%u,\"estimate\":%s,\"panel_full_ms\":%.2f,\"panel_avg_ms\":%.3f,\"panel_max_ms\":%.3f,\"frames_bus_limited\":%u,\"max_refresh_hz\":%u,\"achieved_fps\":%.1f,\"vm_instructions_avg\":%llu,\"vm_instructions_max\":%u}",
            s->fps, s->frames_run, s->chip_profile, s->budget_us / 1000.0, (double)s->us_sum / n / 1000.0, s->us_max / 1000.0, s->worst_frame, s->over_budget, est, s->panel_full_us / 1000.0, (double)s->panel_sum_us / n / 1000.0, s->panel_max_us / 1000.0, s->bus_limited, s->max_refresh_hz, achieved_fps(s), (unsigned long long)(s->instr_sum / (uint64_t)n), s->instr_max);
        buf_fmt(o, ",\"memory\":{\"heap_peak_kb\":%u,\"heap_kb\":%u,\"pool_used_kb\":%u,\"pool_kb\":%u,\"code_in_heap_kb\":%u}", (unsigned)(s->heap_peak >> 10), (unsigned)(s->heap_cap >> 10), (unsigned)(s->pool_used >> 10), (unsigned)(s->pool_cap >> 10), (unsigned)(s->code_in_heap >> 10));
        buf_fmt(o, ",\"screen\":{\"width\":%d,\"height\":%d,\"frames_with_a_change\":%d,\"distinct_images\":%d,\"ink_pixels_max\":%d,\"ink_bbox\":", s->w, s->h, s->changes, s->distinct, s->ink_max);
        if (s->bbox[2] < 0) buf_str(o, "null"); else buf_fmt(o, "[%d,%d,%d,%d]", s->bbox[0], s->bbox[1], s->bbox[2], s->bbox[3]);
        buf_fmt(o, ",\"blank\":%s,\"confined_to_128\":%s,\"changed_with_input\":", s->ink_max == 0 || s->distinct <= 1 ? "true" : "false", confined(s) ? "true" : "false");
        if (r->has_input && r->have_idle) buf_fmt(o, "%s,\"frames_differing_from_idle\":%d", responsive(r) ? "true" : "false", responsive(r)); else buf_str(o, "null");
        buf_fmt(o, "},\"keyboard\":{\"answers\":%d,\"auto_answers\":%d,\"stuck_frame\":", s->kbd_answers, s->kbd_auto_answers);
        if (s->kbd_stuck) buf_fmt(o, "%d", s->kbd_stuck - 1); else buf_str(o, "null");
        buf_fmt(o, "},\"sound\":{\"sounds_started\":%d,\"frames_audible\":%d", s->onsets, s->audible_frames);
        songs_json(s, o);
        buf_str(o, "},\"shots\":[");
        for (int i = 0; i < r->nshots; i++) { if (i) buf_str(o, ","); json_str(o, r->shots[i], strlen(r->shots[i])); }
        buf_str(o, "]");
    }
    buf_str(o, "}\n"); buf_free(&why);
}
static int warning_list(const Report *r, const Log *L, Buf *o) {
    const SimResult *s = &r->run; int w = 0;
    for (int i = 0; i < L->nn; i++) if (strcmp(L->notes[i].kind, "undefined") && strcmp(L->notes[i].kind, "unavailable") && strcmp(L->notes[i].kind, "repaired") && strcmp(L->notes[i].kind, "missing-blob")) { if (!w++) buf_str(o, "WARNINGS (the engine tolerated these):\n"); buf_fmt(o, "  - %.160s\n", L->notes[i].msg); }
    char hw[15][240]; int nhw = help_warnings(s, is_lua(r), hw);
    if (ragged_sprites(r->src, r->len, hw[nhw], sizeof hw[nhw])) nhw++;
    if (text_warning(r, hw[nhw], sizeof hw[nhw])) nhw++;
    if (layout_text(r, hw[nhw], sizeof hw[nhw])) nhw++;
    for (int i = 0; i < nhw; i++) { if (!w++) buf_str(o, "WARNINGS (the engine tolerated these):\n"); buf_fmt(o, "  - %s\n", hw[i]); }
    if (s->over_budget && !too_slow(s)) { if (!w++) buf_str(o, "WARNINGS (the engine tolerated these):\n"); buf_fmt(o, "  - %u of %d frames cost more than the %.1f ms chip budget (worst %.1f ms at frame %u%s)\n", s->over_budget, s->timed_frames, s->budget_us / 1000.0, s->us_max / 1000.0, s->worst_frame, s->estimated ? ", an estimate" : ""); }
    return w;
}
void report_issues(const Report *r, Buf *o, int counts[2]) {
    const SimResult *s = &r->run; Buf why = {0}; int pass = report_pass(r, &why); Log L; parse_log(r->log, &L);
    counts[0] = counts[1] = 0;
    for (const char *p = (const char *)why.p; p && *p; p++) counts[0] += *p == '\n';
    buf_fmt(o, "RESULT: %s\n", pass ? "PASS" : "FAIL");
    if (needs_faster_path(r)) buf_fmt(o, "needs a faster execution path on this board\n");
    if (why.n) { buf_str(o, "PROBLEMS (fix these first):\n"); for (char *p = strtok((char *)why.p, "\n"); p; p = strtok(NULL, "\n")) buf_fmt(o, "  - %s\n", p); }
    if (s->load_failed || r->syntax_msg[0]) {
        int ln = msg_line(s->load_failed ? s->load_msg : r->syntax_msg); size_t sl; const char *sp = ln ? src_line(r, ln, &sl) : NULL;
        if (sp) buf_fmt(o, "  line %d: %.*s\n", ln, (int)(sl > 120 ? 120 : sl), sp);
        int oa = opened_at(s->load_failed ? s->load_msg : r->syntax_msg); const char *op = oa ? src_line(r, oa, &sl) : NULL;
        if (op) buf_fmt(o, "  line %d (the block it left open): %.*s\n", oa, (int)(sl > 120 ? 120 : sl), op);
    }
    if (!s->load_failed) counts[1] = warning_list(r, &L, o);
    buf_free(&why);
}
void report_text(const Report *r, Buf *o) {
    const SimResult *s = &r->run;
    buf_fmt(o, "tiny9 check %s  (%s%s%s, %d frames, %d fps)\n", r->path, r->kind, r->kind[0] ? "; " : "", r->profile, s->frames_run, s->fps);
    int counts[2];
    report_issues(r, o, counts);
    if (s->load_failed) return;
    int n = s->timed_frames ? s->timed_frames : 1;
    buf_fmt(o, "chip model: avg %.2f ms, worst %.2f ms (frame %u), budget %.1f ms, %u frames over", (double)s->us_sum / n / 1000.0, s->us_max / 1000.0, s->worst_frame, s->budget_us / 1000.0, s->over_budget);
    if (s->instr_max) buf_fmt(o, "; Lua instructions avg %llu max %u", (unsigned long long)(s->instr_sum / (uint64_t)n), s->instr_max);
    buf_str(o, "\n");
    if (s->estimated) buf_fmt(o, "  an estimate: the board runs this program as machine code. Its time is usually %.2f to %.2f of the numbers above (avg %.1f to %.1f ms, worst %.1f to %.1f ms), 1.5 in the worst of the 11 programs measured\n",
        SIM_EST_LOW / 100.0, SIM_EST_HIGH / 100.0, (double)s->us_sum / n / 1000.0 * SIM_EST_LOW / 100, (double)s->us_sum / n / 1000.0 * SIM_EST_HIGH / 100, s->us_max / 1000.0 * SIM_EST_LOW / 100, s->us_max / 1000.0 * SIM_EST_HIGH / 100);
    char cap[48] = "";
    if (s->max_refresh_hz) snprintf(cap, sizeof cap, ", panel refresh capped at %u Hz", s->max_refresh_hz);
    if (s->panel_full_us) buf_fmt(o, "panel bus: transfer avg %.2f ms, worst %.2f ms per frame (a full frame is %.1f ms on this board)%s; %u of %d frames limited by the bus; achieved %.1f fps of %d (the budget verdict above is the computing time only)\n",
        (double)s->panel_sum_us / n / 1000.0, s->panel_max_us / 1000.0, s->panel_full_us / 1000.0, cap, s->bus_limited, n, achieved_fps(s), s->fps);
    buf_fmt(o, "screen: %d distinct images, ink bbox ", s->distinct);
    if (s->bbox[2] < 0) buf_str(o, "none"); else buf_fmt(o, "%d,%d-%d,%d", s->bbox[0], s->bbox[1], s->bbox[2], s->bbox[3]);
    if (r->has_input && r->have_idle) buf_fmt(o, ", input changes the screen: %s (%d frames differ from idle)", responsive(r) ? "yes" : "NO", responsive(r));
    buf_fmt(o, "\nsound: %d sounds started\n", s->onsets);
    if (s->kbd_auto_answers) buf_fmt(o, "system keyboard: the check answered it %d times (typed AAA123, the keyboard keeps what it takes, then Done)\n", s->kbd_auto_answers);
    if (s->kbd_answers > s->kbd_auto_answers) buf_fmt(o, "system keyboard: the input script answered it %d times\n", s->kbd_answers - s->kbd_auto_answers);
    if (r->min_engine) buf_fmt(o, "min engine: %d (the lowest engine version that has every engine name the program uses; `tiny9 pack` writes it into the cart)\n", r->min_engine);
    songs_text(s, o);
}
