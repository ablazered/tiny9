/* Usage: TARGET FILE... replays, TARGET --fuzz CORPUS OUT SECONDS MAXLEN fuzzes, TARGET --min FILE RESULT shrinks. Build: tests/fuzz/build.sh */
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "fuzz.h"

#if defined(__SANITIZE_ADDRESS__)
#define ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define ASAN 1
#endif
#endif

enum { MAP = 1 << 16, INPUT_MAX = 4 << 20, CMPS = 256, EXEC_LIMIT_S = 10, EXIT_TIMEOUT = 78 };

#ifdef ASAN
void *fuzz_alloc(size_t n, size_t align) { (void)align; return calloc(1, n); }
void fuzz_free(void *p) { free(p); }
#else
typedef struct { size_t map, before; } block;
static uint8_t *no_bytes;
void *fuzz_alloc(size_t n, size_t align) {
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    if (!n) {
        if (!no_bytes) no_bytes = (uint8_t *)mmap(NULL, 2 * page, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) + page;
        return no_bytes;
    }
    size_t room = (n + align - 1) / align * align;
    size_t body = (sizeof(block) + 64 + room + page - 1) / page * page;
    uint8_t *m = mmap(NULL, body + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED || mprotect(m + body, page, PROT_NONE)) return NULL;
    block b = { body + page, body - room };
    memcpy(m, &b, sizeof b);
    memset(m + sizeof b, 0xA5, b.before - sizeof b);
    return m + b.before;
}
void fuzz_free(void *p) {
    if (!p || p == no_bytes) return;
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    uint8_t *m = (uint8_t *)((uintptr_t)p & ~(page - 1));
    block b;
    for (;; m -= page) {                                      /* The block header is on the first page of the mapping. Search backward for the page with header values that point to p. */
        memcpy(&b, m, sizeof b);
        if (m + b.before == (uint8_t *)p && b.map > b.before && b.map % page == 0) break;
    }
    for (size_t i = sizeof b; i < b.before; i++) FUZZ_CHECK(m[i] == 0xA5);
    munmap(m, b.map);
}
#endif
uint8_t *fuzz_copy(const uint8_t *p, size_t n) {
    uint8_t *q = fuzz_alloc(n, 1);
    if (n) memcpy(q, p, n);
    return q;
}
void fuzz_fail(const char *file, int line, const char *what) {
    fprintf(stderr, "FUZZ_CHECK %s:%d: %s\n", file, line, what);
    fflush(stderr);
    abort();
}

static uint8_t map[MAP], virgin[MAP];
static uintptr_t prev_pc;
static struct { uint64_t a, b; uint8_t size; } cmps[CMPS];
static unsigned ncmp;
void __sanitizer_cov_trace_pc(void);
void __sanitizer_cov_trace_pc(void) {
    uintptr_t pc = (uintptr_t)__builtin_return_address(0);
    uint8_t *c = &map[(pc ^ prev_pc) * 0x9E3779B97F4A7C15ull >> 48];
    if (*c < 255) ++*c;
    prev_pc = pc >> 1;
}
static void cmp(uint64_t a, uint64_t b, uint8_t size) {
    if (a == b) return;
    unsigned i = ncmp++ % CMPS;
    cmps[i].a = a; cmps[i].b = b; cmps[i].size = size;
}
#define CMP(n, t) void __sanitizer_cov_trace_cmp##n(t a, t b); void __sanitizer_cov_trace_cmp##n(t a, t b) { cmp(a, b, n); } \
    void __sanitizer_cov_trace_const_cmp##n(t a, t b); void __sanitizer_cov_trace_const_cmp##n(t a, t b) { cmp(b, a, n); }
