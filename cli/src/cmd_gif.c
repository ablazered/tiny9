#include <stdlib.h>
#include "cli.h"
#include "tc.h"

typedef struct { Gif *g; const char *path; int every, scale, fps_div; } GifCtx;
static void on_gif(void *c, int frame, const Frame *f) {
    GifCtx *x = c;
    if (!x->g) { x->g = gif_open(x->path, f->w, f->h, x->scale, tc_fps() / x->every > 0 ? tc_fps() / x->every : 1); if (!x->g) return; }
    if ((frame - 1) % x->every == 0) gif_frame(x->g, f);
}
int cmd_gif(const Opts *o) {
    Loaded game;
    if (loaded_open(o, &game)) return 2;
    if (!o->out) { fprintf(stderr, "tiny9 gif: need --out file.gif\n"); return 2; }
    int frames = o->frames > 0 ? o->frames : 300, has;
    uint32_t *masks = calloc((size_t)frames + 1, sizeof *masks);
    static KbdScript kbd;
    if (build_input(o, masks, frames, 0, &has, &kbd)) return 2;
    GifCtx gc = {NULL, o->out, o->every > 0 ? o->every : 1, o->scale > 0 && o->scale <= 4 ? o->scale : 2, 0};
    char lg[500]; snprintf(lg, sizeof lg, "%s.log", o->out);
    sim_capture_log(lg);
    SimCfg cfg = {NULL, 0, o->profile, o->seed ? o->seed : 0x5EED, frames, masks, on_gif, &gc, 0, NULL, 0, &kbd, 0};
    program_cfg(&game.prog, &cfg);
    SimResult r;
    int rc = sim_run(&cfg, &r);
    if (rc < 0) fprintf(sim_stdout(), "tiny9: unknown board '%s'\n", o->profile);
    else if (r.load_failed) { fprintf(sim_stdout(), "tiny9 gif: the game does not load: %s\n", r.load_msg); rc = 1; }
    else if (!gc.g || gif_close(gc.g)) { fprintf(sim_stdout(), "tiny9 gif: cannot write %s\n", o->out); rc = 1; }
    else fprintf(sim_stdout(), "{\"gif\":\"%s\",\"frames\":%d,\"fps\":%d,\"scale\":%d}\n", o->out, r.frames_run, r.fps / gc.every, gc.scale);
    sim_free(&r); free(masks); loaded_free(&game);
    return rc ? 1 : 0;
}
