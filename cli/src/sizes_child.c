/* Each size runs in its own process: the engine core keeps state in statics. */
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <unistd.h>
#else
#include <unistd.h>
#endif
#include "sizes.h"

enum { SHOT_FRAME = 900 };

typedef struct { size_t size; SimResult run; Watch watch; int shot_ok; char chip[48]; } Dump;   /* File layout: this struct, then run.nhashes values of type uint32_t. */
static Dump dump;

void sizes_paths(const char *dir, int w, int h, SizePaths *p) {
    snprintf(p->dump, sizeof p->dump, "%s/size-%dx%d.bin", dir, w, h);
    snprintf(p->log, sizeof p->log, "%s/size-%dx%d.log", dir, w, h);
    snprintf(p->shot, sizeof p->shot, "%s/size-%dx%d.png", dir, w, h);
}

typedef struct { tc_board board; char text[5][64]; } BaseCopy;
static void snapshot(BaseCopy *c, const tc_board *b) {      /* board_resized may overwrite the slot that holds b, so the strings are copied here. */
    c->board = *b;
    snprintf(c->text[0], 64, "%s", b->id); snprintf(c->text[1], 64, "%s", b->name); snprintf(c->text[2], 64, "%s", b->board); snprintf(c->text[3], 64, "%s", b->chip); snprintf(c->text[4], 64, "%s", b->panel);
    c->board.id = c->text[0]; c->board.name = c->text[1]; c->board.board = c->text[2]; c->board.chip = c->text[3]; c->board.panel = c->text[4];
}

typedef struct { const char *path; int frame, ok; } ShotCtx;
static void on_frame(void *ctx, int frame, const Frame *f) {
    ShotCtx *s = ctx;
    if (frame == s->frame) s->ok = png_write(s->path, f, 1) == 0;
}

static int parse_spec(const char *spec, int *w, int *h, char *id, size_t idn) {
    char *e;
    long a = strtol(spec, &e, 10);
    if (*e != 'x') return -1;
    long b = strtol(e + 1, &e, 10);
    if (a < 1 || b < 1 || (*e && *e != ':')) return -1;
    *w = (int)a; *h = (int)b;
    snprintf(id, idn, "%s", *e == ':' ? e + 1 : "");
    return 0;
}

int cmd_size_child(const Opts *o) {
    int w, h;
    char id[80];
    if (parse_spec(o->size_run, &w, &h, id, sizeof id)) { fprintf(stderr, "tiny9: --size-run needs WxH or WxH:BOARD\n"); return 2; }
    if (!o->out) { fprintf(stderr, "tiny9: --size-run needs --out DIR\n"); return 2; }
    Loaded game;
    if (loaded_open(o, &game)) return 2;
    static BaseCopy base;
    snapshot(&base, board_lookup(o->profile));
    const char *profile = id;
    if (!id[0]) {
        const tc_board *b = board_resized(&base.board, w, h);
        if (!b) { fprintf(stderr, "tiny9: a %dx%d display does not fit this build\n", w, h); loaded_free(&game); return 2; }
        profile = b->id;
    }
    int frames = o->frames > 0 ? o->frames : 1600;
    uint32_t *masks = calloc((size_t)frames + 1, sizeof *masks);
    int has;
    static KbdScript kbd;
    if (build_input(o, masks, frames, !(o->keys || o->input_file), &has, &kbd)) { free(masks); loaded_free(&game); return 2; }
    SizePaths p;
    sizes_paths(o->out, w, h, &p);
    sim_capture_log(p.log);
    ShotCtx sc = { p.shot, frames * SHOT_FRAME / 1600 > 0 ? frames * SHOT_FRAME / 1600 : 1, 0 };
    SimCfg cfg = {NULL, 0, profile, o->seed ? o->seed : 0x5EED, frames, masks, on_frame, &sc, 0, NULL, 0, &kbd, !(o->keys || o->input_file)};
    program_cfg(&game.prog, &cfg);
    watch_on(&dump.watch);
    int rc = sim_run(&cfg, &dump.run) < 0 ? 2 : 0;
    watch_off();
    fflush(stdout);
    if (!rc) {
        dump.shot_ok = sc.ok;
        dump.size = sizeof dump;
        snprintf(dump.chip, sizeof dump.chip, "%s", dump.run.chip_profile ? dump.run.chip_profile : "");
        Buf out = {0};
        buf_put(&out, &dump, sizeof dump);
        buf_put(&out, dump.run.hashes, sizeof(uint32_t) * (size_t)dump.run.nhashes);
        if (file_write(p.dump, out.p, out.n)) { fprintf(stderr, "tiny9: cannot write %s\n", p.dump); rc = 2; }
        buf_free(&out);
    }
    sim_free(&dump.run);
    free(masks);
    loaded_free(&game);
    return rc;
}

