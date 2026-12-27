#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0777)
#endif
#include "tinyk.h"

static void grow(Buf *b, size_t add) {
    if (b->n + add + 1 <= b->cap) return;
    size_t c = b->cap ? b->cap : 256;
    while (c < b->n + add + 1) c *= 2;
    b->p = realloc(b->p, c);
    if (!b->p) { fputs("tiny9: out of memory\n", stderr); exit(3); }
    b->cap = c;
}
void buf_put(Buf *b, const void *d, size_t n) { grow(b, n); if (n) memcpy(b->p + b->n, d, n); b->n += n; b->p[b->n] = 0; }
void buf_str(Buf *b, const char *s) { buf_put(b, s, strlen(s)); }
void buf_fmt(Buf *b, const char *fmt, ...) {
    char t[1024];
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(t, sizeof t, fmt, ap);
    va_end(ap);
    if (n < (int)sizeof t) { buf_put(b, t, (size_t)n); return; }
    char *big = malloc((size_t)n + 1);
    va_start(ap, fmt); vsnprintf(big, (size_t)n + 1, fmt, ap); va_end(ap);
    buf_put(b, big, (size_t)n); free(big);
}
void buf_free(Buf *b) { free(b->p); memset(b, 0, sizeof *b); }

int file_read(const char *path, Buf *out) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    uint8_t t[8192]; size_t n;
    buf_put(out, "", 0);
    while ((n = fread(t, 1, sizeof t, f)) > 0) buf_put(out, t, n);
    fclose(f);
    return 0;
}
int file_write(const char *path, const void *d, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    int ok = fwrite(d, 1, n, f) == n;
    return (fclose(f) == 0 && ok) ? 0 : -1;
}
void json_str(Buf *b, const char *s, size_t n) {
    buf_put(b, "\"", 1);
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') { char e[2] = {'\\', (char)c}; buf_put(b, e, 2); }
        else if (c == '\n') buf_str(b, "\\n");
        else if (c == '\t') buf_str(b, "\\t");
        else if (c == '\r') buf_str(b, "\\r");
        else if (c < 0x20) buf_fmt(b, "\\u%04x", c);
        else buf_put(b, &c, 1);
    }
    buf_put(b, "\"", 1);
}
int make_dir(const char *path) {
    struct stat st;
    if (stat(path, &st) == 0) return (st.st_mode & S_IFDIR) ? 0 : -1;
    MKDIR(path);
    return stat(path, &st) == 0 ? 0 : -1;
}
