#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "cli.h"
#include "i2s.h"
#include "imgio.h"

static const char *HELP =
    "tiny9 image IN.png|IN.jpg [options] -o NAME.sheet     picture -> 1-bit sheet bytes for sheet(i, data(\"NAME.sheet\"), w, h)\n"
    "  --size WxH | --width N | --height N   canvas in pixels (one side given: keeps the aspect; none: fits 400x240)\n"
    "  --fit contain|cover|stretch           picture inside the canvas: all of it (default), fill and cut, distort\n"
    "  --crop X,Y,W,H                        use only this part of the picture\n"
    "  --method fs|bayer|thresh|outline      dither: Floyd-Steinberg (default), ordered (backdrops), plain threshold, outline (sprites, line art)\n"
    "  --bayer 2|4|8   --threshold 0..255    matrix side for bayer; threshold level\n"
    "  --contrast X  --gamma X  --bias N     tone: 1 = unchanged; gamma > 1 brightens; bias -255..255\n"
    "  --autolevel PCT                       stretch black and white after cutting this percent of pixels at each end (default 1, 0 = off)\n"
    "  --sharpen PCT  --solid N              unsharp amount; gray values below N stay ink (defaults: outline 120 and 70, others 0)\n"
    "  --invert                              ink where the picture is light\n"
    "  --transparent auto|none|alpha|white|paper   what is clear: nothing; the picture's own transparency; white connected to the border; every white pixel\n"
    "  --tile WxH --grid CxR                 tile size (default 8x8); a grid cuts the picture in C x R cells, each fitted into one tile\n"
    "  -o FILE  --preview FILE.png [--scale N]   the sheet bytes; a PNG of the result (default scale 2; clear pixels show as a gray check)\n"
    "  --slot N  --json                      sheet slot in the printed Lua line (default 1); machine-readable output\n";

typedef struct { I2sOpts o; const char *in, *out, *preview; int scale, slot, json; } ImgArgs;

static int parse_pair(const char *s, int *a, int *b, char sep) {
    char *e; long x = strtol(s, &e, 10);
    if (e == s || tolower((unsigned char)*e) != sep) return -1;
    char *f; long y = strtol(e + 1, &f, 10);
    if (f == e + 1 || *f || x < 0 || y < 0 || x > 100000 || y > 100000) return -1;
    *a = (int)x; *b = (int)y;
    return 0;
}
static int pct(const char *s, int *out) { char *e; double v = strtod(s, &e); if (e == s || *e || v < 0 || v > 1000) return -1; *out = (int)(v * 100 + 0.5); return 0; }
static int pick(const char *s, const char *const *names, int n) { for (int i = 0; i < n; i++) if (!strcmp(s, names[i])) return i; return -1; }

static int parse_args(int argc, char **argv, ImgArgs *a) {
    static const char *const fits[] = {"contain", "cover", "stretch"}, *const methods[] = {"fs", "bayer", "thresh", "outline"}, *const trans[] = {"auto", "none", "alpha", "white", "paper"};
    memset(a, 0, sizeof *a); i2s_defaults(&a->o); a->scale = 2; a->slot = 1;
    for (int i = 0; i < argc; i++) {
        const char *k = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(k, "--invert")) { a->o.invert = 1; continue; }
        if (!strcmp(k, "--json")) { a->json = 1; continue; }
        if (k[0] != '-' || !k[1]) { if (a->in) { fprintf(stderr, "tiny9 image: more than one input (%s, %s)\n", a->in, k); return -1; } a->in = k; continue; }
        if (!v) { fprintf(stderr, "tiny9 image: %s needs a value\n", k); return -1; }
        int bad = 0, t;
        if (!strcmp(k, "-o") || !strcmp(k, "--out")) a->out = v;
        else if (!strcmp(k, "--preview")) a->preview = v;
        else if (!strcmp(k, "--scale")) a->scale = atoi(v);
        else if (!strcmp(k, "--slot")) a->slot = atoi(v);
        else if (!strcmp(k, "--size")) bad = parse_pair(v, &a->o.out_w, &a->o.out_h, 'x');
        else if (!strcmp(k, "--width")) a->o.out_w = atoi(v);
        else if (!strcmp(k, "--height")) a->o.out_h = atoi(v);
        else if (!strcmp(k, "--tile")) bad = parse_pair(v, &a->o.tile_w, &a->o.tile_h, 'x');
        else if (!strcmp(k, "--grid")) bad = parse_pair(v, &a->o.grid_c, &a->o.grid_r, 'x');
        else if (!strcmp(k, "--crop")) { int p[4]; bad = sscanf(v, "%d,%d,%d,%d", &p[0], &p[1], &p[2], &p[3]) != 4; if (!bad) memcpy(a->o.crop, p, sizeof p); }
        else if (!strcmp(k, "--fit")) { t = pick(v, fits, 3); bad = t < 0; a->o.fit = t; }
        else if (!strcmp(k, "--method")) { t = pick(v, methods, 4); bad = t < 0; a->o.method = t; }
        else if (!strcmp(k, "--transparent")) { t = pick(v, trans, 5); bad = t < 0; a->o.transparent = t; }
        else if (!strcmp(k, "--bayer")) a->o.bayer = atoi(v);
        else if (!strcmp(k, "--threshold")) a->o.threshold = atoi(v);
        else if (!strcmp(k, "--bias")) a->o.bias = atoi(v);
        else if (!strcmp(k, "--solid")) a->o.solid = atoi(v);
        else if (!strcmp(k, "--sharpen")) a->o.sharpen = atoi(v);
        else if (!strcmp(k, "--contrast")) bad = pct(v, &a->o.contrast);
        else if (!strcmp(k, "--gamma")) bad = pct(v, &a->o.gamma);
        else if (!strcmp(k, "--autolevel")) { double d = atof(v); a->o.autolevel = (int)(d * 10 + 0.5); bad = d < 0 || d > 49; }
        else { fprintf(stderr, "tiny9 image: unknown option %s (tiny9 image --help)\n", k); return -1; }
        if (bad) { fprintf(stderr, "tiny9 image: bad value '%s' for %s\n", v, k); return -1; }
        i++;
    }
    if (!a->in) { fprintf(stderr, "tiny9 image: need an input picture (tiny9 image --help)\n"); return -1; }
    if (a->scale < 1 || a->scale > 8) { fprintf(stderr, "tiny9 image: --scale is 1 to 8\n"); return -1; }
    return 0;
}

