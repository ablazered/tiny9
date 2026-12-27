#include <stdlib.h>
#include <string.h>
#include "tinyk.h"

enum { CHECK_FRAMES = 1600 };

int check_exec(const SimCfg *cfg, int has_input, Report *rep, Buf *log, void (*take_log)(Buf *log, void *ctx), void *lctx) {
    SimCfg idle = *cfg;
    idle.masks = NULL; idle.on_frame = NULL;
    memset(rep, 0, sizeof *rep);
    if (sim_run(cfg, &rep->run) < 0) return -1;
    take_log(log, lctx);
    if (has_input && !rep->run.load_failed) { sim_run(&idle, &rep->idle); rep->have_idle = 1; }
    rep->src = cfg->src; rep->len = cfg->len; rep->profile = cfg->profile; rep->has_input = has_input; rep->log = log->p ? (char *)log->p : "";
    if (strstr(rep->log, "repaired:")) syntax_error(rep->src, rep->len, rep->syntax_msg, sizeof rep->syntax_msg);
    return 0;
}

/* counts[0] is the number of problems and counts[1] the number of warnings. Returns -1 on an unknown profile. */
int check_game(const uint8_t *file, size_t len, const char *profile, void (*take_log)(Buf *log, void *ctx), void *lctx, Buf *out, int counts[2]) {
    Program prog; char err[200];
    if (program_open(file, len, &prog, err, sizeof err)) {
        buf_fmt(out, "Tiny9 check of my game: %s\nRESULT: FAIL\nPROBLEMS (fix these first):\n  - %s\n", profile, err);
        counts[0] = 1; counts[1] = 0;
        return 0;
    }
    uint32_t *masks = calloc(CHECK_FRAMES + 1, sizeof *masks);
    input_sweep(masks, CHECK_FRAMES, 0);
    SimCfg cfg = {NULL, 0, profile, 0x5EED, CHECK_FRAMES, masks, NULL, NULL, 0, NULL, 0, NULL, 1};   /* The last field is 1 because the input sweep itself responds to the system keyboard. */
    program_cfg(&prog, &cfg);
    Report rep; Buf log = {0}, issues = {0};
    int rc = check_exec(&cfg, 1, &rep, &log, take_log, lctx);
    if (rc == 0) {
        program_report(&prog, &rep);
        rep.path = "game.lua";
        buf_fmt(out, "Tiny9 check of my game (%s): %s, %d frames of automatic button presses.\n", rep.kind, profile, rep.run.frames_run);
        report_issues(&rep, &issues, counts);
        buf_put(out, issues.p, issues.n);
        buf_put(out, "", 1);
    }
    sim_free(&rep.run); sim_free(&rep.idle); buf_free(&log); buf_free(&issues); free(masks); program_free(&prog);
    return rc;
}
