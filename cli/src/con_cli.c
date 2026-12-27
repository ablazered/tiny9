#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <process.h>
#define ISATTY _isatty
#define GETPID _getpid
#else
#include <unistd.h>
#define ISATTY isatty
#define GETPID getpid
#endif
#include "cli.h"
#include "console.h"

static char log_path[400];
static long log_off;

static int read_src(const char *name, Buf *out) {
    if (strncmp(name, "http://", 7) && strncmp(name, "https://", 8)) return file_read(name, out);
    for (const char *c = name; *c; c++) if (!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~:/?#[]@!$&'()*+,=%", *c)) return -1;   /* The address is passed to a shell. */
    char cmd[1200]; snprintf(cmd, sizeof cmd, "curl -fsSL --max-time 30 \"%s\"", name);
    FILE *p = popen(cmd, "r");
    if (!p) return -1;
    uint8_t t[8192]; size_t n;
    buf_put(out, "", 0);
    while ((n = fread(t, 1, sizeof t, p)) > 0) buf_put(out, t, n);
    return pclose(p) == 0 && out->n ? 0 : -1;
}
static int write_out(const char *name, const void *d, size_t n, const char *kind) { (void)kind; return file_write(name, d, n); }
static void log_take(Buf *out) {
    fflush(stdout);
    FILE *f = fopen(log_path, "rb");
    if (!f) return;
    fseek(f, log_off, SEEK_SET);
    uint8_t t[4096]; size_t n;
    while ((n = fread(t, 1, sizeof t, f)) > 0) { buf_put(out, t, n); log_off += (long)n; }
    fclose(f);
}
static const char *page_url(void) { const char *p = getenv("TINY9_PAGE"); return p ? p : ""; }
static void drop_log(void) { remove(log_path); }

static int run_text(const char *script) {
    Buf out = {0};
    int bad = con_exec(script, &out);
    fputs((char *)out.p ? (char *)out.p : "", sim_stdout());
    fflush(sim_stdout());
    buf_free(&out);
    return bad;
}
int cmd_console(const char *script) {
    const char *tmp = getenv("TMPDIR"); if (!tmp) tmp = getenv("TEMP"); if (!tmp) tmp = "/tmp";
    snprintf(log_path, sizeof log_path, "%s/tiny9-console-%d.log", tmp, (int)GETPID());
    sim_capture_log(log_path);
    atexit(drop_log);
    ConHost h = {read_src, write_out, log_take, page_url};
    con_init(&h);
    if (script) return run_text(script);
    int tty = ISATTY(0), rc = 0;
    char line[4096];
    if (tty) fputs("Tiny9 console: type help, exit to leave\n", sim_stdout());
    for (;;) {
        if (tty) { fputs("tiny9> ", sim_stdout()); fflush(sim_stdout()); }
        if (!fgets(line, sizeof line, stdin)) break;
        line[strcspn(line, "\r\n")] = 0;
        if (!strcmp(line, "exit") || !strcmp(line, "quit")) break;
        if (run_text(line)) rc = 1;
    }
    return tty ? 0 : rc;
}
