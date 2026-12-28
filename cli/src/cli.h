#ifndef CLI_H
#define CLI_H
#include "tinyk.h"
#include "expand.h"
typedef struct {
    const char *game, *input_file, *keys, *profile, *out; const char *shots;
    const char *for_prog;                                    /* for: the target program of the data cart made from a user's file. Default: the program whose `opens` record names the file extension. */
    const char *target;                                      /* --target: the program cart that opens a data cart (else the built-in one) */
    const char **data; int ndata;
    int frames, scale, every, has_random, json, force, sizes; const char *size_list; uint32_t random_seed;   uint64_t seed; const char *size_run; char **args; int nargs;   /* size_run: WxH[:BOARD] of the single-size run that `check --sizes` starts in a separate process. */ const char *shell, *page, *id, *name, *blob_dir, *cover, *cover_size, *cover_method; int max_words, min_engine;
} Opts;
int parse_opts(int argc, char **argv, Opts *o);
typedef struct { Buf file, blobs, target, *data; int ndata; Program prog; } Loaded;
int loaded_shell(const Opts *o, Loaded *l);             /* Loads the C shell for `run --shell c`, with the game file (if any) in its store. Returns 0, or 2 with a message on stderr. */
int loaded_open(const Opts *o, Loaded *l);              /* Returns 0, or 2 with a message on stderr. */
void loaded_free(Loaded *l);
int load_game(const char *path, Buf *src);
int build_input(const Opts *o, uint32_t *masks, int frames, int check, int *has, KbdScript *kbd);   /* kbd receives the records that answer the system keyboard. A check with no script answers the keyboard automatically (SimCfg.kbd_auto). */
int file_as_cart(const Opts *o, const Buf *file, Buf *cart, char *name, size_t namen, char *err, size_t errn);   /* Makes a data cart from a user's file (not .lua). Returns 1 on success, 0 for an unsupported file type, -1 on refusal (message in err). */
int sizes_list_ok(const char *list);
int cmd_sizes(const Opts *o);
int cmd_size_child(const Opts *o);
int cmd_run(const Opts *o, int check);
int cmd_gif(const Opts *o);
int cmd_pack(const Opts *o);
int cover_from_opts(const Opts *o, Buf *rec, char *err, size_t errn);   /* Makes the cover record (TLV 0x0C) from --cover FILE. Returns 1 on success, 0 without --cover, -1 on failure (message in err). */
int cmd_docs(const char *name);
typedef struct { const char *group, *path; const unsigned char *z; size_t zlen, len; } Example;
extern const Example examples_all[];                    /* Ends with a NULL group. */
int cmd_examples(int argc, char **argv);
extern const char *cli_self;                            /* argv[0] */
int is_c_file(const char *path);
int c_compile(const char *path, Buf *wasm, Buf *meta);  /* meta: the header comment lines of the file in the Lua form. Returns 0, or -1 with a message on stderr. */
int c_cart(const char *path, Buf *cart);                /* The same, packed as a cart. */
int cmd_image(int argc, char **argv);
int cmd_console(const char *script);                    /* A NULL script means that commands are read from stdin. */
#endif