static void blob_name(const char *path, char *out, size_t cap) {
    const char *b = strrchr(path, '/'); b = b ? b + 1 : path;
    snprintf(out, cap, "%s", b);
}
static int write_preview(const char *path, const I2sOut *r, int scale) {
    int w = r->w * scale, h = r->h * scale;
    uint8_t *g = malloc((size_t)w * (size_t)h);
    if (!g) return -1;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int p = r->pix[(size_t)(y / scale) * (size_t)r->w + (size_t)(x / scale)], check = ((x / (2 * scale)) + (y / (2 * scale))) & 1;
            g[(size_t)y * (size_t)w + (size_t)x] = (uint8_t)(p == 2 ? 0 : p == 1 ? 255 : check ? 200 : 160);
        }
    Buf png = {0}; png_encode_gray(&png, g, w, h);
    int rc = file_write(path, png.p, png.n);
    buf_free(&png); free(g);
    return rc;
}

int cmd_image(int argc, char **argv) {
    int help = argc == 0;
    for (int i = 0; i < argc; i++) help |= !strcmp(argv[i], "--help") || !strcmp(argv[i], "-h");
    if (help) { fputs(HELP, argc ? stdout : stderr); return argc ? 0 : 2; }
    ImgArgs a;
    if (parse_args(argc, argv, &a)) return 2;
    Pic pic = {0}; I2sOut r; char err[300] = "";
    int rc = pic_load(a.in, &pic, err, sizeof err);
    if (rc == 2) { fprintf(stderr, "tiny9 image: %s\n", err); return 2; }
    if (rc || i2s_convert(pic.gray, pic.alpha, pic.w, pic.h, &a.o, &r, err, sizeof err)) { fprintf(stderr, "tiny9 image: %s\n", err); pic_free(&pic); return 1; }
    if (a.out && file_write(a.out, r.data, r.len)) { fprintf(stderr, "tiny9 image: cannot write %s\n", a.out); i2s_free(&r); pic_free(&pic); return 2; }
    if (a.preview && write_preview(a.preview, &r, a.scale)) { fprintf(stderr, "tiny9 image: cannot write %s\n", a.preview); i2s_free(&r); pic_free(&pic); return 2; }
    char name[160] = "NAME", lua[300];
    if (a.out) blob_name(a.out, name, sizeof name);
    int dflt = r.tw == 8 && r.th == 8;
    if (dflt) snprintf(lua, sizeof lua, "sheet(%d, data(\"%s\"), %d, %d)", a.slot, name, r.w, r.h);
    else snprintf(lua, sizeof lua, "sheet(%d, data(\"%s\"), %d, %d, %d, %d)", a.slot, name, r.w, r.h, r.tw, r.th);
    if (a.json) {
        Buf js = {0};
        buf_fmt(&js, "{\"source\":[%d,%d],\"w\":%d,\"h\":%d,\"tile\":[%d,%d],\"tiles\":%d,\"planes\":%d,\"bytes\":%zu,\"ink\":%d,\"clear\":%d,\"out\":", pic.w, pic.h, r.w, r.h, r.tw, r.th, r.tiles, r.planes, r.len, r.ink, r.clear);
        if (a.out) json_str(&js, a.out, strlen(a.out)); else buf_str(&js, "null");
        buf_str(&js, ",\"lua\":"); json_str(&js, lua, strlen(lua)); buf_str(&js, "}\n");
        fputs((char *)js.p, stdout); buf_free(&js);
    }
    else {
        printf("%s: %dx%d px, %d plane%s, %zu bytes, tile %dx%d (%d tiles), ink %d%%, clear %d%%\n", name, r.w, r.h, r.planes, r.planes == 1 ? "" : "s", r.len, r.tw, r.th, r.tiles, r.ink * 100 / (r.w * r.h), r.clear * 100 / (r.w * r.h));
        printf("Lua: %s\n", lua);
        if (!a.out) puts("(no -o: nothing was written; add -o NAME.sheet)");
        if (a.preview) printf("preview: %s (x%d)\n", a.preview, a.scale);
    }
    i2s_free(&r); pic_free(&pic);
    return 0;
}