CMP(1, uint8_t) CMP(2, uint16_t) CMP(4, uint32_t) CMP(8, uint64_t)
void __sanitizer_cov_trace_cmpf(float a, float b); void __sanitizer_cov_trace_cmpf(float a, float b) { (void)a; (void)b; }
void __sanitizer_cov_trace_cmpd(double a, double b); void __sanitizer_cov_trace_cmpd(double a, double b) { (void)a; (void)b; }
void __sanitizer_cov_trace_switch(uint64_t v, void *table);
void __sanitizer_cov_trace_switch(uint64_t v, void *table) { const uint64_t *cases = table; if (cases[0]) cmp(v, cases[2 + (v ^ ncmp) % cases[0]], (uint8_t)(cases[1] / 8)); }

static int bucket(int n) { return n < 4 ? 1 << n >> 1 : n < 8 ? 8 : n < 16 ? 16 : n < 32 ? 32 : n < 128 ? 64 : 128; }
static int new_coverage(void) {
    int r = 0;
    for (int i = 0; i < MAP; i++) if (map[i]) { uint8_t b = (uint8_t)bucket(map[i]); if (b & ~virgin[i]) { virgin[i] |= b; r = 1; } }
    return r;
}
static int edges(void) { int n = 0; for (int i = 0; i < MAP; i++) n += virgin[i] != 0; return n; }

typedef struct { uint64_t execs, slowest_us; uint32_t len; int loading, corpus, edges; char file[300]; uint8_t data[INPUT_MAX]; } shared;
static shared *sh;

static void on_alarm(int sig) {
    (void)sig;
    static const char m[] = "FUZZ_TIMEOUT: one input ran longer than the limit\n";
    if (write(2, m, sizeof m - 1) < 0) _exit(EXIT_TIMEOUT);
#ifdef ASAN
    extern void __sanitizer_print_stack_trace(void);
    __sanitizer_print_stack_trace();
#endif
    _exit(EXIT_TIMEOUT);
}
static void timer(int s) { struct itimerval t = { .it_value.tv_sec = s }; setitimer(ITIMER_REAL, &t, NULL); }
static uint64_t now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000; }

static void run_one(const uint8_t *d, size_t n) {
    if (sh) { sh->len = (uint32_t)n; memcpy(sh->data, d, n); }
    uint8_t *own = fuzz_copy(d, n);
    memset(map, 0, sizeof map);
    prev_pc = 0; ncmp = 0;
    uint64_t t0 = now_us();
    timer(EXEC_LIMIT_S);
    fuzz_one(own, n);
    timer(0);
    t0 = now_us() - t0;
    if (sh) { sh->execs++; if (t0 > sh->slowest_us) sh->slowest_us = t0; }
    fuzz_free(own);
}

static uint8_t *load(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); long k = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)k + 1);
    if (!b || fread(b, 1, (size_t)k, f) != (size_t)k) exit(2);
    fclose(f);
    *n = (size_t)k;
    return b;
}
static void save(const char *path, const uint8_t *d, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(d, 1, n, f) != n || fclose(f)) { fprintf(stderr, "cannot write %s\n", path); exit(2); }
}
static uint64_t hash(const void *p, size_t n) { uint64_t h = 14695981039346656037u; for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 1099511628211u; return h; }

static uint64_t seed;
static uint32_t rnd(uint32_t n) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return n ? (uint32_t)((seed * 0x2545F4914F6CDD1Dull >> 32) % n) : 0; }
typedef struct { uint8_t *d; uint32_t n; } entry;
static entry *corpus;
static int ncorpus, corpus_cap;

static void add(const uint8_t *d, size_t n) {
    if (ncorpus == corpus_cap) { corpus_cap = corpus_cap ? corpus_cap * 2 : 1024; corpus = realloc(corpus, (size_t)corpus_cap * sizeof *corpus); }
    corpus[ncorpus].d = malloc(n + 1);
    memcpy(corpus[ncorpus].d, d, n);
    corpus[ncorpus++].n = (uint32_t)n;
}
static const entry *pick(void) {
    int i = rnd(2) ? (int)rnd((uint32_t)ncorpus) : ncorpus / 2 + (int)rnd((uint32_t)(ncorpus - ncorpus / 2)), j = (int)rnd((uint32_t)ncorpus);
    return rnd(3) && corpus[j].n < corpus[i].n ? &corpus[j] : &corpus[i];
}
static uint32_t place(uint32_t n) { if (!n) return 0; if (rnd(2)) return rnd(n); uint32_t k = 1u << rnd(22); return rnd(k < n ? k : n); }
static void put(uint8_t *d, uint32_t at, uint64_t v, int size, int be) { for (int i = 0; i < size; i++) d[at + (uint32_t)i] = (uint8_t)(v >> 8 * (be ? size - 1 - i : i)); }