static int self_exe(char *buf, size_t n) {
#ifdef _WIN32
    DWORD k = GetModuleFileNameA(NULL, buf, (DWORD)n);
    return k > 0 && k < n ? 0 : -1;
#elif defined(__APPLE__)
    uint32_t sz = (uint32_t)n;
    return _NSGetExecutablePath(buf, &sz);
#else
    ssize_t k = readlink("/proc/self/exe", buf, n - 1);
    if (k <= 0) return -1;
    buf[k] = 0;
    return 0;
#endif
}
static void quote(Buf *b, const char *s) {
#ifdef _WIN32
    buf_str(b, "\"");
    for (; *s; s++) { if (*s == '"') buf_str(b, "\\"); buf_put(b, s, 1); }
    buf_str(b, "\"");
#else
    buf_str(b, "'");
    for (; *s; s++) { if (*s == '\'') buf_str(b, "'\\''"); else buf_put(b, s, 1); }
    buf_str(b, "'");
#endif
}

int sizes_spawn(const Opts *o, const char *dir, const SizeRun *r) {
    char exe[1024], spec[96];
    if (self_exe(exe, sizeof exe)) { fprintf(stderr, "tiny9: cannot find its own executable\n"); return -1; }
    snprintf(spec, sizeof spec, "%dx%d%s%s", r->w, r->h, r->real ? ":" : "", r->real ? r->id : "");
    Buf cmd = {0};
#ifdef _WIN32
    buf_str(&cmd, "\"");                                    /* cmd.exe /c strips one outer pair of quotes */
#endif
    quote(&cmd, exe);
    buf_str(&cmd, " check");
    for (int i = 0; i < o->nargs; i++) {
        const char *a = o->args[i];
        if (!strcmp(a, "--sizes")) { if (i + 1 < o->nargs && sizes_list_ok(o->args[i + 1])) i++; continue; }
        if (!strcmp(a, "--out") && i + 1 < o->nargs) { i++; continue; }
        buf_str(&cmd, " "); quote(&cmd, a);
    }
    buf_str(&cmd, " --out "); quote(&cmd, dir);
    buf_str(&cmd, " --size-run "); quote(&cmd, spec);
#ifdef _WIN32
    buf_str(&cmd, "\"");
#endif
    buf_put(&cmd, "", 1);
    fflush(NULL);
    int st = system((char *)cmd.p);
    buf_free(&cmd);
    return st == 0 ? 0 : -1;
}

int sizes_collect(const char *dir, SizeRun *r, char **log) {
    SizePaths p;
    sizes_paths(dir, r->w, r->h, &p);
    Buf f = {0}, l = {0};
    const Dump *d = NULL;
    int bad = file_read(p.dump, &f) || f.n < sizeof *d;
    if (!bad) { d = (const Dump *)f.p; bad = d->size != sizeof *d || f.n != sizeof *d + sizeof(uint32_t) * (size_t)d->run.nhashes; }
    if (!bad) {
        r->run = d->run; r->watch = d->watch;
        r->run.chip_profile = d->chip[0] ? strcpy(r->chip, d->chip) : NULL;
        r->run.hashes = malloc(sizeof(uint32_t) * ((size_t)d->run.nhashes + 1));
        memcpy(r->run.hashes, f.p + sizeof *d, sizeof(uint32_t) * (size_t)d->run.nhashes);
        r->run.caphashes = r->run.nhashes;
        if (!d->shot_ok) r->shot[0] = 0;
    }
    file_read(p.log, &l);
    *log = strdup(l.p ? (char *)l.p : "");
    buf_free(&f); buf_free(&l);
    remove(p.dump); remove(p.log);
    return bad ? -1 : 0;
}
