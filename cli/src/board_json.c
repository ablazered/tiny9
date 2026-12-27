/* Every key of a board catalog variant is required. Unknown keys are skipped. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board_json.h"

typedef enum { K_STR, K_U32, K_U16, K_U8, K_COLOR, K_NS } Kind;
typedef struct { const char *key; Kind kind; size_t off; int slot; } Field;
#define F(k, kind, member, slot) { k, kind, offsetof(tc_board, member), slot }
static const Field FIELDS[] = {
    F("variant", K_STR, id, 0), F("name", K_STR, name, 1), F("board", K_STR, board, 2), F("chip", K_STR, chip, 3), F("panel", K_STR, panel, 4),
    F("w", K_U16, w, 0), F("h", K_U16, h, 0), F("ink", K_COLOR, ink, 0), F("paper", K_COLOR, paper, 0),
    F("heap", K_U32, heap, 0), F("pool", K_U32, pool, 0), F("file_max", K_U32, file_max, 0), F("body_max", K_U32, body_max, 0), F("store", K_U32, store, 0), F("save", K_U32, save, 0),
    F("wasm", K_U8, wasm, 0), F("modem", K_U8, modem, 0), F("audio_core", K_U8, audio_core, 0), F("col_cores", K_U8, col_cores, 0), F("ns", K_NS, ns, 0),
    F("bus_hz", K_U32, bus_hz, 0), F("bus_bits", K_U8, bus_bits, 0), F("panel_dma", K_U8, panel_dma, 0), F("panel_row_bytes", K_U16, panel_row_bytes, 0), F("panel_frame_bytes", K_U32, panel_frame_bytes, 0), F("max_refresh_hz", K_U16, max_refresh_hz, 0),
    F("has_menu_button", K_U8, has_menu_button, 0), F("batt_full_mv", K_U16, batt_full_mv, 0), F("batt_empty_mv", K_U16, batt_empty_mv, 0), F("batt_low_mv", K_U16, batt_low_mv, 0), F("batt_charging_mv", K_U16, batt_charging_mv, 0), F("audio_cap_pm", K_U16, audio_cap_pm, 0), F("shell", K_U8, shell, 0),
};
enum { NFIELDS = (int)(sizeof FIELDS / sizeof FIELDS[0]), TEXT_MAX = 64 };
_Static_assert(NFIELDS < 64, "the keys seen are bits of a uint64_t");
#define FULL ((1ull << NFIELDS) - 1u)

typedef struct { tc_board b; char text[5][TEXT_MAX]; } Slot;
/* A new board never overwrites the slot that the core may be running. Parsing goes into stage, so a failed load leaves both slots unchanged. */
static Slot user[2], stage;
static int user_set, last;

typedef struct { const char *p, *end; const char *err; } J;
static void ws(J *j) { while (j->p < j->end && (*j->p == ' ' || *j->p == '\n' || *j->p == '\t' || *j->p == '\r')) j->p++; }
static int fail(J *j, const char *m) { if (!j->err) j->err = m; return -1; }
static int want(J *j, char c) { ws(j); if (j->p < j->end && *j->p == c) { j->p++; return 0; } return fail(j, "malformed JSON"); }
static int peek(J *j) { ws(j); return j->p < j->end ? *j->p : -1; }