static size_t mutate(uint8_t *d, size_t len, size_t max) {
    static const uint32_t odd[] = { 0, 1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 33, 63, 64, 100, 127, 128, 129, 255, 256, 257, 511, 512, 1023, 1024, 4095, 4096, 32767, 32768, 65535, 65536, 0x7ffffff0, 0x7fffffff, 0x80000000u, 0x80000001u, 0xffff0000u, 0xffffff00u, 0xfffffffeu, 0xffffffffu };
    uint32_t n = (uint32_t)len;
    for (int k = 1 << rnd(5); k > 0; k--) {
        uint32_t at = place(n), room = n - at, size = 1u << rnd(3);
        switch (rnd(12)) {
        case 0: if (n) d[at] ^= (uint8_t)(1u << rnd(8)); break;
        case 1: if (n) d[at] = (uint8_t)rnd(256); break;
        case 2: if (n) d[at] = (uint8_t)(d[at] + rnd(33) - 16); break;
        case 3: case 4: if (room >= size) put(d, at, odd[rnd(sizeof odd / sizeof *odd)], (int)size, rnd(4) == 0); break;
        case 5: if (n > 1) { uint32_t m = 1 + rnd(rnd(2) ? 16 : n / 2); if (m > room) m = room; memmove(d + at, d + at + m, room - m); n -= m; } break;
        case 6: { uint32_t m = 1 + rnd(rnd(3) ? 16 : 1024); if (n + m <= max) { memmove(d + at + m, d + at, room); if (rnd(2)) memset(d + at, (int)rnd(256), m); else for (uint32_t i = 0; i < m; i++) d[at + i] = (uint8_t)rnd(256); n += m; } break; }
        case 7: if (n) { uint32_t from = place(n), m = 1 + rnd(rnd(2) ? 32 : 512); if (m > room) m = room; if (m > n - from) m = n - from; memmove(d + at, d + from, m); } break;
        case 8: { const entry *e = pick(); if (e->n) { uint32_t from = place(e->n), m = 1 + rnd(rnd(2) ? 64 : 4096); if (m > e->n - from) m = e->n - from; if (m > max - at) m = (uint32_t)max - at; memcpy(d + at, e->d + from, m); if (at + m > n) n = at + m; } break; }
        case 9: if (!rnd(8) && n) n = at + 1; break;
        default: if (ncmp && n) {
            unsigned c = rnd(ncmp < CMPS ? ncmp : CMPS);
            int s = cmps[c].size, be = rnd(4) == 0;
            uint8_t w[8];
            put(w, 0, cmps[c].a, s, be);
            uint32_t from = rnd(n), tries = n < 65536 ? n : 65536;
            for (uint32_t i = 0; i < tries; i++) {
                uint32_t p = (from + i) % n;
                if (p + (uint32_t)s <= n && !memcmp(d + p, w, (size_t)s)) { put(d, p, cmps[c].b + (rnd(3) ? 0 : rnd(3) - 1), s, be); break; }
            }
        } break;
        }
    }
    return n;
}

