/* Console command interpreter, shared by the CLI and the web page's wasm build. A script must produce the same text in both. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "console.h"
#include "tc.h"
#include "board_json.h"

static const char *HELP =
    "Commands (separate with ';' or newlines; '#' starts a comment). Buttons: left right up down a b x y start select, joined with +.\n"
    "  load <file|url>      load a game (.lua, or a .t9 Lua cartridge); starts at frame 0\n"
    "  run [frames]         run frames (default 1) with no buttons held;  wait <frames> is the same\n"
    "  press <buttons> <frames>   hold the buttons for that many frames (default 1)\n"
    "  screen [full] [x y w h]    the 1-bit screen as text: 1 char = 4x4 px (blank..@ by ink); full: 1 char = 1 px (# ink, . paper)\n"
    "  shot [file]          PNG of the screen (2x, black ink on white); on the web page it is shown and offered for download\n"
    "  peek <lua expr>      value of an expression in the game, e.g. peek player.x   (no ';' inside)\n"
    "  poke <name> <value>  assign in the game, e.g. poke lives 9   (kept in the replay history)\n"
    "  save <name>  restore <name>   exact state of this moment, rebuilt by replaying the inputs from frame 0\n"
    "  report               verdict, problems, warnings, chip cost (estimate model), sounds\n"
    "  log                  the engine's own log lines (notes about repaired text, unknown functions, errors)\n"
    "  record on|off [name] record the commands run in between; replay [name|file] resets and runs them again\n"
    "  pack                 cartridge, #cart= share link and base32768 text of the loaded game\n"
    "  board <id>           run on another board of the catalog (`tiny9 boards`; default esp32s3-ls027b7dh01-400x240, 400x240); reloads\n"
    "  reset                restart the game at frame 0;  help  this text\n";

void con_init(const ConHost *h) {
    memset(&con, 0, sizeof con);
    con.host = *h;
    snprintf(con.profile, sizeof con.profile, "%s", BOARD_DEFAULT);
}
int con_frame(void) { return con_owned() ? (int)tc_frame() : -1; }
const char *con_name(void) { return con.name; }
int con_live(uint32_t dt_ms, uint32_t mask) { return play_live(dt_ms, mask); }

static void build_report(Report *rep, Buf *log, Buf *why, int *pass) {
    sim_finish(&con.r);
    memset(rep, 0, sizeof *rep);
    log_pull();
    buf_put(log, con.log.p ? con.log.p : (const uint8_t *)"", con.log.n);
    rep->path = con.name; rep->src = (char *)con.src.p; rep->len = con.src.n; rep->profile = con.profile; rep->run = con.r; rep->log = (char *)log->p;
    if (strstr(rep->log, "repaired:")) syntax_error(rep->src, rep->len, rep->syntax_msg, sizeof rep->syntax_msg);
    *pass = report_pass(rep, why);
}
void con_verdict(Buf *out) {
    if (!con.loaded) { buf_str(out, "NO GAME: nothing is loaded"); return; }
    Report rep; Buf log = {0}, why = {0}; int pass;
    build_report(&rep, &log, &why, &pass);
    if (pass) {
        const SimResult *s = &con.r;
        buf_fmt(out, "PASS frame %d, no problems, chip worst %.2f ms of %.1f ms, %u frames over budget", (int)tc_frame(), s->us_max / 1000.0, s->budget_us / 1000.0, s->over_budget);
    } else {
        int more = 0; for (const char *p = (char *)why.p; p && *p; p++) more += *p == '\n';
        size_t k = strcspn((char *)why.p, "\n");
        buf_fmt(out, "FAIL frame %d: %.*s%s", (int)tc_frame(), (int)k, (char *)why.p, more > 1 ? " (+ more problems)" : "");
    }
    buf_free(&log); buf_free(&why);
}
static int cmd_report(Buf *out) {
    if (!con.loaded) { buf_str(out, "error: no game is loaded\n"); return 1; }
    Report rep; Buf log = {0}, why = {0}, text = {0}; int pass;
    build_report(&rep, &log, &why, &pass);
    buf_str(out, "verdict: "); con_verdict(out); buf_str(out, "\n");
    report_text(&rep, &text);
    const char *body = strstr((char *)text.p, "RESULT:");
    body = body ? strchr(body, '\n') : NULL;
    buf_str(out, body ? body + 1 : "");
    buf_free(&log); buf_free(&why); buf_free(&text);
    return 0;
}
static int cmd_log(Buf *out) {
    log_pull();
    const char *p = (char *)con.log.p; int lines = 0;
    for (const char *c = p; c && *c; c++) lines += *c == '\n';
    for (; lines > 40 && p; lines--) p = strchr(p, '\n') + 1;
    buf_str(out, p && *p ? p : "(the engine log is empty)\n");
    return 0;
}

static int to_int(const char *s, int dflt, int *ok) {
    char *e; *ok = 1;
    if (!*s) return dflt;
    long v = strtol(s, &e, 10);
    if (*e || v < 0) *ok = 0;
    return (int)v;
}
static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    for (char *e = s + strlen(s); e > s && isspace((unsigned char)e[-1]); ) *--e = 0;
    return s;
}
static int exec_script(const char *script, Buf *out, int depth);
static Rec *find_rec(const char *name) { for (int i = 0; i < con.nrecs; i++) if (!strcmp(con.recs[i].name, name)) return &con.recs[i]; return NULL; }
static int cmd_record(const char *arg, Buf *out) {
    char word[8] = "", name[24] = "last";
    sscanf(arg, "%7s %23s", word, name);
    if (!strcmp(word, "on")) { con.recording = 1; con.rec_text.n = 0; con.rec_n = 0; buf_put(&con.rec_text, "", 0); buf_str(out, "recording\n"); return 0; }
    if (strcmp(word, "off")) { buf_str(out, "error: record on | record off [name]\n"); return 1; }
    if (!con.recording) { buf_str(out, "error: not recording (record on)\n"); return 1; }
    con.recording = 0;
    Rec *r = find_rec(name);
    if (!r && con.nrecs == MAX_RECS) { buf_fmt(out, "error: at most %d recordings\n", MAX_RECS); return 1; }
    if (!r) { r = &con.recs[con.nrecs++]; snprintf(r->name, sizeof r->name, "%s", name); } else free(r->text);
    r->text = strdup((char *)con.rec_text.p);
    buf_fmt(out, "recorded %d commands as '%s': %s\n", con.rec_n, name, r->text);
    return 0;
}
static int cmd_replay(const char *arg, Buf *out, int depth) {
    Rec *r = find_rec(*arg ? arg : "last");
    Buf file = {0};
    const char *text = r ? r->text : NULL;
    if (!text && *arg && con.host.read_src && !con.host.read_src(arg, &file)) text = (char *)file.p;
    if (!text) { buf_fmt(out, "error: no recording or script named '%s'\n", *arg ? arg : "last"); return 1; }
    if (!con.loaded || con.r.load_failed) { buf_str(out, "error: no game is loaded\n"); buf_free(&file); return 1; }
    if (depth > 2) { buf_str(out, "error: replay nested too deep\n"); buf_free(&file); return 1; }
    int bad = play_load(NULL, out);
    if (!bad) bad = exec_script(text, out, depth + 1);
    buf_free(&file);
    return bad;
}

static int exec_one(char *cmd, Buf *out, int depth) {
    char *arg = cmd;
    while (*arg && !isspace((unsigned char)*arg)) arg++;
    if (*arg) *arg++ = 0;
    arg = trim(arg);
    int ok = 1, n, bad = 0;
    if (!strcmp(cmd, "load")) bad = play_open(arg, out);
    else if (!strcmp(cmd, "run") || !strcmp(cmd, "wait")) { n = to_int(arg, !strcmp(cmd, "run") ? 1 : -1, &ok); bad = !ok || n < 0 ? (buf_fmt(out, "error: %s needs a number of frames\n", cmd), 1) : play_run(n, 0, out); }
    else if (!strcmp(cmd, "press")) {
        char *sp = strrchr(arg, ' '), err[120] = ""; uint32_t m = 0;
        n = sp ? to_int(sp + 1, 1, &ok) : 1;
        if (sp && !ok) { n = 1; sp = NULL; }
        if (sp) *sp = 0;
        if (!*arg || input_buttons(arg, &m, err, sizeof err)) { buf_fmt(out, "error: press <buttons> <frames>%s%s\n", err[0] ? ": " : "", err); bad = 1; }
        else bad = play_run(n, m, out);
    }
    else if (!strcmp(cmd, "screen")) bad = con_screen(arg, out);
    else if (!strcmp(cmd, "shot")) bad = con_shot(arg, out);
    else if (!strcmp(cmd, "peek")) bad = *arg ? con_peek(arg, out) : (buf_str(out, "error: peek <lua expression>\n"), 1);
    else if (!strcmp(cmd, "poke")) {
        char *v = arg; while (*v && !isspace((unsigned char)*v)) v++;
        if (*v) *v++ = 0;
        v = trim(v);
        bad = *arg && *v ? play_poke(arg, v, out) : (buf_str(out, "error: poke <global> <value>\n"), 1);
    }
    else if (!strcmp(cmd, "save")) bad = play_save(arg, out);
    else if (!strcmp(cmd, "restore")) bad = play_restore(arg, out);
    else if (!strcmp(cmd, "report")) bad = cmd_report(out);
    else if (!strcmp(cmd, "log")) bad = cmd_log(out);
    else if (!strcmp(cmd, "record")) bad = cmd_record(arg, out);
    else if (!strcmp(cmd, "replay")) bad = cmd_replay(arg, out, depth);
    else if (!strcmp(cmd, "pack")) bad = con_pack(out);
    else if (!strcmp(cmd, "reset")) {
        bad = !con.loaded ? (buf_str(out, "error: no game is loaded\n"), 1) : play_load(NULL, out);
        if (!bad) buf_fmt(out, "reset: %s at frame 0\n", con.name);
    }
    else if (!strcmp(cmd, "board")) {
        if (!board_lookup(arg)) { buf_fmt(out, "error: unknown board '%s' (tiny9 boards lists them)\n", arg); bad = 1; }
        else { snprintf(con.profile, sizeof con.profile, "%s", arg); bad = con.loaded ? play_load(NULL, out) : 0; if (!bad) buf_fmt(out, "board %s%s\n", arg, con.loaded ? ", game restarted" : ""); }
    }
    else if (!strcmp(cmd, "help")) buf_str(out, HELP);
    else { buf_fmt(out, "error: unknown command '%s' (help)\n", cmd); bad = 1; }
    return bad;
}

static int exec_script(const char *script, Buf *out, int depth) {
    char *copy = strdup(script), *p = copy, *cmds[512]; int n = 0;
    while (*p && n < 512) {
        size_t k = strcspn(p, ";\n");
        char sep = p[k]; p[k] = 0;
        char *c = trim(p);
        if (*c && *c != '#') cmds[n++] = c;
        p += k + (sep ? 1 : 0);
    }
    int bad = 0;
    for (int i = 0; i < n && !bad; i++) {
        int rec = con.recording && strncmp(cmds[i], "record", 6) && strncmp(cmds[i], "replay", 6) && strncmp(cmds[i], "help", 4);
        char text[400]; snprintf(text, sizeof text, "%s", cmds[i]);
        if (n > 1) buf_fmt(out, "> %s\n", cmds[i]);
        bad = exec_one(cmds[i], out, depth);
        if (rec && !bad && depth == 0) { if (con.rec_n++) buf_str(&con.rec_text, "; "); buf_str(&con.rec_text, text); }
    }
    free(copy);
    return bad;
}
int con_exec(const char *script, Buf *out) { return exec_script(script, out, 0); }
