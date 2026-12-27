#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"

#define MAXROWS 128
typedef struct { int len[MAXROWS], n, nl; } Rows;     /* nl: a string contains a line break (one string holds all rows) */

static size_t literal(const char *s, size_t n, size_t i, Rows *r) {
    int cur = 0, longs = s[i] == '[', quote = s[i], multi = 0;
    size_t j = i + (longs ? 2 : 1);
    if (longs && j < n && s[j] == '\n') j++;
    for (; j < n; j++) {
        if (longs ? (s[j] == ']' && j + 1 < n && s[j + 1] == ']') : s[j] == quote) { j += longs ? 2 : 1; break; }
        if (!longs && s[j] == '\\' && j + 1 < n) { j++; if (s[j] == 'n') { multi = 1; if (r->n < MAXROWS) r->len[r->n++] = cur; cur = 0; } else cur++; continue; }
        if (s[j] == '\n') { multi = 1; if (r->n < MAXROWS) r->len[r->n++] = cur; cur = 0; continue; }
        if (s[j] != '\r') cur++;
    }
    if ((cur || !multi) && r->n < MAXROWS) r->len[r->n++] = cur;
    r->nl |= multi;
    return j;
}
static int ragged(const Rows *r) { for (int i = 1; i < r->n; i++) if (r->len[i] != r->len[0]) return 1; return 0; }

int ragged_sprites(const char *s, size_t n, char *out, size_t cap) {
    int bad = 0, line = 1, first_line = 0; Rows first = {{0}, 0, 0};
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\n') { line++; continue; }
        if (s[i] == '-' && i + 1 < n && s[i + 1] == '-') { while (i < n && s[i] != '\n') i++; line++; continue; }
        if (strncmp(s + i, "sprite", 6) || (i && (isalnum((unsigned char)s[i - 1]) || s[i - 1] == '_')) || i + 6 >= n) continue;
        size_t j = i + 6; while (j < n && (s[j] == ' ' || s[j] == '\t')) j++;
        if (j >= n || (s[j] != '{' && s[j] != '(')) continue;
        Rows r = {{0}, 0, 0}; int depth = 0, start = line;
        for (; j < n; j++) {
            if (s[j] == '{' || s[j] == '(') depth++;
            else if (s[j] == '}' || s[j] == ')') { if (--depth <= 0) break; }
            else if (s[j] == '"' || s[j] == '\'' || (s[j] == '[' && j + 1 < n && s[j + 1] == '[')) { size_t e = literal(s, n, j, &r); for (size_t k = j; k < e; k++) line += s[k] == '\n'; j = e - 1; }
            else if (s[j] == '\n') line++;
        }
        if (ragged(&r)) { if (!bad++) { first = r; first_line = start; } }
        i = j;
    }
    if (!bad) return 0;
    char rows[96] = ""; size_t at = 0;
    for (int k = 0; k < first.n && at + 8 < sizeof rows; k++) at += (size_t)snprintf(rows + at, sizeof rows - at, "%s%d", k ? ", " : "", first.len[k]);
    snprintf(out, cap, "%d sprite{} picture%s with rows of different lengths (the first at line %d has rows of %s characters): pad every row to the same width with `.`, a missing character shifts the rest of the row and the picture is skewed", bad, bad == 1 ? "" : "s", first_line, rows);
    return 1;
}