static void worker(const char *dir, uint64_t end, size_t max) {
    struct dirent **names;
    int n = scandir(dir, &names, NULL, alphasort);
    static uint8_t d[INPUT_MAX];
    if (n < 0) { fprintf(stderr, "no folder %s\n", dir); exit(2); }
    signal(SIGALRM, on_alarm);
    for (int i = 0; i < n; i++) {
        size_t k;
        if (names[i]->d_name[0] == '.') continue;
        snprintf(sh->file, sizeof sh->file, "%s/%s", dir, names[i]->d_name);
        uint8_t *b = load(sh->file, &k);
        if (k > max) k = max;
        sh->loading = 1;
        run_one(b, k);
        sh->loading = 0;
        if (new_coverage()) add(b, k);
        free(b);
    }
    if (!ncorpus) { fprintf(stderr, "no inputs in %s\n", dir); exit(2); }
    while (now_us() < end) {
        const entry *e = pick();
        size_t k = e->n;
        memcpy(d, e->d, k);
        if (rnd(3) == 0) run_one(d, k);
        k = mutate(d, k, max);
        run_one(d, k);
        if (new_coverage()) {
            char path[400];
            snprintf(path, sizeof path, "%s/z%016llx", dir, (unsigned long long)hash(d, k));
            save(path, d, k);
            add(d, k);
        }
        sh->corpus = ncorpus;
        if (sh->execs % 64 == 0) sh->edges = edges();
    }
    exit(0);
}

static void crash_name(const char *log, char *out, size_t cap) {
    size_t n;
    char *t = (char *)load(log, &n), *p;
    t[n] = 0;
    char kind[40] = "stopped";
    if (strstr(t, "FUZZ_TIMEOUT")) strcpy(kind, "timeout");
    else if (strstr(t, "FUZZ_CHECK")) strcpy(kind, "check");
    else if ((p = strstr(t, "runtime error: "))) snprintf(kind, sizeof kind, "ub-%.20s", p + 15);
    else if ((p = strstr(t, "AddressSanitizer: "))) snprintf(kind, sizeof kind, "%.24s", p + 18);
    size_t at = (size_t)snprintf(out, cap, "%s", kind);
    int found = 0;
    for (p = t; found < 3 && (p = strstr(p, " in ")); p++) {
        char fn[64], file[200];
        if (sscanf(p, " in %63s %199s", fn, file) != 2 || !strchr(file, ':') || strstr(file, "fuzz/fuzz.c") || strstr(file, "libsanitizer")) continue;
        char *base = strrchr(file, '/'), *line = strchr(base ? base : file, ':');
        long no = line ? strtol(line + 1, NULL, 10) : 0;
        at += (size_t)snprintf(out + at, cap - at, "-%.30s", fn);
        if (!found++) at += (size_t)snprintf(out + at, cap - at, "-%ld", no);
    }
    for (p = out; *p; p++) if (!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-", *p)) *p = '_';
    free(t);
}

static int child(const char *log, void (*f)(void *), void *ctx) {
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); exit(2); }
    if (!pid) {
        int fd = open(log, O_CREAT | O_TRUNC | O_WRONLY, 0644);
        if (fd < 0 || dup2(fd, 2) < 0) _exit(2);
        f(ctx);
        exit(0);
    }
    int st;
    while (waitpid(pid, &st, WNOHANG) == 0) {
        static uint64_t said;
        usleep(sh->corpus ? 200000 : 2000);
        if (sh->corpus && now_us() - said > 30000000u) {
            said = now_us();
            printf("%llu runs, corpus %d, edges %d, slowest %llu ms\n", (unsigned long long)sh->execs, sh->corpus, sh->edges, (unsigned long long)sh->slowest_us / 1000);
            fflush(stdout);
        }
    }
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}

typedef struct { const char *dir; uint64_t end; size_t max; } job;
static void do_work(void *ctx) { job *j = ctx; worker(j->dir, j->end, j->max); }

