/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "ctype.h"
#include "math.h"
#include "errno.h"
#include "unistd.h"
#include "sys/stat.h"
#include "sys/time.h"
#define exit tc_exit   /* tc_api.h declares the engine import exit(void). This file defines the C exit(int). */
#include "tc_api.h"
#undef exit

int errno;

extern unsigned char __heap_base;
typedef struct blk { size_t size; struct blk *next; } blk;   /* size includes the header. Low bit 1 means in use. */
static blk *freelist;
static unsigned char *brk_ptr, *brk_end;

static void *more(size_t n)
{
    if (!brk_ptr) { brk_ptr = (unsigned char *)(((uintptr_t)&__heap_base + 15) & ~(uintptr_t)15); brk_end = (unsigned char *)(__builtin_wasm_memory_size(0) * 65536); }
    while ((size_t)(brk_end - brk_ptr) < n) {
        size_t pages = (n - (size_t)(brk_end - brk_ptr) + 65535) / 65536;
        if (__builtin_wasm_memory_grow(0, pages) == (size_t)-1) return NULL;
        brk_end += pages * 65536;
    }
    void *p = brk_ptr; brk_ptr += n;
    return p;
}

void *malloc(size_t n)
{
    size_t need = (n + sizeof(blk) + 15) & ~(size_t)15;
    blk **pp = &freelist;
    for (blk *b = freelist; b; pp = &b->next, b = b->next) {
        if (b->size >= need) {
            if (b->size - need >= 64) {
                blk *t = (blk *)((unsigned char *)b + need);
                t->size = b->size - need; t->next = b->next; *pp = t; b->size = need;
            } else *pp = b->next;
            b->size |= 1;
            return b + 1;
        }
    }
    blk *b = more(need);
    if (!b) return NULL;
    b->size = need | 1;
    return b + 1;
}

void free(void *p)
{
    if (!p) return;
    blk *b = (blk *)p - 1;
    b->size &= ~(size_t)1;
    blk **pp = &freelist;
    while (*pp && *pp < b) pp = &(*pp)->next;
    b->next = *pp; *pp = b;
    if (b->next && (unsigned char *)b + b->size == (unsigned char *)b->next) { b->size += b->next->size; b->next = b->next->next; }
    if (pp != &freelist) {
        blk *prev = (blk *)((unsigned char *)pp - offsetof(blk, next));
        if ((unsigned char *)prev + prev->size == (unsigned char *)b) { prev->size += b->size; prev->next = b->next; }
    }
}

/* Zeroes free blocks and the unused top of the heap, because the hibernation snapshot skips zero pages. */
void libc_zero_free(void)
{
    for (blk *b = freelist; b; b = b->next) memset(b + 1, 0, b->size - sizeof(blk));
    if (brk_ptr) memset(brk_ptr, 0, (size_t)(brk_end - brk_ptr));
}

void *calloc(size_t n, size_t sz) { void *p = malloc(n * sz); if (p) memset(p, 0, n * sz); return p; }

void *realloc(void *p, size_t n)
{
    if (!p) return malloc(n);
    blk *b = (blk *)p - 1;
    size_t have = (b->size & ~(size_t)1) - sizeof(blk);
    if (have >= n) return p;
    size_t need = (n + sizeof(blk) + 15) & ~(size_t)15, cur = b->size & ~(size_t)1;
    need += need / 4 & ~(size_t)15;                    /* Allocate a quarter more: midifile.c grows a track one event at a time. */
    unsigned char *end = (unsigned char *)b + cur;
    for (blk **pp = &freelist; *pp; pp = &(*pp)->next)
        if ((unsigned char *)*pp == end) { cur += (*pp)->size; *pp = (*pp)->next; break; }
    if (cur >= need) { b->size = cur | 1; return p; }
    if ((unsigned char *)b + cur == brk_ptr && more(need - cur)) { b->size = need | 1; return p; }
    b->size = cur | 1;
    void *q = malloc(n);
    if (q) { memcpy(q, p, have); free(p); }
    return q;
}

