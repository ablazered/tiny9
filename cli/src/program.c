#include <stdlib.h>
#include <string.h>
#include "tinyk.h"
#include "store.h"
#include "help.h"

static int has_suffix(const uint8_t *s, size_t n, const char *suffix) {
    size_t k = strlen(suffix);
    return n >= k && !memcmp(s + n - k, suffix, k);
}
static void take_parts(Program *p, const uint8_t *body, const tc_blob_table *t) {
    for (uint32_t i = 0; i < t->count && p->nmods < PROG_MODS; i++) {
        const tc_blob *b = &t->blob[i];
        if (!has_suffix(b->name, b->name_len, ".lua")) continue;
        memcpy(p->mod_name[p->nmods], b->name, b->name_len); p->mod_name[p->nmods][b->name_len] = 0;
        p->mod_src[p->nmods] = (const char *)body + b->off; p->mod_len[p->nmods] = b->len; p->nmods++;
    }
}
static void say(Program *p, const char *what, uint32_t blobs, int parts) {
    uint32_t data = blobs - (uint32_t)parts;
    int n = snprintf(p->kind_text, sizeof p->kind_text, "%s", what);
    if (data) n += snprintf(p->kind_text + n, sizeof p->kind_text - (size_t)n, " with %u data %s", (unsigned)data, data == 1 ? "blob" : "blobs");
    if (parts) snprintf(p->kind_text + n, sizeof p->kind_text - (size_t)n, "%s%d %s", data ? " and " : " with ", parts, parts == 1 ? "part" : "parts");
}

int program_blobs_text(Program *p, const uint8_t *body, size_t n, const char *what) {
    tc_blob_table *t = malloc(sizeof *t);
    int e = tc_cart_blobs(body, (uint32_t)n, t);
    if (!e) {
        p->src = (const char *)body + t->code_off; p->len = t->code_len;
        take_parts(p, body, t);
        for (uint32_t i = 0; i < t->count; i++) { const int v = engine_need_song(body + t->blob[i].off, t->blob[i].len); if (v > p->song_engine) p->song_engine = v; }
        say(p, what, t->count, p->nmods);
    }
    free(t);
    return e;
}

static int32_t file_reader(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) { memcpy(dst, (const uint8_t *)ctx + off, n); return (int32_t)n; }

int program_open(const uint8_t *file, size_t n, Program *p, char *err, size_t errn) {
    memset(p, 0, sizeof *p);
    p->src = "";
    if (n >= 4 && !memcmp(file, "\0asm", 4)) {
        p->kind = SIM_WASM; p->bin = file; p->bin_len = n;
        snprintf(p->kind_text, sizeof p->kind_text, "WASM module");
        return 0;
    }
    if (n < 4 || memcmp(file, "TCRT", 4)) {
        p->src = (const char *)file; p->len = n;
        snprintf(p->kind_text, sizeof p->kind_text, "Lua game");
        return 0;
    }
    tc_cart_info ci;
    int e = tc_cart_parse(file, (uint32_t)n, &ci);
    if (e) { snprintf(err, errn, "the cartridge is not valid (%s)", tc_cart_err_name(e)); return -1; }
    p->kind = SIM_CART; p->bin = file; p->bin_len = ci.total_len;
    if (ci.flags & TC_CART_FLAG_RANGED) {                  /* A launch does not read a ranged body whole, so the CRC-32 of the body is checked here. */
        uint8_t chunk[4096];
        e = tc_cart_crc_stream(&ci, file_reader, (void *)file, chunk, sizeof chunk);
        if (e) { snprintf(err, errn, "the cartridge body is not valid (%s)", tc_cart_err_name(e)); return -1; }
    }
    if (ci.type == TC_CART_WASM) { snprintf(p->kind_text, sizeof p->kind_text, "WASM cart \"%s\"", ci.name); return 0; }
    if (ci.type == TC_CART_DATA) {
        snprintf(p->target, sizeof p->target, "%s", ci.target);
        snprintf(p->kind_text, sizeof p->kind_text, "data cart \"%s\" for the program %s", ci.name, ci.target);
        return 0;
    }
    p->body = malloc(ci.raw_len ? ci.raw_len : 1);
    e = tc_cart_body(&ci, p->body, ci.raw_len);
    if (e) { snprintf(err, errn, "the cartridge body is not valid (%s)", tc_cart_err_name(e)); return -1; }
    if (ci.flags & TC_CART_FLAG_BLOBS) {
        char what[100]; snprintf(what, sizeof what, "Lua cart \"%s\"", ci.name);
        e = program_blobs_text(p, p->body, ci.raw_len, what);
        if (e) { snprintf(err, errn, "the blob table of the cartridge is not valid (%s)", tc_cart_err_name(e)); return -1; }
    } else {
        p->src = (const char *)p->body; p->len = ci.raw_len;
        snprintf(p->kind_text, sizeof p->kind_text, "Lua cart \"%s\"", ci.name);
    }
    return 0;
}

