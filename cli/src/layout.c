#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"

typedef struct { char kind; int val, line, in_draw; } Tok;      /* kind: 'N' integer (in val), 'S' screen size, 'O' arithmetic operator, 'c' drawing function name before its '(', 'x' other */
static const char *const DRAW[] = { "print", "text_scaled", "text_outline", "textbox", "rect", "rectfill", "rect_wh", "rectfill_wh", "rrect", "rrectfill", "circ", "circfill", "oval", "ovalfill",
                                    "line", "hline", "pset", "psetc", "tri", "trifill", "spr", "sspr", "rspr", "blit", "camera", "clip", "map", "tline" };
static int is_draw(const char *w, size_t n) { for (size_t i = 0; i < sizeof DRAW / sizeof *DRAW; i++) if (strlen(DRAW[i]) == n && !strncmp(DRAW[i], w, n)) return 1; return 0; }
static int big(int v) { return v == 400 || v == 399 || v == 240 || v == 239 || v == 200 || v == 120; }
static int small(int v) { return v == 128 || v == 64; }

/* `-- screen: 128x64` (or `min 128x64`) among the first comment lines: a game for a small display writes 128 and 64 on purpose */
static int declared_small(const char *s, size_t n) {
    for (size_t i = 0; i < n;) {
        size_t e = i; while (e < n && s[e] != '\n') e++;
        if (e - i < 2 || s[i] != '-' || s[i + 1] != '-') { if (e > i + 0 && !isspace((unsigned char)s[i])) return 0; i = e + 1; continue; }
        const char *k = strstr(s + i, "screen:");
        if (k && k < s + e) { k += 7; while (*k == ' ') k++; if (!strncmp(k, "min ", 4)) k += 4; return atoi(k) > 0 && atoi(k) <= 128; }
        i = e + 1;
    }
    return 0;
}

static Tok *scan(const char *s, size_t n, int *count) {
    Tok *t = malloc((n + 1) * sizeof *t);
    int nt = 0, line = 1, depth = 0, draw_next = 0;
    unsigned char stack[64] = {0};                                         /* Per open parenthesis: 1 if it opens a drawing call or is inside one. */
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\n') { line++; continue; }
        if (isspace(c)) continue;
        if (c == '-' && i + 1 < n && s[i + 1] == '-') {
            if (i + 3 < n && s[i + 2] == '[' && s[i + 3] == '[') { for (i += 4; i + 1 < n && !(s[i] == ']' && s[i + 1] == ']'); i++) line += s[i] == '\n'; i++; }
            else while (i + 1 < n && s[i + 1] != '\n') i++;
            continue;
        }
        Tok k = { 'x', 0, line, depth > 0 && depth <= 64 && stack[depth - 1] };
        if (c == '"' || c == '\'' || (c == '[' && i + 1 < n && s[i + 1] == '[')) {
            int longs = c == '[';
            for (i += longs ? 2 : 1; i < n && (longs ? !(s[i] == ']' && i + 1 < n && s[i + 1] == ']') : s[i] != c); i++) { if (s[i] == '\n') { line += longs; if (!longs) break; } else if (!longs && s[i] == '\\') i++; }
            if (longs) i++;
        } else if (isdigit(c) || (c == '.' && i + 1 < n && isdigit((unsigned char)s[i + 1]))) {
            size_t j = i; int whole = c != '.';
            while (j < n && (isalnum((unsigned char)s[j]) || s[j] == '.')) { if (s[j] == '.' || s[j] == 'x' || s[j] == 'X' || s[j] == 'e' || s[j] == 'E') whole = 0; j++; }
            if (whole) { k.kind = 'N'; k.val = atoi(s + i); }
            i = j - 1;
        } else if (isalpha(c) || c == '_') {
            size_t j = i; while (j < n && (isalnum((unsigned char)s[j]) || s[j] == '_')) j++;
            size_t w = j - i; size_t q = j; while (q < n && (s[q] == ' ' || s[q] == '\t')) q++;
            int field = nt && t[nt - 1].kind == 'x' && t[nt - 1].val == '.', method = nt && t[nt - 1].kind == 'x' && t[nt - 1].val == ':', defn = nt && t[nt - 1].kind == 'x' && t[nt - 1].val == 'F';
            if ((w == 8 && !strncmp(s + i, "SCREEN_W", 8)) || (w == 8 && !strncmp(s + i, "SCREEN_H", 8))) k.kind = 'S';
            else if (((w == 5 && !strncmp(s + i, "width", 5)) || (w == 6 && !strncmp(s + i, "height", 6))) && !field && !method && q + 1 < n && s[q] == '(' && s[q + 1] == ')') { k.kind = 'S'; j = q + 2; }
            else if (is_draw(s + i, w) && !field && !method && !defn && q < n && s[q] == '(') k.kind = 'c';
            else if (w == 8 && !strncmp(s + i, "function", 8)) { k.val = 'F'; }
            i = j - 1;
        } else if (c == '(') {
            if (depth < 64) stack[depth] = (unsigned char)(draw_next || (depth > 0 && stack[depth - 1]));
            depth++;
            draw_next = 0;
        } else if (c == ')') { if (depth > 0) depth--; }
        else if (strchr("+-*/%^", c)) { k.kind = 'O'; if (c == '/' && i + 1 < n && s[i + 1] == '/') i++; }
        else if (c == '.' || c == ':') k.val = c;
        if (k.kind == 'c') draw_next = 1;
        t[nt++] = k;
    }
    *count = nt;
    return t;
}

void layout_literals(const char *src, size_t n, const char *file, LayoutLits *r) {
    int nt, small_game = declared_small(src, n);
    Tok *t = scan(src, n, &nt);
    for (int i = 0; i < nt; i++) {
        if (t[i].kind != 'N' || !(big(t[i].val) || (small(t[i].val) && !small_game))) continue;
        int next_to_screen = (i >= 2 && t[i - 1].kind == 'O' && t[i - 2].kind == 'S') || (i + 2 < nt && t[i + 1].kind == 'O' && t[i + 2].kind == 'S');
        int line_screen = 0, next_to_op = (i && t[i - 1].kind == 'O') || (i + 1 < nt && t[i + 1].kind == 'O');
        for (int k = i; k >= 0 && t[k].line == t[i].line; k--) line_screen |= t[k].kind == 'S';
        for (int k = i; k < nt && t[k].line == t[i].line; k++) line_screen |= t[k].kind == 'S';
        int hit = small(t[i].val) ? next_to_screen : (t[i].in_draw || next_to_screen || (line_screen && next_to_op));
        if (!hit) continue;
        if (r->count && r->last_line == t[i].line && !strcmp(r->last_file, file ? file : "")) continue;
        r->count++; r->last_line = t[i].line; snprintf(r->last_file, sizeof r->last_file, "%s", file ? file : "");
        if (r->shown < 3) {
            const char *f = strrchr(r->last_file, '/'); f = f ? f + 1 : r->last_file;
            size_t at = strlen(r->list);
            snprintf(r->list + at, sizeof r->list - at, "%s%s:%d (%d)", r->shown ? ", " : "", f, t[i].line, t[i].val);
            r->shown++;
        }
    }
    free(t);
}
int layout_warning(const LayoutLits *r, char *out, size_t cap) {
    if (!r->count) return 0;
    snprintf(out, cap, "screen size as a number in %d place%s: %s%s. Lay out from SCREEN_W and SCREEN_H in one table, declare `-- screen: min WxH`, test with `tiny9 check --sizes`",
             r->count, r->count == 1 ? "" : "s", r->list, r->count > r->shown ? ", ..." : "");
    return 1;
}