static int fuzz(const char *dir, const char *out, int seconds, size_t max) {
    job j = { dir, now_us() + (uint64_t)seconds * 1000000u, max };
    char log[400], name[256], path[700];
    int kinds = 0, stops = 0;
    snprintf(log, sizeof log, "%s/last.log", out);
    if (max > INPUT_MAX) max = j.max = INPUT_MAX;
    while (now_us() < j.end) {
        seed = now_us() | 1;
        int st = child(log, do_work, &j);
        if (!st) break;
        if (st == 2) { fprintf(stderr, "the worker could not start: see %s\n", log); return 2; }
        stops++;
        crash_name(log, name, sizeof name);
        if (sh->loading) unlink(sh->file);                     /* Delete a corpus input that stops the program. Otherwise every new worker stops on the same input. */
        sh->loading = 0;
        snprintf(path, sizeof path, "%s/%s.bin", out, name);
        if (!access(path, F_OK)) continue;
        kinds++;
        save(path, sh->data, sh->len);
        snprintf(path, sizeof path, "%s/%s.log", out, name);
        rename(log, path);
        printf("CRASH %s (%u bytes)\n", name, sh->len);
    }
    printf("END %llu runs in %d s, corpus %d, edges %d, slowest %llu ms, %d stops of %d kinds\n", (unsigned long long)sh->execs, seconds, sh->corpus, sh->edges, (unsigned long long)sh->slowest_us / 1000, stops, kinds);
    return kinds ? 1 : 0;
}

static void do_one(void *ctx) { (void)ctx; signal(SIGALRM, on_alarm); uint8_t *own = fuzz_copy(sh->data, sh->len); timer(EXEC_LIMIT_S); fuzz_one(own, sh->len); }
static int stops_at(const uint8_t *d, size_t n, const char *log, const char *want, char *name, size_t cap) {
    memcpy(sh->data, d, n);
    sh->len = (uint32_t)n;
    if (!child(log, do_one, NULL)) return 0;
    crash_name(log, name, cap);
    return !want || !strcmp(want, name);
}
static int minimize(const char *from, const char *to) {
    size_t n;
    uint8_t *d = load(from, &n), *t = malloc(n + 1);
    char log[400], want[256], name[256];
    snprintf(log, sizeof log, "%s.log", to);
    if (!stops_at(d, n, log, NULL, want, sizeof want)) { printf("%s does not stop the program\n", from); return 1; }
    for (int again = 1; again;) {
        again = 0;
        for (size_t m = n / 2; m; m /= 2)
            for (size_t at = n > m ? n - m : 0;; at = at > m ? at - m : 0) {
                if (at + m <= n) { memcpy(t, d, at); memcpy(t + at, d + at + m, n - at - m); if (stops_at(t, n - m, log, want, name, sizeof name)) { n -= m; memcpy(d, t, n); again = 1; } }
                if (!at) break;
            }
        save(to, d, n);
    }
    for (size_t m = n; m; m /= 2) for (size_t at = 0; at < n; at += m) {
        size_t k = m < n - at ? m : n - at, i = 0;
        while (i < k && !d[at + i]) i++;
        if (i == k) continue;
        memcpy(t, d, n); memset(t + at, 0, k);
        if (stops_at(t, n, log, want, name, sizeof name)) memcpy(d, t, n);
    }
    stops_at(d, n, log, want, name, sizeof name);
    save(to, d, n);
    printf("%s: %zu bytes, %s\n", to, n, want);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s FILE... | --fuzz CORPUS OUT SECONDS MAXLEN | --min FILE RESULT\n", argv[0]); return 2; }
    if (argv[1][0] != '-') {
        for (int i = 1; i < argc; i++) {
            size_t n;
            uint8_t *b = load(argv[i], &n);
            fprintf(stderr, "%s\n", argv[i]);
            signal(SIGALRM, on_alarm);
            run_one(b, n);
            free(b);
        }
        return 0;
    }
    sh = mmap(NULL, sizeof *sh, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (sh == MAP_FAILED) return 2;
    if (argc == 6 && !strcmp(argv[1], "--fuzz")) return fuzz(argv[2], argv[3], atoi(argv[4]), (size_t)atol(argv[5]));
    if (argc == 4 && !strcmp(argv[1], "--min")) return minimize(argv[2], argv[3]);
    return 2;
}