void program_cfg(const Program *p, SimCfg *c) {
    c->kind = p->kind; c->bin = p->bin; c->bin_len = p->bin_len;
    c->src = p->src; c->len = p->len;
}
static struct { const char *id; int found; } lookup;
static void on_item(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len) {
    tc_cart_info ci;
    (void)builtin;
    if (key[0] == 'p' && key[1] == '/') key += 2;
    if (!strcmp(key, lookup.id) && !tc_cart_parse_header(header, header_len, &ci) && file_len >= ci.total_len && ci.opens.n) lookup.found = 1;
}
int program_interpreter(const Program *p) {
    tc_cart_info ci;
    if (p->target[0]) { lookup.id = p->target; lookup.found = 0; tc_host_store_list(on_item); return lookup.found; }
    return p->kind == SIM_CART && p->bin && !tc_cart_parse_header(p->bin, p->bin_len, &ci) && ci.opens.n;
}
int program_min_engine(const Program *p) {
    int need = 0;
    const uint8_t *wasm = p->kind == SIM_WASM ? p->bin : NULL; size_t wn = p->bin_len;
    uint8_t *own = NULL; tc_cart_info ci;
    if (p->kind == SIM_CART && !tc_cart_parse(p->bin, (uint32_t)p->bin_len, &ci) && ci.type == TC_CART_WASM && (own = malloc(ci.raw_len ? ci.raw_len : 1)) && !tc_cart_body(&ci, own, ci.raw_len)) { wasm = own; wn = ci.raw_len; }
    if (wasm) need = engine_need_wasm(wasm, wn);
    else {
        need = engine_need_lua(p->src, p->len);
        { const int v = engine_need_text(p->src, p->len); if (v > need) need = v; }
        for (int i = 0; i < p->nmods; i++) { int v = engine_need_lua(p->mod_src[i], p->mod_len[i]), t = engine_need_text(p->mod_src[i], p->mod_len[i]); if (v > need) need = v; if (t > need) need = t; }
        if (p->song_engine > need) need = p->song_engine;
    }
    free(own);
    return need;
}
static void zone_problem(const Program *p, const char *profile, char *out, size_t cap) {
    ScreenDecl d;
    const tc_board *b = profile ? board_lookup(profile) : NULL;
    program_screen(p, &d);
    const int left = b ? b->h - TC_HINTS_ZONE_H : 0;
    out[0] = 0;
    if (left <= 0 || !d.hints || d.mode == SCREEN_NONE || d.w > b->w || d.h > b->h || d.h <= left) return;
    snprintf(out, cap, "the game does not start on this %dx%d screen: the button hints take the bottom %d rows, so %dx%d is left. Put `-- screen: %s%dx%d` at the top of the file and lay the game out from SCREEN_H, or remove `-- hints: yes`",
        b->w, b->h, TC_HINTS_ZONE_H, b->w, left, d.mode == SCREEN_MIN ? "min " : "", d.w, left);
}
void program_report(const Program *p, Report *r) {
    zone_problem(p, r->profile, r->zone_msg, sizeof r->zone_msg);
    r->min_engine = program_min_engine(p);
    r->interpreter = program_interpreter(p);
    snprintf(r->kind, sizeof r->kind, "%s", p->kind_text);
    for (int i = 0; i < p->nmods; i++) { r->mod_src[i] = p->mod_src[i]; r->mod_len[i] = p->mod_len[i]; r->mod_name[i] = p->mod_name[i]; }
    r->nmods = p->nmods;
}
void program_free(Program *p) { free(p->body); p->body = NULL; }

void program_screen(const Program *p, ScreenDecl *d) {
    memset(d, 0, sizeof *d);
    if (p->kind == SIM_CART) {
        tc_cart_info ci;
        if (tc_cart_parse_header(p->bin, p->bin_len, &ci)) return;
        d->hints = ci.hints;
        if (ci.need.w) { d->mode = ci.need.min ? SCREEN_MIN : SCREEN_FIXED; d->w = ci.need.w; d->h = ci.need.h; }
    } else if (p->kind == SIM_LUA) {
        tc_help_text t;
        tc_help_from_source(&t, p->src, (uint32_t)p->len);
        d->hints = !strcmp(t.hints, "yes");
        if (t.want_screen[0]) {
            const char *s = t.want_screen;
            d->mode = !strncmp(s, "min ", 4) ? SCREEN_MIN : SCREEN_FIXED;
            sscanf(s + (d->mode == SCREEN_MIN ? 4 : 0), "%dx%d", &d->w, &d->h);
        }
    }
}
