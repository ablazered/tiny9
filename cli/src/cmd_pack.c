#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "cli.h"

int cmd_pack(const Opts *o) {
    Buf src = {0}, cart = {0}, js = {0};
    Buf meta = {0};                                                         /* for a program in C or WASM */
    const int is_c = is_c_file(o->game);
    if (is_c ? c_compile(o->game, &src, &meta) : load_game(o->game, &src)) return is_c ? 1 : 2;
    const int wasm = src.n >= 4 && !memcmp(src.p, "\0asm", 4);
    if (wasm && !is_c) buf_fmt(&meta, "-- id: %s\n-- name: %s\n", o->id ? o->id : "", o->name ? o->name : "");
    char id[64], name[160], err[200] = "";
    int file = wasm ? 0 : file_as_cart(o, &src, &cart, name, sizeof name, err, sizeof err);
    if (file < 0) { fprintf(stderr, "tiny9 pack: %s\n", err); return 2; }
    if (file) {
        size_t k = 0;
        for (const char *c = name; *c && k < sizeof id - 1; c++) id[k++] = isalnum((unsigned char)*c) || *c == '_' || *c == '-' ? (char)tolower((unsigned char)*c) : '-';
        id[k] = 0;
        if (!id[0]) snprintf(id, sizeof id, "file");
    } else src_identity((char *)(wasm ? meta.p : src.p), wasm ? meta.n : src.n, id, sizeof id, name, sizeof name);
    if (o->id) snprintf(id, sizeof id, "%s", o->id);
    if (o->name && !file) snprintf(name, sizeof name, "%s", o->name);
    if (o->min_engine < 0 || o->min_engine > TC_ENGINE_VERSION) { fprintf(stderr, "tiny9 pack: --min-engine must be 0..%d: this tool is engine version %d and checks that the engine reads the cart it packs (tools/pack.py takes a higher one)\n", TC_ENGINE_VERSION, TC_ENGINE_VERSION); return 2; }
    Buf blobs = {0};
    if (!file && !wasm && o->blob_dir && blobs_use(o->blob_dir, &src, &blobs)) return 2;
    if (!file && !o->force) {
        SimResult r; char lg[500]; snprintf(lg, sizeof lg, "%s/%s.check.log", o->out ? o->out : ".", id);
        if (o->out) make_dir(o->out);
        sim_capture_log(lg);
        SimCfg cfg = {(char *)src.p, src.n, o->profile, 0x5EED, 60, NULL, NULL, NULL, 0, NULL, 0, NULL, 0};
        if (wasm) { cfg.kind = SIM_WASM; cfg.bin = src.p; cfg.bin_len = src.n; }
        int bad = sim_run(&cfg, &r) < 0 || r.load_failed;
        if (bad) fprintf(sim_stdout(), "tiny9 pack: the game does not load (%s). Fix it with `tiny9 check`, or use --force.\n", r.load_msg);
        sim_free(&r);
        if (bad) return 1;
    }
    Buf cover = {0};
    int has_cover = file ? 0 : cover_from_opts(o, &cover, err, sizeof err);
    if (has_cover < 0 || (wasm && cart_build_wasm(&src, &meta, id, name, has_cover ? &cover : NULL, o->min_engine, &cart, err, sizeof err)) || (!file && !wasm && cart_build((char *)src.p, src.n, o->blob_dir ? &blobs : NULL, id, name, has_cover ? &cover : NULL, o->min_engine, &cart, err, sizeof err))) { fprintf(stderr, "tiny9 pack: %s\n", err); return 1; }
    buf_free(&cover);
    const char *dir = o->out ? o->out : ".";
    if (make_dir(dir)) { fprintf(stderr, "tiny9 pack: cannot create %s\n", dir); return 2; }
    char path[500]; snprintf(path, sizeof path, "%s/%s.t9", dir, id);
    if (file_write(path, cart.p, cart.n)) { fprintf(stderr, "tiny9 pack: cannot write %s\n", path); return 2; }
    Buf b64 = {0}, t32 = {0}; base64url(cart.p, cart.n, &b64); base32768(cart.p, cart.n, &t32);
    const char *page = o->page ? o->page : getenv("TINY9_PAGE");
    char lp[500], tp[500]; snprintf(lp, sizeof lp, "%s/%s.link.txt", dir, id); snprintf(tp, sizeof tp, "%s/%s.share.txt", dir, id);
    Buf link = {0}, text = {0};
    buf_fmt(&link, "%s#cart=%s", page ? page : "", b64.p); buf_str(&text, "Tiny9 cart:\n"); buf_put(&text, t32.p, t32.n);
    int link_ok = b64.n + (page ? strlen(page) : 0) <= 64000;     /* the page refuses longer links */
    if (link_ok) file_write(lp, link.p, link.n);
    file_write(tp, text.p, text.n);
    buf_fmt(&js, "{\"cart\":\"%s\",\"id\":\"%s\",\"name\":", path, id); json_str(&js, name, strlen(name));
    buf_fmt(&js, ",\"min_engine\":%u,\"source_bytes\":%zu,\"cart_bytes\":%zu,\"link_chars\":%zu,\"link_file\":", (unsigned)(cart.p[8] | cart.p[9] << 8), src.n, cart.n, link.n);
    if (link_ok) json_str(&js, lp, strlen(lp)); else buf_str(&js, "null");
    buf_fmt(&js, ",\"link_note\":\"%s\",\"text_file\":", link_ok ? (page ? "ready" : "fragment only: pass --page URL (or TINY9_PAGE) to prefix the console page address") : "too long for a link (over 64000 chars): paste the text form instead");
    json_str(&js, tp, strlen(tp)); buf_fmt(&js, ",\"text_chars\":%zu}\n", text.n);
    fputs((char *)js.p, sim_stdout());
    buf_free(&src); buf_free(&meta); buf_free(&blobs); buf_free(&cart); buf_free(&js); buf_free(&b64); buf_free(&t32); buf_free(&link); buf_free(&text);
    return 0;
}
int cmd_docs(const char *name) {
    size_t n;
    if (!strcmp(name, "input")) { fputs(input_help(), stdout); return 0; }
    const char *d = docs_get(name, &n);
    if (!d) { fprintf(stderr, "tiny9 docs: unknown document '%s' (ai, advanced, api, graphics, short, critique, art, genres, demake, checklist, input, skill, c)\n", name); return 2; }
    fwrite(d, 1, n, stdout);
    return 0;
}
