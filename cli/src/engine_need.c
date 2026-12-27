/* Minimum engine version: the largest `@N` in tools/api.def among the names used. tools/engine_need.py follows the same rule. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "tinyk.h"

static const struct { const char *name; int since; } API_SINCE[] = {
#include "api_since.inc"
};

static const struct { const char *name; int since; } INSTRUMENT_SINCE[] = {
#include "instrument_since.inc"
};

static int since_of(const char *name, size_t n) {
    size_t lo = 0, hi = sizeof API_SINCE / sizeof *API_SINCE;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        int c = strncmp(name, API_SINCE[mid].name, n);
        if (!c && API_SINCE[mid].name[n]) c = -1;
        if (!c) return API_SINCE[mid].since;
        if (c < 0) hi = mid; else lo = mid + 1;
    }
    return 0;
}

static size_t long_open(const char *s, size_t n, size_t *level) {
    size_t k = 1;
    while (k < n && s[k] == '=') k++;
    if (k >= n || s[k] != '[') return 0;
    *level = k - 1;
    return k + 1;
}
static size_t long_close(const char *s, size_t n, size_t i, size_t level) {
    for (; i < n; i++) {
        if (s[i] != ']') continue;
        size_t k = i + 1;
        while (k < n && s[k] == '=' && k - i - 1 < level) k++;
        if (k - i - 1 == level && k < n && s[k] == ']') return k + 1;
    }
    return n;
}

int engine_need_lua(const char *s, size_t n) {
    int need = 0;
    char p1 = 0, p2 = 0;                                          /* the last two significant characters: a name after `.` or `:` is a field, not a global */
    size_t i = 0, lvl;
    while (i < n) {
        unsigned char c = (unsigned char)s[i];
        size_t open;
        if (isspace(c)) { i++; continue; }
        if (c == '-' && i + 1 < n && s[i + 1] == '-') {
            i += 2;
            if (i < n && s[i] == '[' && (open = long_open(s + i, n - i, &lvl))) i = long_close(s, n, i + open, lvl);
            else while (i < n && s[i] != '\n') i++;
            continue;
        }
        const char b1 = p1, b2 = p2;
        p2 = p1;
        if (c == '"' || c == '\'') {
            for (i++; i < n && s[i] != (char)c; i += s[i] == '\\' ? 2 : 1) {}
            i++; p1 = '"';
        } else if (c == '[' && (open = long_open(s + i, n - i, &lvl))) {
            i = long_close(s, n, i + open, lvl); p1 = '"';
        } else if (isalpha(c) || c == '_') {
            size_t j = i;
            while (j < n && (isalnum((unsigned char)s[j]) || s[j] == '_')) j++;
            if (!((b2 != '.' && b1 == '.') || (b2 != ':' && b1 == ':'))) { int v = since_of(s + i, j - i); if (v > need) need = v; }
            i = j; p1 = 'a';
        } else if (isdigit(c)) {
            while (i < n && (isalnum((unsigned char)s[i]) || (s[i] == '.' && i + 1 < n && isdigit((unsigned char)s[i + 1])))) i++;
            p1 = '0';
        } else { p1 = (char)c; i++; }
    }
    return need;
}

typedef struct { const uint8_t *p; size_t n, at; int bad; } Rd;
static uint32_t leb(Rd *r) {
    uint32_t v = 0;
    for (int shift = 0; shift < 35; shift += 7) {
        if (r->at >= r->n) { r->bad = 1; return 0; }
        uint8_t b = r->p[r->at++];
        v |= (uint32_t)(b & 0x7F) << shift;
        if (!(b & 0x80)) return v;
    }
    r->bad = 1;
    return 0;
}
static const uint8_t *take(Rd *r, uint32_t len) {
    if (r->bad || len > r->n - r->at) { r->bad = 1; return NULL; }
    const uint8_t *p = r->p + r->at; r->at += len;
    return p;
}

