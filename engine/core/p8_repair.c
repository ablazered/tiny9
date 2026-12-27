/* p8_repair.c - a program that does not load is repaired from its text and loaded again; the repairs are tried in a fixed order, each one is
 * kept only if the result compiles, and the first working set wins (it is named on the debug console). Line numbers do not move: nothing is
 * inserted between lines, only at a line's end or at the end of the file, so error lines and notes keep pointing at the model's text.
 *   comments  a line that starts with `//` or `#` is a comment (`#include` too, with a note) (JS/Python/C habit; `//` inside an expression is integer division and is never touched)
 *   elseif    `else if c then ... end` written where `elseif` was meant (one `end` too few): `else if` on one line becomes `elseif`
 *   close     the file ends early (cut-off answer): the missing `end`, `until true`, `}`, `)` or closing quote is appended until it compiles
 *   entry     (after a program loads but defines no _init/_update/_draw) `local function _update()` defines the global instead */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lauxlib.h"
#include "lua_p8.h"
#include "p8.h"

typedef struct { char *p; size_t n, cap; } Text;

static int text_put(Text *t, const char *s, size_t n) {
    if (t->n + n + 1 > t->cap) {
        size_t cap = (t->cap ? t->cap * 2 : 1024) + n;
        char *p = realloc(t->p, cap);
        if (!p) return 0;
        t->p = p; t->cap = cap;
    }
    memcpy(t->p + t->n, s, n);
    t->n += n;
    t->p[t->n] = 0;
    return 1;
}

