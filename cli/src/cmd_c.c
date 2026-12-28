/* A game in C: game.c is compiled to a WASM program with the Zig compiler of the ziglang package and wrapped in a cart. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define GETPID _getpid
#define RMDIR _rmdir
#define QUIET " >NUL 2>&1"
#else
#include <unistd.h>
#define GETPID getpid
#define RMDIR rmdir
#define QUIET " >/dev/null 2>&1"
#endif
#include "cli.h"

const char *cli_self = "";
static void quote(Buf *b, const char *s) {
#ifdef _WIN32
    buf_fmt(b, "\"%s\"", s);
#else
    buf_put(b, "'", 1);
    for (; *s; s++) if (*s == '\'') buf_str(b, "'\\''"); else buf_put(b, s, 1);
    buf_put(b, "'", 1);
#endif
}
static int shell(const Buf *cmd) {
    fflush(NULL);
#ifdef _WIN32
    Buf w = {0}; buf_fmt(&w, "\"%s\"", (const char *)cmd->p);      /* cmd /c removes the outer quotes */
    int r = system((const char *)w.p); buf_free(&w); return r;
#else
    return system((const char *)cmd->p);
#endif
}
static const char *base_of(const char *path) {
    const char *b = path;
    for (const char *c = path; *c; c++) if (*c == '/' || *c == '\\') b = c + 1;
    return b;
}
/* The command of the compiler: TINY9_CC, the Python next to this program (a virtual environment), a Python on the PATH, zig on the PATH. */
static int find_cc(Buf *cc) {
    const char *own = getenv("TINY9_CC"), *base = base_of(cli_self);
    if (own && *own) { buf_str(cc, own); return 0; }
    static const char *const python[] = {"python3", "python", "py", "zig"};
    for (int i = base == cli_self ? 1 : 0; i < 5; i++) {
        Buf c = {0}, probe = {0};
        if (i == 0) { Buf p = {0}; buf_put(&p, cli_self, (size_t)(base - cli_self)); buf_str(&p, "python"); quote(&c, (const char *)p.p); buf_free(&p); }
        else buf_str(&c, python[i - 1]);
        if (i < 4) buf_str(&c, " -m ziglang");
        buf_put(&probe, c.p, c.n); buf_str(&probe, " version" QUIET);
        int ok = shell(&probe) == 0;
        if (ok) { buf_put(cc, c.p, c.n); buf_str(cc, " cc"); }
        buf_free(&c); buf_free(&probe);
        if (ok) return 0;
    }
    return -1;
}
/* The `// name: ...` comment lines at the top as the `-- name: ...` lines of a Lua game. The file name is the id and the name when they are missing. */
static void header_lines(const Buf *src, const char *path, Buf *meta) {
    const char *p = (const char *)src->p, *end = p + src->n;
    while (p < end) {
        const char *e = memchr(p, '\n', (size_t)(end - p)); if (!e) e = end;
        const char *q = p; while (q < e && isspace((unsigned char)*q)) q++;
        if (q < e) {
            if (e - q < 2 || q[0] != '/' || q[1] != '/') break;
            buf_str(meta, "--"); buf_put(meta, q + 2, (size_t)(e - q - 2)); buf_put(meta, "\n", 1);
        }
        p = e + 1;
    }
    const char *b = base_of(path), *dot = strrchr(b, '.');
    buf_fmt(meta, "-- id: %.*s\n-- name: %.*s\n", (int)(dot - b), b, (int)(dot - b), b);
}
int is_c_file(const char *path) { size_t n = strlen(path); return n > 2 && !strcmp(path + n - 2, ".c"); }

int c_compile(const char *path, Buf *wasm, Buf *meta) {
    Buf src = {0}, cc = {0}, cmd = {0};
    if (file_read(path, &src)) { fprintf(stderr, "tiny9: cannot read %s\n", path); return -1; }
    header_lines(&src, path, meta);
    buf_free(&src);
    if (find_cc(&cc)) { fprintf(stderr, "tiny9: a game in C needs the compiler: pip install ziglang\n"); return -1; }
    const char *tmp = getenv("TMPDIR"); if (!tmp) tmp = getenv("TEMP"); if (!tmp) tmp = "/tmp";
    char dir[400], h[440], o[440]; size_t n = 0;
    snprintf(dir, sizeof dir, "%s/tiny9-c-%d", tmp, (int)GETPID()); snprintf(h, sizeof h, "%s/tc_api.h", dir); snprintf(o, sizeof o, "%s/game.wasm", dir);
    const char *api = docs_get("c", &n);
    if (make_dir(dir) || !api || file_write(h, api, n)) { fprintf(stderr, "tiny9: cannot write %s\n", h); return -1; }
    buf_put(&cmd, cc.p, cc.n);
    buf_str(&cmd, " -std=gnu11 -O2 -fno-builtin -Wall -Wextra --target=wasm32-freestanding -nostdlib -mbulk-memory -Wl,--no-entry -Wl,--gc-sections -Wl,--strip-all -Wl,-z,stack-size=16384 -I");
    quote(&cmd, dir); buf_str(&cmd, " "); quote(&cmd, path); buf_str(&cmd, " -o "); quote(&cmd, o);
    int bad = shell(&cmd) != 0;
    if (!bad) bad = file_read(o, wasm) != 0;
    if (bad) fprintf(stderr, "tiny9: %s does not compile\n", path);
    remove(h); remove(o); RMDIR(dir);
    buf_free(&cc); buf_free(&cmd);
    return bad ? -1 : 0;
}
int c_cart(const char *path, Buf *cart) {
    Buf wasm = {0}, meta = {0};
    char id[64], name[160], err[200] = "";
    int bad = c_compile(path, &wasm, &meta);
    if (!bad) {
        src_identity((char *)meta.p, meta.n, id, sizeof id, name, sizeof name);
        bad = cart_build_wasm(&wasm, &meta, id, name, NULL, 0, cart, err, sizeof err);
        if (bad) fprintf(stderr, "tiny9: %s: %s\n", path, err);
    }
    buf_free(&wasm); buf_free(&meta);
    return bad ? -1 : 0;
}