int engine_need_wasm(const uint8_t *m, size_t n) {
    if (n < 8 || memcmp(m, "\0asm", 4)) return 0;
    Rd r = {m, n, 8, 0};
    int need = 0;
    while (r.at < n && !r.bad) {
        uint8_t id = m[r.at++];
        uint32_t size = leb(&r);
        size_t end = r.at + size;
        if (r.bad || end > n) return need;
        if (id == 2) {                                            /* WASM import section */
            uint32_t count = leb(&r);
            for (uint32_t k = 0; k < count && !r.bad; k++) {
                uint32_t ml = leb(&r); const uint8_t *mod = take(&r, ml);
                uint32_t nl = leb(&r); const uint8_t *name = take(&r, nl);
                const uint8_t *kind = take(&r, 1);
                if (r.bad) break;
                if (*kind == 0) leb(&r);
                else if (*kind == 1 || *kind == 2) { if (*kind == 1) take(&r, 1); uint32_t fl = leb(&r); leb(&r); if (fl & 1) leb(&r); }
                else if (*kind == 3) take(&r, 2);
                else break;
                if (!r.bad && ml == 3 && !memcmp(mod, "env", 3)) { int v = since_of((const char *)name, nl); if (v > need) need = v; }
            }
        }
        r.at = end;
    }
    return need;
}

int engine_need_text(const char *s, size_t n) {
    int need = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] != '@') continue;
        char name[32]; size_t k = 0;
        while (i + 1 + k < n && k < sizeof name - 1 && (isalnum((unsigned char)s[i + 1 + k]) || s[i + 1 + k] == '_' || s[i + 1 + k] == '-')) { const char c = s[i + 1 + k]; name[k++] = c == '-' ? '_' : (char)tolower((unsigned char)c); }
        name[k] = 0;
        for (size_t j = 0; j < sizeof INSTRUMENT_SINCE / sizeof *INSTRUMENT_SINCE; j++) if (INSTRUMENT_SINCE[j].since > need && !strcmp(name, INSTRUMENT_SINCE[j].name)) need = INSTRUMENT_SINCE[j].since;
    }
    return need;
}

/* The input is tracker grid text or an XM file. In an XM file, an instrument named "@NAME" with no samples is the shared instrument NAME. */
int engine_need_song(const uint8_t *f, size_t n) {
    int need = 0;
#define AT16(o) ((o) + 2 <= n ? (size_t)f[o] | (size_t)f[(o) + 1] << 8 : 0)
#define AT32(o) (AT16(o) | AT16((o) + 2) << 16)
    size_t w = 0;
    while (w < n && isspace(f[w])) w++;
    if (n - w >= 7 && !strncasecmp((const char *)f + w, "tracker", 7)) return engine_need_text((const char *)f, n);
    if (n < 80 || memcmp(f, "Extended Module: ", 17)) return 0;
    const size_t npat = AT16(70), nins = AT16(72);
    size_t at = 60 + AT32(60);
    for (size_t i = 0; i < npat && at < n; i++) at += AT32(at) + AT16(at + 7);
    for (size_t i = 0; i < nins && at + 29 <= n; i++) {
        const size_t head = at + AT32(at), samples = AT16(at + 27);
        if (!samples && f[at + 4] == '@')
            for (size_t k = 0; k < sizeof INSTRUMENT_SINCE / sizeof *INSTRUMENT_SINCE; k++) {
                const size_t len = strlen(INSTRUMENT_SINCE[k].name);
                if (!memcmp(f + at + 5, INSTRUMENT_SINCE[k].name, len) && f[at + 5 + len] <= ' ' && INSTRUMENT_SINCE[k].since > need) need = INSTRUMENT_SINCE[k].since;
            }
        at = head + 40 * samples;
        for (size_t k = 0; k < samples && head + 40 * k < n; k++) at += AT32(head + 40 * k);
    }
    return need;
}
