#include <stdlib.h>
#include <string.h>
#include "cli.h"

static int use_data_carts(const Opts *o, Loaded *l) {
    tc_cart_info prog;
    if (l->prog.kind != SIM_CART || tc_cart_parse(l->file.p, (uint32_t)l->file.n, &prog) || prog.type != TC_CART_LUA) {
        fprintf(stderr, "tiny9: --data is for a packed Lua program cart (.t9 with an id): %s is a %s, which has no id for a data cart to name as its target\n", o->game, l->prog.kind_text);
        return 1;
    }
    if (!(l->data = calloc((size_t)o->ndata, sizeof *l->data))) { fprintf(stderr, "tiny9: out of memory\n"); return 1; }
    l->ndata = o->ndata;
    for (int i = 0; i < o->ndata; i++) {
        tc_cart_info ci;
        if (file_read(o->data[i], &l->data[i])) { fprintf(stderr, "tiny9: cannot read the data cart %s\n", o->data[i]); return 1; }
        int e = tc_cart_parse(l->data[i].p, (uint32_t)l->data[i].n, &ci);
        if (e || ci.type != TC_CART_DATA || !(ci.flags & TC_CART_FLAG_PACKS) || strcmp(ci.target, prog.id)) {
            fprintf(stderr, "tiny9: --data %s is not a data cart of blobs for the program '%s'%s%s\n", o->data[i], prog.id, e ? ": " : "", e ? tc_cart_err_name(e) : "");
            return 1;
        }
        char key[TC_STORE_KEY_MAX + 1];
        snprintf(key, sizeof key, "d/%s/%s", ci.target, ci.name);
        sim_store_put(key, l->data[i].p, l->data[i].n);
    }
    return 0;
}
int loaded_open(const Opts *o, Loaded *l) {
    char err[200] = "";
    memset(l, 0, sizeof *l);
    if (load_game(o->game, &l->file)) return 2;
    Buf wrapped = {0};
    char fname[160];
    int w = file_as_cart(o, &l->file, &wrapped, fname, sizeof fname, err, sizeof err);
    if (w < 0) { fprintf(stderr, "tiny9: %s: %s\n", o->game, err); return 2; }
    if (w) { buf_free(&l->file); l->file = wrapped; }
    if (program_open(l->file.p, l->file.n, &l->prog, err, sizeof err)) { fprintf(stderr, "tiny9: %s: %s\n", o->game, err); return 2; }
    Program *p = &l->prog;
    if (o->blob_dir) {
        if (p->kind != SIM_LUA) { fprintf(stderr, "tiny9: --blob-dir is for a Lua source file; %s is a %s and carries its own data\n", o->game, p->kind_text); return 2; }
        if (blobs_use(o->blob_dir, &l->file, &l->blobs)) return 2;
        program_blobs_text(p, l->blobs.p, l->blobs.n, "Lua game");
    }
    if (o->ndata && use_data_carts(o, l)) return 2;
    if (!p->target[0]) return 0;
    const uint8_t *prog_cart = NULL; size_t n = 0;
    if (o->target) {
        if (file_read(o->target, &l->target)) { fprintf(stderr, "tiny9: cannot read the target program %s\n", o->target); return 2; }
        tc_cart_info ci;
        int e = tc_cart_parse(l->target.p, (uint32_t)l->target.n, &ci);
        if (e || ci.type != TC_CART_WASM || strcmp(ci.id, p->target)) {
            fprintf(stderr, "tiny9: --target %s is not the WASM program cart '%s' that %s needs%s%s\n", o->target, p->target, o->game, e ? ": " : "", e ? tc_cart_err_name(e) : "");
            return 2;
        }
        prog_cart = l->target.p; n = l->target.n;
    } else prog_cart = builtin_target(p->target, &n);
    if (prog_cart) { char key[8 + TC_CART_ID_MAX]; snprintf(key, sizeof key, "p/%s", p->target); sim_store_put(key, prog_cart, n); }
    tc_cart_info own;
    if (!tc_cart_parse_header(l->file.p, (uint32_t)l->file.n, &own)) { char key[8 + TC_CART_ID_MAX + TC_CART_NAME_MAX]; snprintf(key, sizeof key, "d/%s/%s", own.target, own.name); sim_store_put(key, l->file.p, l->file.n); }   /* data_read("") reads the data cart from the store */
    if (!prog_cart) fprintf(stderr, "tiny9: no built-in program '%s' for this data cart; give it with --target FILE.t9 (the run below reports it as missing)\n", p->target);
    return 0;
}
int loaded_shell(const Opts *o, Loaded *l) {
    memset(l, 0, sizeof *l);
    if (strcmp(o->shell, "c")) { fprintf(stderr, "tiny9: --shell %s: the Lua launcher is a cart of the page; here the shell is c\n", o->shell); return 2; }
    l->prog.src = "";
    l->prog.kind = SIM_SHELL;
    snprintf(l->prog.kind_text, sizeof l->prog.kind_text, "C shell");
    const char *bid; size_t bn;
    for (int i = 0; builtin_target_at(i, &bid, &bn); i++) { char k[8 + TC_CART_ID_MAX]; snprintf(k, sizeof k, "p/%s", bid); sim_store_put(k, builtin_target_at(i, &bid, &bn), bn); }
    if (!o->game) return 0;
    if (load_game(o->game, &l->file)) return 2;
    tc_cart_info ci;
    int e = tc_cart_parse(l->file.p, (uint32_t)l->file.n, &ci);
    if (e) { fprintf(stderr, "tiny9: %s: not a cartridge (%s)\n", o->game, tc_cart_err_name(e)); return 2; }
    char key[8 + TC_CART_ID_MAX + TC_CART_NAME_MAX];
    if (ci.type == TC_CART_DATA) snprintf(key, sizeof key, "d/%s/%s", ci.target, ci.name); else snprintf(key, sizeof key, "p/%s", ci.id);
    sim_store_put(key, l->file.p, l->file.n);
    return 0;
}
void loaded_free(Loaded *l) { program_free(&l->prog); buf_free(&l->file); buf_free(&l->blobs); buf_free(&l->target); for (int i = 0; i < l->ndata; i++) buf_free(&l->data[i]); free(l->data); }