/* The builtins compile to memory.copy and memory.fill: one instruction in the engine's loop budget and a fast copy in the host. */
void *memcpy(void *d, const void *s, size_t n) { __builtin_memcpy(d, s, n); return d; }
void *memmove(void *d, const void *s, size_t n) { __builtin_memmove(d, s, n); return d; }
void *memset(void *d, int c, size_t n) { __builtin_memset(d, c, n); return d; }
int memcmp(const void *x, const void *y, size_t n) { const unsigned char *a = x, *b = y; for (; n; n--, a++, b++) if (*a != *b) return *a - *b; return 0; }
void *memchr(const void *s, int c, size_t n) { const unsigned char *a = s; for (; n; n--, a++) if (*a == (unsigned char)c) return (void *)a; return NULL; }
size_t strlen(const char *s) { const char *p = s; while (*p) p++; return (size_t)(p - s); }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (unsigned char)*a - (unsigned char)*b; }
int strncmp(const char *a, const char *b, size_t n) { for (; n; n--, a++, b++) { if (*a != *b) return (unsigned char)*a - (unsigned char)*b; if (!*a) return 0; } return 0; }
int strcasecmp(const char *a, const char *b) { while (*a && toupper(*a) == toupper(*b)) a++, b++; return toupper((unsigned char)*a) - toupper((unsigned char)*b); }
int strncasecmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++) { int x = toupper((unsigned char)*a), y = toupper((unsigned char)*b); if (x != y) return x - y; if (!x) return 0; }
    return 0;
}
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) continue; return r; }
char *strncpy(char *d, const char *s, size_t n) { size_t i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strncat(char *d, const char *s, size_t n) { char *e = d + strlen(d); while (n-- && *s) *e++ = *s++; *e = 0; return d; }
char *strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; } }
char *strrchr(const char *s, int c) { const char *r = NULL; for (;; s++) { if (*s == (char)c) r = s; if (!*s) return (char *)r; } }
char *strstr(const char *h, const char *n) { size_t k = strlen(n); for (; *h; h++) if (!strncmp(h, n, k)) return (char *)h; return k ? NULL : (char *)h; }
char *strdup(const char *s) { size_t n = strlen(s) + 1; char *p = malloc(n); if (p) memcpy(p, s, n); return p; }
char *strerror(int e) { (void)e; return "error"; }

long strtol(const char *s, char **end, int base)
{
    while (isspace((unsigned char)*s)) s++;
    int neg = 0; if (*s == '-' || *s == '+') neg = *s++ == '-';
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { s += 2; base = 16; }
    else if (base == 0) base = s[0] == '0' ? 8 : 10;
    long v = 0;
    for (;; s++) {
        int c = (unsigned char)*s, d = isdigit(c) ? c - '0' : isalpha(c) ? toupper(c) - 'A' + 10 : 99;
        if (d >= base) break;
        v = v * base + d;
    }
    if (end) *end = (char *)s;
    return neg ? -v : v;
}
unsigned long strtoul(const char *s, char **end, int base) { return (unsigned long)strtol(s, end, base); }
int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
double atof(const char *s) { return (double)strtol(s, NULL, 10); }
int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }

static void swapb(unsigned char *a, unsigned char *b, size_t n) { while (n--) { unsigned char t = *a; *a++ = *b; *b++ = t; } }
void qsort(void *base, size_t n, size_t sz, int (*cmp)(const void *, const void *))
{
    unsigned char *b = base;   /* Insertion sort: Doom sorts small arrays only */
    for (size_t i = 1; i < n; i++)
        for (size_t j = i; j > 0 && cmp(b + (j - 1) * sz, b + j * sz) > 0; j--) swapb(b + (j - 1) * sz, b + j * sz, sz);
}

