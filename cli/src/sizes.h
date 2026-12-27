/* `tiny9 check --sizes`: runs the game once per screen size and reports findings per run. */
#ifndef SIZES_H
#define SIZES_H
#include "cli.h"

enum { SZ_MIN, SZ_LIST, SZ_BOARD, MAX_SIZES = 24, MAX_FINDINGS = 24 };
typedef struct { int error; char kind[16]; char msg[400]; } Finding;
typedef struct {
    int w, h, kind; const char *id;                                      /* id: the board id of the run (catalog id or "WxH"). */
    int real;                                                            /* 1: a catalog board with its own profile. 0: the base board with another display and no panel bus. */
    int cost_comparable;
    char chip[48];                                                       /* Storage for the text that run.chip_profile points to. */
    SimResult run; Watch watch; Report rep; char shot[400];
    Finding finding[MAX_FINDINGS]; int nfind;
} SizeRun;
typedef struct { char dump[400], log[400], shot[400]; } SizePaths;
typedef struct { const char *path; const Program *prog; ScreenDecl decl; int min_w, min_h; const char *base_id; } SizesCtx;   /* min_w, min_h: the smallest display of the run set (the declared size, else 400x240) */

void sizes_paths(const char *dir, int w, int h, SizePaths *p);
int sizes_spawn(const Opts *o, const char *dir, const SizeRun *r);                                 /* Runs one size in a new process of this program, so the core state is fresh. Returns 0, or -1 on failure. */
int sizes_collect(const char *dir, SizeRun *r, char **log);                                        /* Reads the run result into r (run, watch, shot) and the engine log into log (malloc'ed). Returns -1 if the child wrote no result. */
int sizes_plan(const Opts *o, const SizesCtx *c, SizeRun *runs, int max, char *skipped, size_t skipcap);   /* The screens are sorted smallest first. skipped receives the entries that are left out. */
void sizes_judge(const SizesCtx *c, SizeRun *runs, int n);                                          /* runs[0] is the baseline. */
void sizes_json(const SizesCtx *c, const SizeRun *runs, int n, const char *skipped, Buf *out);
void sizes_text(const SizesCtx *c, const SizeRun *runs, int n, const char *skipped, Buf *out);
int sizes_errors(const SizeRun *runs, int n);
#endif
