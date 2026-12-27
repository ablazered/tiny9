/* Turns a user's file (ROM, tape, snapshot) into a data cart for the program that opens the file. */
#include <ctype.h>
#include <string.h>
#include "cli.h"
#include "cart.h"

static int is_ext(const char *e) { size_t n = strlen(e); if (!n || n > TC_OPENS_NAME_MAX) return 0; for (; *e; e++) if (!islower((unsigned char)*e) && !isdigit((unsigned char)*e)) return 0; return 1; }

/* Returns the number of all programs that open `ext`. ids holds only the first id_max of these programs. */
static int programs_for(const Opts *o, const char *ext, char ids[][TC_CART_ID_MAX + 1], int id_max) {
    Buf t = {0};
    tc_cart_info ci;
    int n = 0;
    char own[TC_CART_ID_MAX + 1] = "";
    if (o->target && !file_read(o->target, &t) && !tc_cart_parse(t.p, (uint32_t)t.n, &ci) && ci.type == TC_CART_WASM && tc_cart_opens(&ci, ext) >= 0) {
        snprintf(own, sizeof own, "%s", ci.id);
        if (n < id_max) snprintf(ids[n], TC_CART_ID_MAX + 1, "%s", ci.id);
        n++;
    }
    buf_free(&t);
    const char *bid; size_t bn;
    for (int i = 0; builtin_target_at(i, &bid, &bn); i++)
        if (!tc_cart_parse(builtin_target_at(i, &bid, &bn), (uint32_t)bn, &ci) && tc_cart_opens(&ci, ext) >= 0 && strcmp(ci.id, own)) {
            if (n < id_max) snprintf(ids[n], TC_CART_ID_MAX + 1, "%s", ci.id);
            n++;
        }
    return n;
}

int file_as_cart(const Opts *o, const Buf *file, Buf *cart, char *name, size_t namen, char *err, size_t errn) {
    if (file->n >= 4 && (!memcmp(file->p, "TCRT", 4) || !memcmp(file->p, "\0asm", 4))) return 0;
    const char *base = strrchr(o->game, '/'), *dot;
    base = base ? base + 1 : o->game;
    dot = strrchr(base, '.');
    char ext[TC_OPENS_NAME_MAX + 2] = "", id[TC_CART_ID_MAX + 1];
    if (dot && strlen(dot + 1) <= TC_OPENS_NAME_MAX) { for (size_t i = 0; dot[1 + i]; i++) ext[i] = (char)tolower((unsigned char)dot[1 + i]); }
    if (!strcmp(ext, "lua") && !o->for_prog) return 0;
    if (o->for_prog) {
        if (!is_ext(ext)) { snprintf(err, errn, "--for %s: the file name needs an extension of 1..%d lower-case letters or digits (it names the kind of file)", o->for_prog, TC_OPENS_NAME_MAX); return -1; }
        snprintf(id, sizeof id, "%s", o->for_prog);
    } else {
        char ids[8][TC_CART_ID_MAX + 1];
        int n = is_ext(ext) ? programs_for(o, ext, ids, 8) : 0;
        if (n == 0) return 0;
        if (n > 1) {
            size_t k = (size_t)snprintf(err, errn, ".%s files are opened by %d programs, say which with --for PROGRAM:", ext, n);
            for (int i = 0; i < n && i < 8 && k < errn; i++) k += (size_t)snprintf(err + k, errn - k, " %s", ids[i]);
            return -1;
        }
        snprintf(id, sizeof id, "%s", ids[0]);
    }
    size_t stem = dot ? (size_t)(dot - base) : strlen(base);
    if (stem > TC_CART_NAME_MAX) stem = TC_CART_NAME_MAX;
    while (stem > 0 && ((unsigned char)base[stem] & 0xC0) == 0x80) stem--;
    snprintf(name, namen, "%.*s", (int)stem, base);
    for (char *c = name; *c; c++) if ((unsigned char)*c < 0x20 || *c == 0x7f) *c = ' ';
    if (!name[0]) snprintf(name, namen, "%s", ext);
    Buf cover = {0};
    int has = cover_from_opts(o, &cover, err, errn), bad = has < 0 || cart_build_file(file->p, file->n, id, name, ext, has ? &cover : NULL, cart, err, errn);
    buf_free(&cover);
    return bad ? -1 : 1;
}