double fabs(double x) { return x < 0 ? -x : x; }
double floor(double x) { double i = (double)(long long)x; return i > x ? i - 1 : i; }
double sqrt(double x) { return __builtin_sqrt(x); }
static const double PI = 3.14159265358979323846, LN2 = 0.69314718055994530942;
double sin(double x)
{
    x -= 2 * PI * floor(x / (2 * PI) + 0.5);
    if (x > PI / 2) x = PI - x; else if (x < -PI / 2) x = -PI - x;
    double t = x, s = x;
    for (int i = 1; i < 12; i++) { t *= -x * x / ((2 * i) * (2 * i + 1)); s += t; }
    return s;
}
double cos(double x) { return sin(x + PI / 2); }
double tan(double x) { return sin(x) / cos(x); }
double atan(double x)
{
    double y = x / (1 + sqrt(1 + x * x)); y = y / (1 + sqrt(1 + y * y));
    double t = y, s = y;
    for (int i = 1; i < 20; i++) { t *= -y * y; s += t / (2 * i + 1); }
    return 4 * s;
}
double exp(double x)
{
    double k = floor(x / LN2 + 0.5), r = x - k * LN2, t = 1, s = 1;
    for (int i = 1; i < 20; i++) { t *= r / i; s += t; }
    long long e = (long long)k;
    while (e > 0) { s *= 2; e--; }
    while (e < 0) { s /= 2; e++; }
    return s;
}
double log(double x)
{
    if (x <= 0) return -1e308;
    int e = 0;
    while (x >= 2) { x /= 2; e++; }
    while (x < 1) { x *= 2; e--; }
    double z = (x - 1) / (x + 1), z2 = z * z, t = z, s = 0;
    for (int i = 0; i < 40; i++) { s += t / (2 * i + 1); t *= z2; }
    return 2 * s + e * LN2;
}
double log10(double x) { return log(x) / 2.30258509299404568402; }
double pow(double x, double y) { return x == 0 ? 0 : exp(y * log(x)); }

typedef struct { char *b; size_t n, len; } sink;
static void out(sink *s, char c) { if (s->len + 1 < s->n) s->b[s->len] = c; s->len++; }

