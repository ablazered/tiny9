#include <stdlib.h>
#include <string.h>
#include "cli.h"

static const char *USAGE =
    "tiny9 " TINYK_VERSION " - run Tiny9 console Lua games headless (the real engine core, chip-speed model, 1-bit screen)\n\n"
    "  tiny9                                               interactive console (commands: load, run, press, screen, peek, poke, save, restore, report ... `help` inside)\n"
    "  tiny9 -c \"load game.lua; press right 30; screen; report\"   the same commands in one go; the page's ?debug=1 console speaks the same language\n"
    "  tiny9 check game.lua [--out DIR] [--board B]      standard input sweep (1600 frames), one-screen verdict, PNG shots, report.json\n"
    "                                                     [--words N]: warn on game text strings of more than N words (default 6)\n"
    "  tiny9 run|check|gif PROGRAM.t9 --data DATA.t9 [--data ...]   data carts of blobs (flag 32, `pack.py --type data --target PROGRAM_ID --blob-dir DIR`) in the store next to the program: data(name) finds them as on the device (at most 8; --sizes takes them too)\n"
    "  tiny9 check game.lua --sizes [LIST] [--out DIR]   the same sweep on a series of screens from the game's minimum (`-- screen: min WxH`, else 400x240) up to 640x480; LIST is comma-joined: min, WxH, boards\n"
    "                                                     (default: min,400x240,432x256,480x320,512x384,640x480,boards). Per size: drawing outside the screen (file:line), text cut by an edge, an edge band\n"
    "                                                     (a sixth of the screen) that stays flat where the smallest size drew, a worst frame that grows faster than the area; a screenshot each; DIR/sizes.json; exit 1 on any error\n"
    "  tiny9 run --shell c [GAME.t9] [--board B] [--keys TEXT] [--shots ..]   the C shell (the launcher of a board with a small Lua heap; the page runs it for such a board, or with ?shell=c) over the built-in carts and GAME\n"
    "  tiny9 run game.lua [--frames N] [--input FILE | --keys TEXT | --random SEED] [--board B] [--shots 60,300] [--out DIR]\n"
    "                                                     JSON report on stdout and DIR/report.json, DIR/f<N>.png screenshots (x2)\n"
    "  tiny9 gif game.lua --out a.gif [--frames N] [--input FILE | --keys TEXT | --random SEED] [--scale 2] [--every 1]\n"
    "  tiny9 pack game.lua [--out DIR] [--page URL] [--min-engine N] [--force]   .t9 cartridge, #cart= share link and base32768 text; its min_engine_version is what the engine names of the program need (`tiny9 check` prints it), --min-engine N can only raise it\n"
    "  tiny9 pack FILE [--for PROGRAM] [--target PROGRAM.t9]   a ROM, a tape or a snapshot as a data cart: PROGRAM is the one whose cart opens the file's extension (--for names it; --target adds a program cart to the table)\n"
    "  (pack also takes --cover FILE.png [--cover-size WxH] [--cover-method fs|bayer|thresh|outline]: the picture the launcher shows for the cart, 1 bit, at most 400x240, default 200x120)\n"
    "  (run, check and gif take such a file too: it runs inside its program, the built-in one or --target)\n"
    "  (check, run, gif and pack take --blob-dir DIR: every file of DIR is a data(\"name\") blob, e.g. the .sheet files of `tiny9 image`)\n"
    "  (check, run and gif also take a packed game instead of game.lua: a .t9 cartridge of any kind (Lua with blobs and parts, WASM, or a data cart such as a CHIP-8 ROM) or a .wasm module;\n"
    "   a data cart runs inside its program: the built-in CHIP-8 one, or --target FILE.t9; the report is the same for every kind)\n"
    "  tiny9 image IN.png|IN.jpg [options] -o NAME.sheet   a picture into a 1-bit sheet blob for sheet()/data() (`tiny9 image --help`)\n"
    "  tiny9 docs [NAME]                                   the documents an agent needs: ai (default), advanced, api (every function), graphics (3D, light, C), short (game design), critique, art, genres, demake,\n"
    "                                                     checklist, input (the input format), skill, c (the header tc_api.h of the games in C)\n"
    "  tiny9 examples [NAME|all] [--out DIR]               source code of finished games and examples: the list, or the files of one of them\n"
    "  (check, run, gif and pack also take a game in C: game.c is compiled first, which needs `pip install ziglang`; `// name:`, `// id:`, `// how:`, `// controls:` lines at its top)\n\n"
    "  tiny9 boards                                        the boards of the catalog (display, chip and how far its speed numbers are measured, memory limits)\n"
    "boards: --board ID (default esp32s3-ls027b7dh01-400x240, 400x240) or --board FILE[:ID], a board JSON (`python3 boards/tools/board_gen.py --variants boards/mine.json > mine.json`). --seed N changes the game's own rnd seed (default fixed).\n"
    "Exit code: 0 pass / ok, 1 the game has problems (check) or the file cannot be loaded (pack), 2 usage error.\n\n";

