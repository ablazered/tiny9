#include <stdlib.h>
#include <string.h>
#include "console.h"
#include "tc.h"

static int pixel(const uint8_t *s, int stride, int x, int y) { return (s[y * stride + (x >> 3)] >> (7 - (x & 7))) & 1; }
static int need_game(Buf *out) {
    if (con.loaded && !con.r.load_failed) return 0;
    buf_str(out, "error: no game is loaded (load <file|url>)\n");
    return 1;
}
/* screen [full] [x y w h]: one character per 4x4 block, or per pixel with `full`. Coordinates are in screen pixels. */
int con_screen(const char *arg, Buf *out) {
    if (need_game(out)) return 1;
    int full = 0, x0 = 0, y0 = 0, w = con.r.w, h = con.r.h, v[4], nv = 0;
    char *t = strdup(arg), *save = NULL;
    for (char *w_ = strtok_r(t, " \t", &save); w_; w_ = strtok_r(NULL, " \t", &save)) {
        if (!strcmp(w_, "full")) full = 1;
        else if (nv < 4) v[nv++] = atoi(w_);
        else nv = 5;
    }
    free(t);
    if (nv == 4) { x0 = v[0]; y0 = v[1]; w = v[2]; h = v[3]; }
    else if (nv) { buf_str(out, "error: screen [full] [x y w h]\n"); return 1; }
    if (x0 < 0 || y0 < 0 || w < 1 || h < 1 || x0 + w > con.r.w || y0 + h > con.r.h) { buf_fmt(out, "error: the region must lie inside the %dx%d screen\n", con.r.w, con.r.h); return 1; }
    int bw = full ? 1 : 4, cols = (w + bw - 1) / bw, rows = (h + bw - 1) / bw;
    static const char ramp[] = " .:-=+*%#@";
    const uint8_t *s = tc_screen();
    buf_fmt(out, "screen %dx%d at %d,%d, %s (frame %u)\n+", w, h, x0, y0, full ? "1 char = 1 px" : "1 char = 4x4 px", tc_frame());
    for (int c = 0; c < cols; c++) buf_str(out, "-");
    buf_str(out, "+\n");
    for (int r = 0; r < rows; r++) {
        buf_str(out, "|");
        for (int c = 0; c < cols; c++) {
            int ink = 0, area = 0;
            for (int y = y0 + r * bw; y < y0 + (r + 1) * bw && y < y0 + h; y++)
                for (int x = x0 + c * bw; x < x0 + (c + 1) * bw && x < x0 + w; x++) { ink += pixel(s, con.r.stride, x, y); area++; }
            buf_put(out, full ? (ink ? "#" : ".") : (ink ? &ramp[(ink * 9 + area - 1) / area] : &ramp[0]), 1);
        }
        buf_str(out, "|\n");
    }
    buf_str(out, "+");
    for (int c = 0; c < cols; c++) buf_str(out, "-");
    buf_str(out, "+\n");
    return 0;
}

int con_shot(const char *arg, Buf *out) {
    if (need_game(out)) return 1;
    char name[160];
    if (*arg) snprintf(name, sizeof name, "%.150s", arg); else snprintf(name, sizeof name, "shot-%u.png", tc_frame());
    Buf png = {0};
    Frame f = {tc_screen(), con.r.w, con.r.h, con.r.stride};
    png_encode(&png, &f, 2);
    int bad = !con.host.write_out || con.host.write_out(name, png.p, png.n, "png");
    if (bad) buf_fmt(out, "error: cannot write %s\n", name);
    else buf_fmt(out, "shot: %s, %dx%d px, %zu bytes (black ink on white, 2x)\n", name, con.r.w * 2, con.r.h * 2, png.n);
    buf_free(&png);
    return bad;
}

int con_pack(Buf *out) {
    if (need_game(out)) return 1;
    char id[64], name[160], err[200] = "", file[100];
    Buf cart = {0}, b64 = {0}, t32 = {0};
    src_identity((char *)con.src.p, con.src.n, id, sizeof id, name, sizeof name);
    if (cart_build((char *)con.src.p, con.src.n, NULL, id, name, NULL, 0, &cart, err, sizeof err)) { buf_fmt(out, "error: %s\n", err); buf_free(&cart); return 1; }
    base64url(cart.p, cart.n, &b64); base32768(cart.p, cart.n, &t32);
    snprintf(file, sizeof file, "%s.t9", id);
    int wrote = con.host.write_out && !con.host.write_out(file, cart.p, cart.n, "t9");
    buf_fmt(out, "pack: id %s, name \"%s\", source %zu bytes, cart %zu bytes%s%s\n", id, name, con.src.n, cart.n, wrote ? ", file " : "", wrote ? file : "");
    const char *page = con.host.page_url ? con.host.page_url() : "";
    size_t link = strlen(page) + 6 + b64.n;
    if (link <= 64000) buf_fmt(out, "link (%zu chars): %s#cart=%s\n", link, page, (char *)b64.p);
    else buf_str(out, "link: too long for a link (over 64000 chars), use the text below\n");
    buf_fmt(out, "text (%zu bytes):\nTiny9 cart:\n%s\n", t32.n, (char *)t32.p);
    buf_free(&cart); buf_free(&b64); buf_free(&t32);
    return 0;
}