static int is_word(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

/* Return the long bracket level + 1 at i, or 0 if no long bracket opens there. */
static size_t long_open(const char *s, size_t n, size_t i) {
    size_t k = i + 1, eq = 0;
    if (i >= n || s[i] != '[') return 0;
    while (k < n && s[k] == '=') { k++; eq++; }
    return k < n && s[k] == '[' ? eq + 1 : 0;
}

static size_t long_end(const char *s, size_t n, size_t i, size_t eq) {
    for (; i < n; i++) {
        size_t q = i + 1, e = 0;
        if (s[i] != ']') continue;
        while (q < n && s[q] == '=') { q++; e++; }
        if (q < n && s[q] == ']' && e == eq) return q + 1;
    }
    return n;
}

static char *code_mask(const char *s, size_t n) {
    char *m = calloc(n + 1, 1);
    size_t i = 0;
    while (m && i < n) {
        size_t lv;
        if (s[i] == '-' && i + 1 < n && s[i + 1] == '-') {
            lv = long_open(s, n, i + 2);
            if (lv) i = long_end(s, n, i + 2 + lv + 1, lv - 1);
            else while (i < n && s[i] != '\n') i++;
        } else if (s[i] == '"' || s[i] == '\'') {
            size_t j = i + 1;
            while (j < n && s[j] != s[i] && s[j] != '\n') j += s[j] == '\\' ? 2 : 1;
            i = j < n ? j + 1 : n;
        } else if ((lv = long_open(s, n, i)) != 0) i = long_end(s, n, i + lv + 1, lv - 1);
        else m[i++] = 1;
    }
    return m;
}

static int starts(const char *s, size_t n, size_t i, const char *w) { size_t k = strlen(w); return i + k <= n && !memcmp(s + i, w, k); }

static char *stage_comments(const char *s, size_t n, const char *m, size_t *out) {
    Text t = {0};
    int changed = 0;
    for (size_t ls = 0; ls < n;) {
        size_t le = ls, f = ls;
        while (le < n && s[le] != '\n') le++;
        while (f < le && (s[f] == ' ' || s[f] == '\t')) f++;
        int slash = f + 1 < le && m[f] && s[f] == '/' && s[f + 1] == '/';
        int include = f + 8 <= le && m[f] && !strncmp(s + f, "#include", 8);
        int hash = f < le && m[f] && s[f] == '#' && (f + 1 == le || s[f + 1] == ' ' || s[f + 1] == '!' || include);
        if (include) p8_note("include", "#include has nothing to include on Tiny9: a cart is one file (the line is skipped)");
        if (slash || hash) {
            if (!text_put(&t, s + ls, f - ls) || !text_put(&t, "--", 2) || !text_put(&t, s + f + (slash ? 2 : 1), le - f - (slash ? 2 : 1))) { free(t.p); return NULL; }
            changed = 1;
        } else if (!text_put(&t, s + ls, le - ls)) { free(t.p); return NULL; }
        if (le < n && !text_put(&t, "\n", 1)) { free(t.p); return NULL; }
        ls = le + 1;
    }
    if (!changed) { free(t.p); return NULL; }
    *out = t.n;
    return t.p;
}

static char *stage_elseif(const char *s, size_t n, const char *m, size_t *out) {
    Text t = {0};
    size_t i = 0, from = 0;
    int changed = 0;
    while (i < n) {
        if (m[i] && starts(s, n, i, "else") && (i == 0 || !is_word(s[i - 1]))) {
            size_t j = i + 4, k = j;
            while (k < n && (s[k] == ' ' || s[k] == '\t')) k++;
            if (k > j && starts(s, n, k, "if") && k + 2 < n && !is_word(s[k + 2]) && m[k]) {
                if (!text_put(&t, s + from, i - from) || !text_put(&t, "elseif", 6)) { free(t.p); return NULL; }
                from = k + 2; i = k + 2; changed = 1;
                continue;
            }
        }
        i++;
    }
    if (!changed || !text_put(&t, s + from, n - from)) { free(t.p); return NULL; }
    *out = t.n;
    return t.p;
}

static int trials_left;     /* Remaining trial compiles of a repair attempt. The limit keeps a large broken program from blocking the chip for minutes. */

static int compile_error(lua_State *L, const char *s, size_t n, char *msg, size_t cap) {
    if (trials_left-- <= 0) { msg[0] = 0; return 1; }
    int r = luaL_loadbufferx(L, s, n, "=prog", "t");
    if (r == LUA_OK) { lua_pop(L, 1); return 0; }
    snprintf(msg, cap, "%s", lua_tostring(L, -1));
    lua_pop(L, 1);
    return 1;
}

static const char *closer(const char *msg, char *quote) {
    const char *close = strstr(msg, "(to close '");
    if (strstr(msg, "unfinished string near '")) { *quote = strstr(msg, "near '")[6]; return *quote == '"' || *quote == '\'' ? quote : NULL; }
    if (!strstr(msg, "near <eof>")) return NULL;
    if (close) {
        close += 11;
        if (!strncmp(close, "repeat'", 7)) return "\nuntil true";
        if (!strncmp(close, "{'", 2)) return "\n}";
        if (!strncmp(close, "('", 2)) return ")";
        return "\nend";
    }
    return strstr(msg, "'end' expected") ? "\nend" : strstr(msg, "'}' expected") ? "\n}" : strstr(msg, "')' expected") ? ")" : NULL;
}

static int line_of(const char *msg) {
    const char *p = !strncmp(msg, "prog:", 5) ? msg + 5 : NULL;
    return p ? atoi(p) : 0;
}

static size_t line_start(const char *s, size_t n, int line) {
    size_t i = 0;
    for (int l = 1; l < line && i < n; l++) { while (i < n && s[i] != '\n') i++; if (i < n) i++; }
    return i;
}

static int close_before_function(Text *t, int from) {
    const char *s = t->p;
    size_t i = line_start(s, t->n, from);
    while (i < t->n && s[i] != '\n') i++;
    for (i = i < t->n ? i + 1 : i; i < t->n;) {
        if (starts(s, t->n, i, "function ") || starts(s, t->n, i, "local function ")) {
            if (!text_put(t, "    ", 4)) return 0;
            memmove(t->p + i + 4, t->p + i, t->n - i - 4);
            memcpy(t->p + i, "end ", 4);
            return 1;
        }
        while (i < t->n && s[i] != '\n') i++;
        i += i < t->n;
    }
    return 0;
}

static char *stage_close(lua_State *L, const char *s, size_t n, size_t *out) {
    Text t = {0};
    char msg[256], quote[2] = {0, 0};
    if (!text_put(&t, s, n)) return NULL;
    for (int i = 0; i < 12; i++) {
        const char *at;
        if (!compile_error(L, t.p, t.n, msg, sizeof msg)) { *out = t.n; return t.p; }
        const char *add = closer(msg, quote);
        if (!add) break;
        at = strstr(msg, " at line ");
        if (!strcmp(add, "\nend") && at && close_before_function(&t, atoi(at + 9))) continue;
        if (!text_put(&t, add, add == quote ? 1 : strlen(add))) break;
    }
    free(t.p);
    return NULL;
}

/* `for i = 1, 3) do`: remove the first unmatched closing bracket on the line that the compiler reports. */
static char *stage_paren(lua_State *L, const char *s, size_t n, size_t *out) {
    Text t = {0};
    char msg[256];
    if (!text_put(&t, s, n)) return NULL;
    for (int i = 0; i < 8; i++) {
        if (!compile_error(L, t.p, t.n, msg, sizeof msg)) { *out = t.n; return t.p; }
        int line = line_of(msg);
        if (!line || !strstr(msg, "near ')'")) break;
        char *m = code_mask(t.p, t.n);
        size_t a = line_start(t.p, t.n, line), at = t.n;
        int depth = 0;
        for (size_t k = a; m && k < t.n && t.p[k] != '\n'; k++) {
            if (!m[k]) continue;
            if (t.p[k] == '(') depth++;
            else if (t.p[k] == ')' && depth-- == 0) { at = k; break; }
        }
        free(m);
        if (at == t.n) break;
        memmove(t.p + at, t.p + at + 1, t.n - at);
        t.n--;
    }
    free(t.p);
    return NULL;
}

static const char *const NAMES[] = {"`//` and `#` lines are comments", "`else if` is `elseif`", "missing `end` (at the end of the file or before the next function)",
                                    "an unmatched `)` is dropped"};
enum { STAGES = 4 };

char *tc_p8_repair_syntax(lua_State *L, const char *src, uint32_t len, uint32_t *out_len, const char **what) {
    static char list[200];
    char msg[256];
    void (*saved)(const char *, int) = tc_p8_parse_notes(NULL);
    char *found = NULL;
    trials_left = 48;
    for (int size = 1; size <= STAGES && !found; size++) {
        for (unsigned set = 1; set < (1u << STAGES) && !found; set++) {
            char *cur = malloc((size_t)len + 1);
            size_t n = len;
            int applied = 0;
            if (__builtin_popcount(set) != size) continue;
            if (!cur) break;
            memcpy(cur, src, len);
            cur[len] = 0;
            for (int st = 0; st < STAGES && cur; st++) {
                char *next = NULL;
                size_t m = 0;
                if (!(set >> st & 1)) continue;
                if (st == 2) next = stage_close(L, cur, n, &m);
                else if (st == 3) next = stage_paren(L, cur, n, &m);
                else {
                    char *mask = code_mask(cur, n);
                    if (mask) next = (st == 0 ? stage_comments : stage_elseif)(cur, n, mask, &m);
                    free(mask);
                }
                if (!next && st < 2) continue;
                free(cur);
                cur = next; n = m; applied = 1;
            }
            if (cur && applied && !compile_error(L, cur, n, msg, sizeof msg)) {
                found = cur;
                *out_len = (uint32_t)n;
                list[0] = 0;
                for (int st = 0; st < STAGES; st++) if (set >> st & 1) { if (list[0]) strncat(list, "; ", sizeof list - strlen(list) - 1); strncat(list, NAMES[st], sizeof list - strlen(list) - 1); }
                *what = list;
            } else free(cur);
        }
    }
    tc_p8_parse_notes(saved);
    return found;
}

static int is_entry(const char *s, size_t n) {
    static const char *const E[] = {"_init", "_update60", "_update", "_draw", "init", "update", "draw", NULL};
    for (const char *const *e = E; *e; e++) { size_t k = strlen(*e); if (n >= k && !memcmp(s, *e, k) && (n == k || !is_word(s[k]))) return 1; }
    return 0;
}

char *tc_p8_repair_entry(const char *src, uint32_t len, uint32_t *out_len) {
    Text t = {0};
    char *m = code_mask(src, len);
    size_t from = 0;
    int changed = 0;
    for (size_t ls = 0; m && ls < len;) {
        size_t le = ls, f = ls;
        while (le < len && src[le] != '\n') le++;
        while (f < le && (src[f] == ' ' || src[f] == '\t')) f++;
        if (f == ls && m[f] && starts(src, le, f, "local") && f + 5 < le && (src[f + 5] == ' ' || src[f + 5] == '\t')) {
            size_t g = f + 5;
            while (g < le && (src[g] == ' ' || src[g] == '\t')) g++;
            int fn = starts(src, le, g, "function") && g + 8 < le && (src[g + 8] == ' ' || src[g + 8] == '\t');
            size_t name = g;
            if (fn) { name = g + 8; while (name < le && (src[name] == ' ' || src[name] == '\t')) name++; }
            if (is_entry(src + name, le - name) && (fn || memchr(src + name, '=', le - name))) {
                if (!text_put(&t, src + from, f - from)) { free(t.p); free(m); return NULL; }
                from = g; changed = 1;
            }
        }
        ls = le + 1;
    }
    free(m);
    if (!changed || !text_put(&t, src + from, len - from)) { free(t.p); return NULL; }
    *out_len = (uint32_t)t.n;
    return t.p;
}
