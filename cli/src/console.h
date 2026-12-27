/* The Tiny9 console command language, shared by the CLI and the page's ?debug=1 console. Commands are text lines separated by ';'. */
#ifndef CONSOLE_H
#define CONSOLE_H
#include "tinyk.h"

typedef struct {
    int (*read_src)(const char *name, Buf *out);                                 /* Reads a file path or URL into out. Returns 0 on success. */
    int (*write_out)(const char *name, const void *data, size_t n, const char *kind);   /* kind is "png" (screenshot) or "t9" (cart). Returns 0 on success. */
    void (*log_take)(Buf *out);
    const char *(*page_url)(void);                                               /* prefix of share links, "" when unknown */
} ConHost;

void con_init(const ConHost *h);
int con_exec(const char *script, Buf *out);      /* Runs the commands and appends their text to out. Returns 0 on success, 1 when a command fails (the rest are skipped). */
void con_verdict(Buf *out);
int con_live(uint32_t dt_ms, uint32_t mask);     /* For the page: runs the frames due after dt_ms of real time and records the buttons. Returns the number of frames run. */
int con_frame(void);                             /* updates run so far, -1 when no console game is running */
int con_owned(void);
const char *con_name(void);

typedef struct { int frame; char *text; } Poke;
typedef struct { uint32_t *masks; int n, cap; Poke *pokes; int np, cappk; } Line;   /* the inputs and pokes since the load: replaying them rebuilds the state */
typedef struct { char name[24]; Line line; } Snap;
enum { MAX_SNAPS = 256, MAX_RECS = 64, MAX_FRAMES = 200000 };   /* MAX_FRAMES limits the time of one command */
typedef struct { char name[24]; char *text; } Rec;
typedef struct {
    ConHost host;
    int loaded; char name[120], profile[48]; Buf src;
    SimResult r; SimClock clk; Line line; Buf log;
    Snap snaps[MAX_SNAPS]; int nsnaps;
    Rec recs[MAX_RECS]; int nrecs; int recording; Buf rec_text; int rec_n;
    uint32_t live_acc, seen_frame;                       /* seen_frame is tc_frame() after the console's last step. A different value means that the page started another program. */
} Con;
extern Con con;

void line_free(Line *l);
int play_load(const char *name, Buf *out);
int play_open(const char *arg, Buf *out);
int play_run(int frames, uint32_t mask, Buf *out);
int play_live(uint32_t dt_ms, uint32_t mask);    /* -1 when the console does not own the running program */
int play_save(const char *name, Buf *out);
int play_restore(const char *name, Buf *out);
void log_pull(void);
void play_frame_line(Buf *out);

int con_peek(const char *expr, Buf *out);
int con_poke(const char *stmt, Buf *out);
int play_poke(const char *name, const char *value, Buf *out);

int con_screen(const char *arg, Buf *out);
int con_shot(const char *arg, Buf *out);
int con_pack(Buf *out);
#endif