int vsnprintf(char *buf, size_t n, const char *f, va_list ap)
{
    sink s = { buf, n, 0 };
    for (; *f; f++) {
        if (*f != '%') { out(&s, *f); continue; }
        f++;
        int left = 0, zero = 0, plus = 0, width = 0, prec = -1, lng = 0;
        for (;; f++) { if (*f == '-') left = 1; else if (*f == '0') zero = 1; else if (*f == '+') plus = 1; else if (*f == ' ') ; else break; }
        if (*f == '*') { width = va_arg(ap, int); f++; } else while (isdigit((unsigned char)*f)) width = width * 10 + (*f++ - '0');
        if (*f == '.') { f++; prec = 0; if (*f == '*') { prec = va_arg(ap, int); f++; } else while (isdigit((unsigned char)*f)) prec = prec * 10 + (*f++ - '0'); }
        while (*f == 'l' || *f == 'h' || *f == 'z') { if (*f == 'l') lng++; f++; }
        char tmp[32], *str = tmp; int len = 0, neg = 0;
        unsigned long long u = 0;
        switch (*f) {
        case 'd': case 'i': {
            long long v = lng >= 2 ? va_arg(ap, long long) : lng ? va_arg(ap, long) : va_arg(ap, int);
            neg = v < 0; u = neg ? 0ull - (unsigned long long)v : (unsigned long long)v; goto num10;
        }
        case 'u': u = lng >= 2 ? va_arg(ap, unsigned long long) : lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned); num10:
            do { tmp[31 - len++] = (char)('0' + u % 10); u /= 10; } while (u);
            str = tmp + 32 - len; break;
        case 'x': case 'X': case 'p': {
            u = *f == 'p' ? (uintptr_t)va_arg(ap, void *) : lng >= 2 ? va_arg(ap, unsigned long long) : lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
            const char *dg = *f == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            do { tmp[31 - len++] = dg[u & 15]; u >>= 4; } while (u);
            str = tmp + 32 - len; break;
        }
        case 'o': u = va_arg(ap, unsigned); do { tmp[31 - len++] = (char)('0' + (u & 7)); u >>= 3; } while (u); str = tmp + 32 - len; break;
        case 'c': tmp[0] = (char)va_arg(ap, int); len = 1; break;
        case 's': str = va_arg(ap, char *); if (!str) str = "(null)"; len = (int)strlen(str); if (prec >= 0 && len > prec) len = prec; break;
        case 'f': case 'g': case 'e': {
            double v = va_arg(ap, double); neg = v < 0; if (neg) v = -v;
            if (prec < 0) prec = 6;
            long long ip = (long long)v; double fr = v - (double)ip;
            char t2[24]; int k = 0;
            do { t2[k++] = (char)('0' + ip % 10); ip /= 10; } while (ip);
            while (k) tmp[len++] = t2[--k];
            if (prec) { tmp[len++] = '.'; for (int i = 0; i < prec && len < 31; i++) { fr *= 10; int dgt = (int)fr; tmp[len++] = (char)('0' + dgt); fr -= dgt; } }
            break;
        }
        case '%': tmp[0] = '%'; len = 1; break;
        default: tmp[0] = *f; len = 1; break;
        }
        if (prec > len && *f != 's' && *f != 'c' && *f != 'f' && *f != 'g' && *f != 'e' && str != tmp) {
            while (len < prec && len < 31) tmp[31 - len++] = '0';
            str = tmp + 32 - len;
        }
        int sign = neg || plus;
        int pad = width - len - sign;
        if (!left && !zero) while (pad-- > 0) out(&s, ' ');
        if (sign) out(&s, neg ? '-' : '+');
        if (!left && zero) while (pad-- > 0) out(&s, '0');
        for (int i = 0; i < len; i++) out(&s, str[i]);
        if (left) while (pad-- > 0) out(&s, ' ');
    }
    if (n) buf[s.len < n ? s.len : n - 1] = 0;
    return (int)s.len;
}
int snprintf(char *b, size_t n, const char *f, ...) { va_list ap; va_start(ap, f); int r = vsnprintf(b, n, f, ap); va_end(ap); return r; }
int sprintf(char *b, const char *f, ...) { va_list ap; va_start(ap, f); int r = vsnprintf(b, 4096, f, ap); va_end(ap); return r; }

/* printh takes at most 255 bytes per line. */
static char out_line[256];
static int line_n;
static void out_put(const char *s, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (s[i] != '\n' && line_n < 255) { out_line[line_n++] = s[i]; continue; }
        if (s[i] != '\n') continue;
        out_line[line_n] = 0;
        if (line_n) printh(out_line);
        line_n = 0;
    }
}
int vfprintf(FILE *f, const char *fmt, va_list ap) { (void)f; char b[512]; int r = vsnprintf(b, sizeof b, fmt, ap); out_put(b, strlen(b)); return r; }
int vprintf(const char *fmt, va_list ap) { return vfprintf(stdout, fmt, ap); }
int printf(const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vfprintf(stdout, fmt, ap); va_end(ap); return r; }
int fprintf(FILE *f, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vfprintf(f, fmt, ap); va_end(ap); return r; }
int putchar(int c) { char ch = (char)c; out_put(&ch, 1); return c; }
int puts(const char *s) { out_put(s, strlen(s)); out_put("\n", 1); return 0; }

int sscanf(const char *s, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    int n = 0;
    for (; *fmt; fmt++) {
        if (isspace((unsigned char)*fmt)) { while (isspace((unsigned char)*s)) s++; continue; }
        if (*fmt != '%') { if (*s != *fmt) break; s++; continue; }
        fmt++;
        int base = *fmt == 'x' ? 16 : *fmt == 'o' ? 8 : *fmt == 'i' ? 0 : 10;
        while (isspace((unsigned char)*s)) s++;
        char *e; long v = strtol(s, &e, base);
        if (e == s) break;
        *va_arg(ap, int *) = (int)v; n++; s = e;
    }
    va_end(ap);
    return n;
}