int load_game(const char *path, Buf *src) {
    if (is_c_file(path)) return c_cart(path, src);
    if (file_read(path, src)) { fprintf(stderr, "tiny9: cannot read %s\n", path); return -1; }
    return 0;
}
static int use_board(Opts *o);
int parse_opts(int argc, char **argv, Opts *o) {
    memset(o, 0, sizeof *o);
    o->profile = BOARD_DEFAULT; o->scale = 0; o->every = 1; o->args = argv; o->nargs = argc;
    for (int i = 0; i < argc; i++) {
        const char *a = argv[i];
        const char *v = i + 1 < argc ? argv[i + 1] : NULL;
#define OPT(name, field, conv) if (!strcmp(a, name)) { if (!v) { fprintf(stderr, "tiny9: %s needs a value\n", a); return -1; } o->field = conv; i++; continue; }
        OPT("--frames", frames, atoi(v)) OPT("--input", input_file, v) OPT("--keys", keys, v) OPT("--board", profile, v) OPT("--shots", shots, v)
        OPT("--out", out, v) OPT("--scale", scale, atoi(v)) OPT("--every", every, atoi(v)) OPT("--seed", seed, strtoull(v, NULL, 0))
        OPT("--shell", shell, v) OPT("--page", page, v) OPT("--id", id, v) OPT("--name", name, v) OPT("--blob-dir", blob_dir, v) OPT("--cover", cover, v) OPT("--cover-size", cover_size, v) OPT("--cover-method", cover_method, v) OPT("--min-engine", min_engine, atoi(v)) OPT("--words", max_words, atoi(v)) OPT("--target", target, v) OPT("--for", for_prog, v) OPT("--size-run", size_run, v)
        if (!strcmp(a, "--random")) { if (!v) { fprintf(stderr, "tiny9: --random needs a seed\n"); return -1; } o->has_random = 1; o->random_seed = (uint32_t)strtoul(v, NULL, 0); i++; continue; }
        if (!strcmp(a, "--sizes")) { o->sizes = 1; if (v && sizes_list_ok(v)) { o->size_list = v; i++; } continue; }
        if (!strcmp(a, "--data")) {
            if (!v) { fprintf(stderr, "tiny9: --data needs a data cart file\n"); return -1; }
            if (!o->data && !(o->data = calloc((size_t)argc, sizeof *o->data))) { fprintf(stderr, "tiny9: out of memory\n"); return -1; }
            o->data[o->ndata++] = v; i++; continue;
        }
        if (!strcmp(a, "--json")) { o->json = 1; continue; }
        if (!strcmp(a, "--force")) { o->force = 1; continue; }
        if (a[0] == '-' && a[1] == '-') { fprintf(stderr, "tiny9: unknown option %s (tiny9 --help)\n", a); return -1; }
        if (o->game) { fprintf(stderr, "tiny9: more than one game file (%s, %s)\n", o->game, a); return -1; }
        o->game = a;
    }
    return use_board(o);
}
static void print_line(const char *t, void *ctx) { (void)ctx; puts(t); }
static int use_board(Opts *o) {
    if (board_lookup(o->profile)) return 0;
    char path[512], err[160];
    snprintf(path, sizeof path, "%s", o->profile);
    char *colon = strrchr(path, ':');
    if (colon) *colon = 0;
    Buf b = {0};
    if (file_read(path, &b)) { fprintf(stderr, "tiny9: --board %s: not a board of the catalog (tiny9 boards) and not a readable file\n", o->profile); return -1; }
    const tc_board *bd = board_from_json((const char *)b.p, b.n, colon ? colon + 1 : NULL, err, sizeof err);
    buf_free(&b);
    if (!bd) { fprintf(stderr, "tiny9: --board %s: %s\n", path, err); return -1; }
    o->profile = bd->id;
    return 0;
}
int main(int argc, char **argv) {
    cli_self = argv[0];
    if (argc < 2) return cmd_console(NULL);
    if (!strcmp(argv[1], "-c")) { if (argc != 3) { fputs("tiny9: -c needs one argument: the commands\n", stderr); return 2; } return cmd_console(argv[2]); }
    if (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h") || !strcmp(argv[1], "help")) { fputs(USAGE, stdout); return 0; }
    if (!strcmp(argv[1], "--version") || !strcmp(argv[1], "version")) { puts("tiny9 " TINYK_VERSION); return 0; }
    const char *cmd = argv[1];
    if (!strcmp(cmd, "examples")) return cmd_examples(argc - 2, argv + 2);
    if (!strcmp(cmd, "docs")) return cmd_docs(argc > 2 ? argv[2] : "ai");
    if (!strcmp(cmd, "image")) return cmd_image(argc - 2, argv + 2);
    if (!strcmp(cmd, "boards")) { board_list(print_line, NULL); return 0; }
    Opts o;
    if (parse_opts(argc - 2, argv + 2, &o)) return 2;
    if (!o.game && !(o.shell && !strcmp(cmd, "run"))) { fprintf(stderr, "tiny9 %s: need a game.lua file\n", cmd); return 2; }
    if (o.sizes && strcmp(cmd, "check")) { fprintf(stderr, "tiny9: --sizes is an option of check\n"); return 2; }
    if (!strcmp(cmd, "run")) return cmd_run(&o, 0);
    if (!strcmp(cmd, "check")) return o.size_run ? cmd_size_child(&o) : o.sizes ? cmd_sizes(&o) : cmd_run(&o, 1);
    if (!strcmp(cmd, "gif")) return cmd_gif(&o);
    if (!strcmp(cmd, "pack")) return cmd_pack(&o);
    fprintf(stderr, "tiny9: unknown command '%s'\n\n%s", cmd, USAGE);
    return 2;
}
