#include <stdlib.h>
#include <string.h>
#include "cli.h"
#include "tc.h"

enum { MAX_SHOTS = 16, KEEP = 4 };
typedef struct {
    int shots[MAX_SHOTS], n, next; Report *rep; const char *dir; char err[300];
    Frame kept[KEEP]; uint8_t *store[KEEP]; int nkept;      /* The first shots are copied for the contact sheet because the engine reuses the frame buffer. */
} ShotCtx;
static void on_shot(void *c, int frame, const Frame *f) {
    ShotCtx *s = c;
    while (s->next < s->n && frame >= s->shots[s->next]) {
        char p[400]; snprintf(p, sizeof p, "%s/f%d.png", s->dir, s->shots[s->next]);
        if (png_write(p, f, 2)) snprintf(s->err, sizeof s->err, "cannot write %s", p);
        else {
            snprintf(s->rep->shots[s->rep->nshots++], sizeof s->rep->shots[0], "%s", p);
            if (s->nkept < KEEP && (s->store[s->nkept] = malloc((size_t)(f->stride * f->h)))) { memcpy(s->store[s->nkept], f->bits, (size_t)(f->stride * f->h)); s->kept[s->nkept] = *f; s->kept[s->nkept].bits = s->store[s->nkept]; s->nkept++; }
        }
        s->next++;
    }
}
static int parse_shots(const char *t, int *out, int max) {
    int n = 0;
    while (t && *t && n < max) { out[n++] = atoi(t); const char *c = strchr(t, ','); t = c ? c + 1 : NULL; }
    return n;
}
int build_input(const Opts *o, uint32_t *m, int frames, int check, int *has, KbdScript *kbd) {
    Buf text = {0}; char err[200] = "";
    *has = 0;
    if (check) { input_sweep(m, frames, o->has_random ? o->random_seed : 0); *has = 1; return 0; }
    if (o->input_file && file_read(o->input_file, &text)) { fprintf(stderr, "tiny9: cannot read input script %s\n", o->input_file); return -1; }
    if (o->keys) buf_fmt(&text, "\n%s", o->keys);
    if (text.n && input_parse_kbd((char *)text.p, m, frames, kbd, err, sizeof err)) { fprintf(stderr, "tiny9: input script: %s\n%s", err, input_help()); buf_free(&text); return -1; }
    buf_free(&text);
    if (o->has_random) input_random(m, frames, o->random_seed);
    for (int i = 0; i < frames; i++) if (m[i] & (uint32_t)COVERED) *has = 1;
    return 0;
}
static void take_file_log(Buf *log, void *path) { fflush(stdout); file_read((const char *)path, log); }
int cmd_run(const Opts *o, int check) {
    Loaded game;
    if (o->shell ? loaded_shell(o, &game) : loaded_open(o, &game)) return 2;
    const char *dir = o->out ? o->out : "tiny9-out";
    if (make_dir(dir)) { fprintf(stderr, "tiny9: cannot create %s\n", dir); return 2; }
    char logp[400]; snprintf(logp, sizeof logp, "%s/engine.log", dir);
    int frames = o->frames > 0 ? o->frames : check ? 1600 : 600;
    uint32_t *masks = calloc((size_t)frames + 1, sizeof *masks);
    Report rep; memset(&rep, 0, sizeof rep);
    int has;
    static KbdScript kbd;
    if (build_input(o, masks, frames, check, &has, &kbd)) return 2;
    static ShotCtx sc;
    sc.rep = &rep; sc.dir = dir;
    if (o->shots) sc.n = parse_shots(o->shots, sc.shots, MAX_SHOTS);
    else if (check) { static const int f[4] = {60, 300, 900, 1500}; for (int i = 0; i < 4; i++) sc.shots[sc.n++] = f[i] * frames / 1600 > 0 ? f[i] * frames / 1600 : 1; }
    else { sc.shots[0] = frames / 2 > 0 ? frames / 2 : 1; sc.shots[1] = frames; sc.n = frames > 1 ? 2 : 1; }
    sim_capture_log(logp);
    SimCfg cfg = {NULL, 0, o->profile, o->seed ? o->seed : 0x5EED, frames, masks, on_shot, &sc, 0, NULL, 0, &kbd, check && !kbd.n && !o->keys && !o->input_file};
    program_cfg(&game.prog, &cfg);
    Buf log = {0};
    if (check_exec(&cfg, has, &rep, &log, take_file_log, (void *)logp) < 0) { fprintf(stderr, "tiny9: unknown board '%s' (tiny9 boards lists them)\n", o->profile); return 2; }
    program_report(&game.prog, &rep);
    rep.max_words = o->max_words;
    rep.path = o->game;
    if (check && sc.nkept > 1) {
        char cp[400]; snprintf(cp, sizeof cp, "%s/contact.png", dir);
        if (!png_contact(cp, sc.kept, sc.nkept, 1) && rep.nshots < MAX_SHOTS) snprintf(rep.shots[rep.nshots++], sizeof rep.shots[0], "%s", cp);
    }
    Buf js = {0}, why = {0};
    report_json(&rep, &js);
    char rp[400]; snprintf(rp, sizeof rp, "%s/report.json", dir);
    file_write(rp, js.p, js.n);
    if (sc.err[0]) fprintf(sim_stdout(), "warning: %s\n", sc.err);
    int pass = report_pass(&rep, &why);
    if (check && !o->json) { Buf t = {0}; report_text(&rep, &t); fputs((char *)t.p, sim_stdout()); fprintf(sim_stdout(), "files: %s/ (report.json, engine.log%s)\n", dir, rep.nshots ? ", f<frame>.png" : ""); buf_free(&t); }
    else fputs((char *)js.p, sim_stdout());
    sim_free(&rep.run); sim_free(&rep.idle); buf_free(&js); buf_free(&why); buf_free(&log); loaded_free(&game); free(masks); for (int i = 0; i < sc.nkept; i++) free(sc.store[i]);
    return check ? !pass : rep.run.load_failed;
}