/* The OPL driver (Chocolate Doom's i_oplmusic.c, midifile.c) writes the song to memory as doom.mid and reads it back. Writing a .mid file replaces the song. */
struct tfile { int kind; long pos, len; };     /* kind 1: the data cart, 2: the console output, 3: the song, 4: a save */
static struct tfile f_out = { 2, 0, 0 }, f_wad, f_mid, f_save;
FILE *stdin = &f_out, *stdout = &f_out, *stderr = &f_out;
const char *doom_wad_cart = "";                /* "" = the data cart the program was started with */
long doom_wad_len = -1;
static unsigned char *mid_buf;
static long mid_cap;

int doom_save_get(int slot, unsigned char *dst, int cap);
int doom_save_put(int slot, const unsigned char *src, int n);
int doom_save_size(int slot);
enum { SAVE_MAX = 192 * 1024 };                /* Chocolate Doom's own limit is SAVEGAMESIZE (180 KB) */
static unsigned char *save_buf;
static long save_cap;
static int save_reading;
#ifdef DOOM_SAVE_TEST
uint32_t doom_save_hash;
long doom_save_len;
#endif
static void save_done(void) { free(save_buf); save_buf = NULL; save_cap = 0; }
static int save_slot(const char *path)
{
    const char *b = strrchr(path, '/'); b = b ? b + 1 : path;
    if (!strcasecmp(b, "temp.dsg")) return 99;
    if (!strncasecmp(b, "doomsav", 7) && b[7] >= '0' && b[7] <= '5' && !strcasecmp(b + 8, ".dsg")) return b[7] - '0';
    return -1;
}

static int ends_with(const char *path, const char *ext) { size_t n = strlen(path), k = strlen(ext); return n >= k && !strcasecmp(path + n - k, ext); }