/* A string with a line break or 3 or more numbers is data, not game text, so its words are not counted. */
static int count_words(const char *s, size_t a, size_t b) {
    int w = 0, nums = 0;
    for (size_t i = a; i < b; i++) if (s[i] == '\n' || (s[i] == '\\' && i + 1 < b && s[i + 1] == 'n')) return 0;
    for (size_t i = a; i < b;) {
        while (i < b && isspace((unsigned char)s[i])) i++;
        if (i >= b) break;
        int letter = 0, digit = 0;
        for (; i < b && !isspace((unsigned char)s[i]); i++) {
            unsigned char c = (unsigned char)s[i];
            if (isalpha(c) || (c >= 0xC3 && c <= 0xD4)) letter = 1; else if (isdigit(c)) digit = 1;
        }
        w += letter && !digit; nums += digit;
    }
    return nums >= 3 ? 0 : w;
}
static int skip_line(const char *s, size_t a, size_t b) {
    static const char *const k[] = { "printh(", "music(", "require(", "error(", "sfx(", "tone(", "jingle(", "data(", "assert(" };
    for (size_t i = a; i < b; i++) for (size_t j = 0; j < sizeof k / sizeof *k; j++) { size_t l = strlen(k[j]); if (i + l <= b && !strncmp(s + i, k[j], l)) return 1; }
    return 0;
}
static int has_any(const char *s, size_t a, size_t b, const char *set) { for (size_t i = a; i < b; i++) if (strchr(set, s[i])) return 1; return 0; }
static int is_mml(const char *s, size_t a, size_t b) {
    int plain = 0, notes = 0;
    for (size_t i = a; i < b; i++) {
        if (!strchr("abcdefgrpoltvn0123456789#+-.<>| \t\n", s[i])) return 0;
        if (s[i] >= 'a' && s[i] <= 'g') { notes++; plain += (i == a || !isalpha((unsigned char)s[i - 1])) && (i + 1 == b || !isalpha((unsigned char)s[i + 1])); }
    }
    return notes && (plain * 2 >= notes || has_any(s, a, b, "<>|"));
}
void long_text(const char *s, size_t n, const char *file, int max_words, LongText *t) {
    int line = 1; size_t ls = 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '\n') { line++; ls = i + 1; continue; }
        if (c == '-' && i + 1 < n && s[i + 1] == '-') {
            if (i + 3 < n && s[i + 2] == '[' && s[i + 3] == '[') { for (i += 4; i + 1 < n && !(s[i] == ']' && s[i + 1] == ']'); i++) if (s[i] == '\n') { line++; ls = i + 1; } i++; continue; }
            while (i < n && s[i] != '\n') i++;
            line++; ls = i + 1; continue;
        }
        int longs = c == '[' && i + 1 < n && s[i + 1] == '[';
        if (c != '"' && c != '\'' && !longs) continue;
        size_t a = i + (longs ? 2 : 1), j = a; int start = line;
        for (; j < n; j++) {
            if (longs ? (s[j] == ']' && j + 1 < n && s[j + 1] == ']') : s[j] == c) break;
            if (!longs && s[j] == '\\') { j++; continue; }
            if (s[j] == '\n') { if (!longs) break; line++; }
        }
        size_t le = ls; while (le < n && s[le] != '\n') le++;
        if (!skip_line(s, ls, le) && count_words(s, a, j) > max_words && !is_mml(s, a, j)) {
            if (!t->count++) { t->line = start; snprintf(t->file, sizeof t->file, "%s", file ? file : "game"); int m = (int)(j - a) > 40 ? 40 : (int)(j - a); snprintf(t->text, sizeof t->text, "%.*s%s", m, s + a, (int)(j - a) > 40 ? "..." : ""); }
        }
        i = longs ? j + 1 : (j < n && s[j] == '\n') ? j - 1 : j;
        if (longs) for (size_t k = a; k < j; k++) if (s[k] == '\n') ls = k + 1;
    }
}
int long_text_warning(const LongText *t, int max_words, char *out, size_t cap) {
    if (!t->count) return 0;
    const char *f = strrchr(t->file, '/'); f = f ? f + 1 : t->file;
    snprintf(out, cap, "long sentence in game text: %d string%s over %d words (first: %s line %d \"%s\"); show it with icons, a 1-5 word label or a number (../ai/prompts/short.md \"No text\")", t->count, t->count == 1 ? "" : "s", max_words, f, t->line, t->text);
    return 1;
}