static int str(J *j, char *out, size_t cap) {
    size_t n = 0;
    if (want(j, '"')) return -1;
    while (j->p < j->end && *j->p != '"') {
        char c = *j->p++;
        if (c == '\\' && j->p < j->end) c = *j->p++;
        if (out && n + 1 < cap) out[n++] = c;
        else if (out) return fail(j, "a text is too long");
    }
    if (out) out[n] = 0;
    return want(j, '"');
}
static int num(J *j, double *v) {
    ws(j);
    char *e;
    if (j->p + 4 <= j->end && !strncmp(j->p, "true", 4)) { *v = 1; j->p += 4; return 0; }
    if (j->p + 5 <= j->end && !strncmp(j->p, "false", 5)) { *v = 0; j->p += 5; return 0; }
    if (j->p >= j->end || !(isdigit((unsigned char)*j->p) || *j->p == '-')) return fail(j, "a number is expected");   /* strtod alone also accepts nan, inf and hexadecimal. */
    *v = strtod(j->p, &e);
    if (e == j->p) return fail(j, "a number is expected");
    j->p = e;
    return 0;
}
static int skip(J *j) {
    int c = peek(j);
    if (c == '"') return str(j, NULL, 0);
    if (c == '{' || c == '[') {
        char close = c == '{' ? '}' : ']';
        j->p++;
        while (peek(j) != close) {
            if (peek(j) < 0) return fail(j, "malformed JSON");
            if (c == '{' && (str(j, NULL, 0) || want(j, ':'))) return -1;
            if (skip(j)) return -1;
            if (peek(j) == ',') j->p++;
        }
        j->p++;
        return 0;
    }
    double d;
    return num(j, &d);
}

static int store(J *j, const Field *f, uint8_t *dst, double v) {
    if (!(v >= 0 && v <= 4294967295.0)) return fail(j, "a number is out of range");
    switch (f->kind) {
    case K_U32: *(uint32_t *)(void *)dst = (uint32_t)v; break;
    case K_U16: if (v > 65535) return fail(j, "a number is out of range"); *(uint16_t *)(void *)dst = (uint16_t)v; break;
    case K_U8: if (v > 255) return fail(j, "a number is out of range"); *dst = (uint8_t)v; break;
    default: break;
    }
    return 0;
}

static int field(J *j, const Field *f, uint64_t *seen) {
    uint8_t *dst = (uint8_t *)&stage.b + f->off;
    double v;
    if (f->kind == K_STR) {
        if (str(j, stage.text[f->slot], TEXT_MAX)) return -1;
        *(const char **)(void *)dst = stage.text[f->slot];
    } else if (f->kind == K_COLOR) {
        if (peek(j) == '"') { char t[24]; if (str(j, t, sizeof t)) return -1; v = (double)strtoul(t, NULL, 0); } else if (num(j, &v)) return -1;
        *(uint32_t *)(void *)dst = (uint32_t)v;
    } else if (f->kind == K_NS) {
        if (want(j, '[')) return -1;
        for (int i = 0; i < 9; i++) { if (num(j, &v) || store(j, &(Field){ 0, K_U32, 0, 0 }, (uint8_t *)&stage.b.ns[i], v)) return -1; if (i < 8 && want(j, ',')) return -1; }
        if (want(j, ']')) return -1;
    } else if (num(j, &v) || store(j, f, dst, v)) return -1;
    *seen |= 1ull << (f - FIELDS);
    return 0;
}

static int variant(J *j, uint64_t *seen) {
    if (want(j, '{')) return -1;
    while (peek(j) != '}') {
        char key[32];
        if (str(j, key, sizeof key) || want(j, ':')) return -1;
        const Field *f = NULL;
        for (int i = 0; i < NFIELDS; i++) if (!strcmp(FIELDS[i].key, key)) f = &FIELDS[i];
        if (f && (*seen >> (f - FIELDS) & 1)) return fail(j, "a key appears twice");
        if (f ? field(j, f, seen) : skip(j)) return -1;
        if (peek(j) == ',') j->p++;
    }
    j->p++;
    return 0;
}

