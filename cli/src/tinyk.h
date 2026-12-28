#ifndef TINYK_H
#define TINYK_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "tc.h"
#include "cart.h"
#include "board_json.h"
enum { TC_KIT_SONGS = 32 };

#define TINYK_VERSION "1.0.1"      /* the release: cli/wheels.py takes it from here, and the release workflow compares it with the tag */

typedef struct { uint8_t *p; size_t n, cap; } Buf;
void buf_put(Buf *b, const void *d, size_t n);
void buf_str(Buf *b, const char *s);
void buf_fmt(Buf *b, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void buf_free(Buf *b);
int file_read(const char *path, Buf *out);                 /* Returns 0 on success. out->p holds a NUL-terminated copy. */
int file_write(const char *path, const void *d, size_t n);
void json_str(Buf *b, const char *s, size_t n);
int make_dir(const char *path);

void deflate_raw(const uint8_t *in, size_t n, Buf *out);
void deflate_zlib(const uint8_t *in, size_t n, Buf *out);

/* 1-bit frames in the packed row format of the engine screen (MSB first, 1 = ink). */
typedef struct { const uint8_t *bits; int w, h, stride; } Frame;
int png_write(const char *path, const Frame *f, int scale);
void png_encode(Buf *out, const Frame *f, int scale);
int png_contact(const char *path, const Frame *fs, int n, int scale);

typedef struct Gif Gif;
Gif *gif_open(const char *path, int w, int h, int scale, int fps);
void gif_frame(Gif *g, const Frame *f);                                  /* A frame identical to the previous frame only extends the duration of the previous frame. */
int gif_close(Gif *g);

int cart_build(const char *src, size_t n, const Buf *blobs, const char *id, const char *name, const Buf *cover, int min_engine, Buf *out, char *err, size_t errn);   /* blobs: NULL or a blobs_body() body. cover: NULL or a cover_record() record. min_engine is raised to the version the program needs. */
int cart_build_wasm(const Buf *wasm, const Buf *meta, const char *id, const char *name, const Buf *cover, int min_engine, Buf *out, char *err, size_t errn);   /* meta: `-- key: value` lines with the help and the screen. The cart is marked as compiled (docs/cart.md). */
int cart_build_file(const uint8_t *file, size_t n, const char *target, const char *name, const char *ext, const Buf *cover, Buf *out, char *err, size_t errn);   /* Builds a data cart for `target` from a user file (docs/cart.md, "User files"). */
void src_identity(const char *src, size_t n, char *id, size_t idn, char *name, size_t namen);
void base64url(const uint8_t *d, size_t n, Buf *out);
void base32768(const uint8_t *d, size_t n, Buf *out);

int blobs_use(const char *dir, const Buf *src, Buf *body);   /* blob-dir: fills body (table, src, files of dir). Later runs read data(name) from body. Returns 0, or 2 with a message on stderr. */
int syntax_error(const char *src, size_t n, char *msg, size_t cap);

/* Per-frame button masks (engine TC_BTN_* bits). Bit 31 marks a frame the script covers. */
#include "keys.h"
void input_random(uint32_t *masks, int frames, uint32_t seed);
void input_sweep(uint32_t *masks, int frames, uint32_t seed);

typedef struct {
    const char *src; size_t len;
    const char *profile; uint64_t seed;
    int frames; const uint32_t *masks;
    void (*on_frame)(void *ctx, int frame, const Frame *screen);         /* Called after every update. frame is the number of updates run so far. */
    void *ctx;
    int kind; const uint8_t *bin; size_t bin_len;                        /* SIM_LUA runs src. SIM_CART runs the .t9 file in bin (Lua, WASM or data) with src as Lua text for reports. SIM_WASM runs the module in bin. */
    const KbdScript *kbd; int kbd_auto;                                  /* Keyboard answers by the frame of the request. kbd_auto: a keyboard request with no answer gets "AAA123" and Done. */
} SimCfg;
enum { SIM_LUA = 0, SIM_CART, SIM_WASM, SIM_SHELL };
typedef struct {
    int load_failed; char load_msg[2200];
    char run_error[2200];
    int fps, frames_run, w, h, stride;
    int changes, distinct, ink_max, bbox[4];
    int ink_frames, band_empty[4];                                       /* ink_frames: frames with ink. band_empty: ink frames with a one-color left, top, right or bottom band (1/6 of the logical screen). */
    int screen_w, screen_h;
    uint32_t instr_max, worst_frame; uint64_t instr_sum, instr_seen, us_sum;
    uint32_t us_max, over_budget; long budget_us; int timed_frames;
    int estimated; uint32_t over_surely;                                 /* estimated: the cost is an estimate for machine code. over_surely: frames over budget even at the low end of the estimate (SIM_EST_LOW). */
    int onsets, audible_frames;
    int song_seen, nsongs;
    struct { int ms, ntrk, notes[TC_MUSIC_TRACKS], lo[TC_MUSIC_TRACKS], hi[TC_MUSIC_TRACKS]; } songs[TC_KIT_SONGS];
    uint32_t *hashes; int nhashes, caphashes;                            /* One hash per update frame, allocated with malloc */
    const char *chip_profile; uint32_t panel_full_us, panel_max_us, bus_limited, refresh_us, max_refresh_hz; uint64_t panel_sum_us, period_sum_us;
    int help_long; char help_long_text[48];
    int hints_undeclared, hints_unused;
    int hints_missing;                                                   /* The game reads 3 or more of the A, B, X and Y buttons and never calls hints() */
    char hints_long[64];                                                 /* the first hints() label of more than 2 words, "" for none */
    int kbd_answers, kbd_auto_answers, kbd_stuck;                        /* System keyboards answered by script and by kbd_auto. kbd_stuck: 1 + the frame of a keyboard left open with no answer (0 = none). */
    int diff_unused;
    int help_present, help_cut;
    uint32_t heap_peak, heap_cap, pool_used, pool_cap, code_in_heap;     /* Lua memory in device bytes (32-bit pointers): heap peak and cap, code pool used and cap, code that did not fit the pool (in heap) */
    int flicker_px;
} SimResult;
enum { SIM_EST_LOW = 90, SIM_EST_HIGH = 125 };                           /* Board time is SIM_EST_LOW..SIM_EST_HIGH per cent of the machine-code estimate. */
typedef struct { uint32_t now; int rem, calls, audible, prev_audible; uint32_t last_hash; } SimClock;
extern uint64_t sim_seed;
int sim_load(const char *src, size_t len, const char *profile, uint64_t seed, SimResult *r, SimClock *c);   /* Returns 0 (r->load_failed is set if the text did not load) or -1 for an unknown profile */
int sim_tick(SimClock *c, int fps);                                      /* One tc_advance call with exactly one update and the audio of that frame. Returns the number of updates run. */
void sim_note_frame(SimResult *r, SimClock *c);
void sim_finish(SimResult *r);
void *sim_lua(void);
int sim_run(const SimCfg *c, SimResult *r);                              /* Returns 0 on success or -1 for an unknown profile. */
void sim_set_program(int kind, const uint8_t *bin, size_t len);          /* Program that the next sim_load starts (SIM_*). sim_run sets the program from its SimCfg. */
void sim_store_put(const char *key, const uint8_t *cart, size_t len);
void sim_fresh_saves(void);                                              /* Empties the game's save image before a run. No-op in the web page. */
void sim_free(SimResult *r);
int sim_set_blobs(const uint8_t *body, size_t len, char *err, size_t errn);   /* Sets the blobs for data(name) in games loaded after this call (docs/cart.md). NULL clears. Returns 0, or -1 with the reason in err. */
void sim_capture_log(const char *path);
FILE *sim_stdout(void);

/* Lowest engine version a program needs: the largest `@N` in tools/api.def among the engine names the program uses, 0 for none. */
int engine_need_lua(const char *src, size_t n);                          /* the global names of the Lua text (comments, strings and `t.name` / `o:name` fields left out) */
int engine_need_wasm(const uint8_t *module, size_t n);
int engine_need_text(const char *s, size_t n);
int engine_need_song(const uint8_t *file, size_t n);

enum { WATCH_SITES = 40 };
typedef struct { char file[40], call[16]; int line, text; long calls, partly, fully; int box[4], screen[2]; } WatchSite;   /* screen: the program's screen (width(), height()) at that call; partly: some of the call's box is on the screen, fully: none; box: the first such call, screen coordinates; text: the call draws text */
typedef struct { WatchSite site[WATCH_SITES]; int n; long draws, outside, lost; } Watch;   /* outside: calls with a box off the screen. lost: outside calls past the WATCH_SITES limit. */
void watch_on(Watch *w);                                                 /* Empties w and watches the Lua programs started after this call. */
void watch_off(void);

typedef struct {
    const char *path; const char *src; size_t len; const char *profile;
    SimResult run, idle; int have_idle; int has_input; int input_frames;
    const char *log; char shots[16][400]; int nshots;
    char kind[120];
    char syntax_msg[300];                                    /* Compiler error when the engine repairs the text, else empty. */
    const char *mod_src[64]; size_t mod_len[64]; const char *mod_name[64]; int nmods;
    int interpreter;                                         /* Emulator or interpreter: a frame cost far over budget means "needs a faster execution path", not a broken game. */
    int min_engine;                                          /* 0 = not a program or no engine name. */
    char zone_msg[240];                                      /* The game does not start because the hint zone makes the screen smaller than its `-- screen:` line, else empty. */
    int max_words;                                           /* words: a string with more words is "long game text" (0 = 6) */
} Report;
void report_json(const Report *r, Buf *out);
int report_pass(const Report *r, Buf *why);
void report_issues(const Report *r, Buf *out, int counts[2]);            /* counts[0] = problems, counts[1] = warnings. */
void report_text(const Report *r, Buf *out);

int ragged_sprites(const char *src, size_t n, char *out, size_t cap);
typedef struct { int count; int line; char file[300], text[48]; } LongText;
void long_text(const char *src, size_t n, const char *file, int max_words, LongText *t);
int long_text_warning(const LongText *t, int max_words, char *out, size_t cap);
typedef struct { int count, shown, last_line; char last_file[300], list[260]; } LayoutLits;
void layout_literals(const char *src, size_t n, const char *file, LayoutLits *r);
int layout_warning(const LayoutLits *r, char *out, size_t cap);
/* take_log appends the engine's lines written since the last call */
int check_exec(const SimCfg *cfg, int has_input, Report *rep, Buf *log, void (*take_log)(Buf *log, void *ctx), void *lctx);   /* Fills rep. Returns 0, or -1 for an unknown profile. */
int check_game(const uint8_t *file, size_t len, const char *profile, void (*take_log)(Buf *log, void *ctx), void *lctx, Buf *out, int counts[2]);

/* All pointers point into `file` (kept by the caller) or into `body`. */
enum { PROG_MODS = 64 };
typedef struct {
    int kind; const uint8_t *bin; size_t bin_len;
    const char *src; size_t len;
    uint8_t *body;                                           /* The unpacked body of a Lua cart, owned by this struct. */
    int song_engine;
    const char *mod_src[PROG_MODS]; size_t mod_len[PROG_MODS]; char mod_name[PROG_MODS][TC_BLOB_NAME_MAX + 1]; int nmods;
    char kind_text[120], target[TC_CART_ID_MAX + 1];         /* target: the program a data cart needs ("" for the others) */
} Program;
int program_open(const uint8_t *file, size_t n, Program *p, char *err, size_t errn);   /* Returns 0, or -1 with the reason in err when the file is not a cart that can be checked. */
int program_blobs_text(Program *p, const uint8_t *body, size_t n, const char *what);   /* Returns 0 or a TC_CART_ error. */
void program_cfg(const Program *p, SimCfg *c);
void program_report(const Program *p, Report *r);                                      /* Call after check_exec. */
int program_interpreter(const Program *p);                                            /* Returns 1 when the program declares the extensions that the program opens. For a data cart, checks the program that runs the cart. */
int program_min_engine(const Program *p);                                               /* Returns 0 for a data cart. */
typedef struct { int mode, w, h, hints; } ScreenDecl;                    /* Declared screen. SCREEN_FIXED: `-- screen: WxH`, centered. SCREEN_MIN: `-- screen: min WxH`, device screen. hints: hint zone declared. */
enum { SCREEN_NONE, SCREEN_FIXED, SCREEN_MIN };
void program_screen(const Program *p, ScreenDecl *d);
void program_free(Program *p);
const uint8_t *builtin_instruments(size_t *len);
const uint8_t *builtin_target(const char *id, size_t *len);                            /* Returns the program cart that opens data carts for `id`, or NULL. */
const uint8_t *builtin_target_at(int i, const char **id, size_t *len);                // The i-th built-in program cart, NULL past the last one.
const char *docs_get(const char *name, size_t *len);
#endif