FILE *fopen(const char *path, const char *mode)
{
    int slot = save_slot(path);
    if (slot >= 0) {
        f_save.kind = 4; f_save.pos = 0;
        if (mode[0] == 'w') { if (slot != 99) { errno = ENOENT; return NULL; } save_done(); f_save.len = 0; save_reading = 0; return &f_save; }
        if (slot == 99) { errno = ENOENT; return NULL; }
        int size = doom_save_size(slot);
        if (size < 0) { errno = ENOENT; return NULL; }
        free(save_buf); save_cap = size;
        if (!(save_buf = malloc((size_t)size))) { save_cap = 0; errno = ENOENT; return NULL; }
        f_save.len = doom_save_get(slot, save_buf, size);
        save_reading = 1;
        return &f_save;
    }
    if (ends_with(path, ".mid")) {
        f_mid.kind = 3; f_mid.pos = 0;
        if (mode[0] == 'w') f_mid.len = 0;
        else if (!mid_buf) { errno = ENOENT; return NULL; }
        return &f_mid;
    }
    if (mode[0] != 'r' || !ends_with(path, ".wad") || doom_wad_len < 0) { errno = ENOENT; return NULL; }
    f_wad.kind = 1; f_wad.pos = 0; f_wad.len = doom_wad_len;
    return &f_wad;
}
int fclose(FILE *f) { if (f->kind == 4 && save_reading) { save_reading = 0; save_done(); } return 0; }   /* A written save stays in the buffer until rename. */
size_t fread(void *p, size_t sz, size_t n, FILE *f)
{
    if (!sz) return 0;
    size_t want = sz * n, got = 0;
    if (f->kind == 3 || f->kind == 4) {
        unsigned char *src = f->kind == 3 ? mid_buf : save_buf;
        got = f->pos >= f->len ? 0 : (size_t)(f->len - f->pos) < want ? (size_t)(f->len - f->pos) : want;
        memcpy(p, src + f->pos, got);
        f->pos += (long)got;
        return got / sz;
    }
    if (f->kind != 1) return 0;
    while (got < want) {
        int r = data_read(doom_wad_cart, (int)(f->pos + got), (unsigned char *)p + got, (int)(want - got));
        if (r <= 0) break;
        got += (size_t)r;
    }
    f->pos += (long)got;
    return got / sz;
}
size_t fwrite(const void *p, size_t sz, size_t n, FILE *f)
{
    if (f->kind == 2) out_put(p, sz * n);
    if (f->kind == 4) {
        long end = f->pos + (long)(sz * n);
        if (end > SAVE_MAX) return 0;
        if (end > save_cap) {
            long cap = end + 16384;
            unsigned char *b = realloc(save_buf, (size_t)cap);
            if (!b) return 0;
            save_buf = b; save_cap = cap;
        }
        memcpy(save_buf + f->pos, p, sz * n);
        f->pos = end; if (end > f->len) f->len = end;
    }
    if (f->kind == 3) {
        long end = f->pos + (long)(sz * n);
        if (end > mid_cap) {
            long cap = end + 16384;
            unsigned char *b = realloc(mid_buf, (size_t)cap);
            if (!b) return 0;
            mid_buf = b; mid_cap = cap;
        }
        memcpy(mid_buf + f->pos, p, sz * n);
        f->pos = end; if (end > f->len) f->len = end;
    }
    return n;
}
int fseek(FILE *f, long off, int whence) { f->pos = whence == SEEK_SET ? off : whence == SEEK_CUR ? f->pos + off : f->len + off; return 0; }
long ftell(FILE *f) { return f->pos; }
int feof(FILE *f) { return f->pos >= f->len; }
int fflush(FILE *f) { (void)f; return 0; }
int fputc(int c, FILE *f) { (void)f; return putchar(c); }
int fputs(const char *s, FILE *f) { (void)f; out_put(s, strlen(s)); return 0; }
char *fgets(char *s, int n, FILE *f) { (void)s; (void)n; (void)f; return NULL; }
int fgetc(FILE *f) { unsigned char c; return fread(&c, 1, 1, f) == 1 ? c : EOF; }
int remove(const char *p) { return ends_with(p, ".mid") || save_slot(p) >= 0 ? 0 : -1; }   /* The song file is kept. rename replaces a save slot. */
int rename(const char *a, const char *b)
{
    int s = save_slot(b);
    if (save_slot(a) != 99 || s < 0 || s == 99 || !save_buf) return -1;
#ifdef DOOM_SAVE_TEST
    { extern uint32_t doom_save_hash; extern long doom_save_len; doom_save_hash = 2166136261u; doom_save_len = f_save.len;
      for (long i = 0; i < f_save.len; i++) doom_save_hash = (doom_save_hash ^ save_buf[i]) * 16777619u; }
#endif
    int r = doom_save_put(s, save_buf, (int)f_save.len);
    save_done();
    return r;
}
int stat(const char *p, struct stat *st) { (void)p; (void)st; return -1; }
int mkdir(const char *p, mode_t m) { (void)p; (void)m; return -1; }
int access(const char *p, int m) { (void)m; size_t n = strlen(p); return n >= 4 && !strcasecmp(p + n - 4, ".wad") && doom_wad_len >= 0 ? 0 : -1; }
int unlink(const char *p) { (void)p; return -1; }
char *getenv(const char *n) { (void)n; return NULL; }
int system(const char *c) { (void)c; return -1; }
int usleep(unsigned us) { (void)us; return 0; }
int gettimeofday(struct timeval *t, void *z) { (void)z; t->tv_sec = 0; t->tv_usec = 0; return 0; }

/* exit(0) is Quit: the program ends at the end of the frame. Any other code is I_Error: a trap, shown by the engine as an error. */
int doom_quit;
void exit(int code)
{
    if (code) { out_put("\n", 1); __builtin_trap(); }
    doom_quit = 1;
    tc_exit();
}
_Noreturn void abort(void) { __builtin_trap(); }