static const tc_board *parse_board(const char *text, size_t n, const char *id, char *err, size_t errn) {
    J j = { text, text + n, NULL };
    uint64_t seen = 0;
    int done = 0;
    memset(&stage, 0, sizeof stage);
    if (peek(&j) == '{') {
        const char *start = j.p;
        j.p++;
        if (peek(&j) == '"' && !strncmp(j.p, "\"variants\"", 10)) {
            j.p += 10;
            if (want(&j, ':') || want(&j, '[')) goto bad;
            while (peek(&j) == '{' && !done) {
                seen = 0; memset(&stage, 0, sizeof stage);
                if (variant(&j, &seen)) goto bad;
                done = seen == FULL && (!id || !strcmp(stage.b.id, id));
                if (peek(&j) == ',') j.p++;
            }
        } else { j.p = start; if (variant(&j, &seen)) goto bad; done = seen == FULL; }
    } else { fail(&j, "a JSON object is expected"); goto bad; }
    if (!done) { snprintf(err, errn, "no complete board in the JSON (all %d keys of a catalog variant are needed%s%s)", NFIELDS, id ? ", no variant named " : "", id ? id : ""); return NULL; }
    const char *why = tc_board_why_not(&stage.b);
    if (why) { snprintf(err, errn, "board %s: %s", stage.b.id, why); return NULL; }
    Slot *u = &user[user_set ? !last : 0];
    memcpy(u->text, stage.text, sizeof u->text);
    u->b = stage.b;
    u->b.id = u->text[0]; u->b.name = u->text[1]; u->b.board = u->text[2]; u->b.chip = u->text[3]; u->b.panel = u->text[4];
    last = u - user;
    user_set = 1;
    return &u->b;
bad:
    snprintf(err, errn, "%s", j.err ? j.err : "malformed JSON");
    return NULL;
}

const tc_board *board_from_json(const char *text, size_t n, const char *id, char *err, size_t errn) {
    char *own = malloc(n + 1);                          /* The caller's text may lack a terminator, which strtod needs after a number. Parse a NUL-terminated copy. */
    if (!own) { snprintf(err, errn, "out of memory"); return NULL; }
    memcpy(own, text, n);
    own[n] = 0;
    const tc_board *b = parse_board(own, n, id, err, errn);
    free(own);
    return b;
}

const tc_board *board_resized(const tc_board *base, int w, int h) {
    Slot *u = &user[user_set ? !last : 0];
    tc_board b = *base;
    b.w = (uint16_t)w; b.h = (uint16_t)h;
    b.bus_hz = 0; b.panel_dma = 0; b.panel_row_bytes = 0; b.panel_frame_bytes = 0; b.max_refresh_hz = 0; b.conv_us = 0;
    const char *why = tc_board_why_not(&b);
    if (why) return NULL;
    snprintf(u->text[0], TEXT_MAX, "%dx%d", w, h);
    snprintf(u->text[1], TEXT_MAX, "%s at %dx%d", base->name, w, h);
    snprintf(u->text[2], TEXT_MAX, "%s", base->board);
    snprintf(u->text[3], TEXT_MAX, "%s", base->chip);
    snprintf(u->text[4], TEXT_MAX, "%s", base->panel);
    u->b = b;
    u->b.id = u->text[0]; u->b.name = u->text[1]; u->b.board = u->text[2]; u->b.chip = u->text[3]; u->b.panel = u->text[4];
    last = (int)(u - user);
    user_set = 1;
    return &u->b;
}

int board_is_loaded(const tc_board *b) { return user_set && (b == &user[0].b || b == &user[1].b); }

const tc_board *board_lookup(const char *id) {
    if (user_set && !strcmp(user[last].b.id, id)) return &user[last].b;
    return tc_catalog_find(id);
}

void board_list(void (*line)(const char *text, void *ctx), void *ctx) {
    char t[240];
    for (int i = 0; i < TC_CATALOG_COUNT + user_set; i++) {
        const tc_board *b = i < TC_CATALOG_COUNT ? &tc_catalog[i] : &user[last].b;
        snprintf(t, sizeof t, "%s%s  %dx%d  %s  panel %s  heap %u KB, pool %u KB, cart file %u KB%s", b->id, i < TC_CATALOG_COUNT ? "" : " [loaded]", b->w, b->h, b->chip, b->panel,
                 (unsigned)(b->heap >> 10), (unsigned)(b->pool >> 10), (unsigned)(b->file_max >> 10), b->wasm ? "" : ", no WASM");
        line(t, ctx);
    }
}
