#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "cart.h"
#include "upload.h"
#include "datacart.h"

static int failures;
#define CHECK(c) do { if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { MAXF = 8, FSIZE = 70000 };
typedef struct { char name[80]; uint8_t *data; size_t len; int used; } vfile;
typedef struct {
    vfile f[MAXF];
    const uint8_t *body; size_t body_len, at, piece; size_t cut_after;
    int ops, crash_at; int crashed;
    int cur;
    uint64_t room;
    int admit_result, finish_result, admits, finishes; int first_cart;
    uint32_t last_done; int progress_calls, progress_bad;
} fake;

static vfile *find(fake *s, const char *n) { for (int i = 0; i < MAXF; i++) if (s->f[i].used && !strcmp(s->f[i].name, n)) return &s->f[i]; return NULL; }
static int op(fake *s) { if (s->crashed) return 1; if (s->ops++ == s->crash_at) { s->crashed = 1; return 1; } return 0; }
static int f_recv(void *c, void *b, size_t n) {
    fake *s = c;
    if (s->at >= s->cut_after) return 0;
    size_t k = n < s->piece ? n : s->piece;
    if (k > s->body_len - s->at) k = s->body_len - s->at;
    if (s->at + k > s->cut_after) k = s->cut_after - s->at;
    memcpy(b, s->body + s->at, k);
    s->at += k;
    return (int)k;
}
static int f_open(void *c, const char *n) {
    fake *s = c;
    if (op(s)) return -1;
    vfile *f = find(s, n);
    if (!f) { for (int i = 0; i < MAXF && !f; i++) if (!s->f[i].used) f = &s->f[i]; }
    if (!f) return -1;
    if (!f->used) { snprintf(f->name, sizeof f->name, "%s", n); f->data = malloc(FSIZE); f->used = 1; }
    f->len = 0;
    s->cur = (int)(f - s->f);
    return 0;
}
static int f_write(void *c, const void *b, size_t n) {
    fake *s = c;
    if (op(s)) return -1;
    vfile *f = &s->f[s->cur];
    if (f->len + n > FSIZE) return -1;
    memcpy(f->data + f->len, b, n);
    f->len += n;
    return 0;
}
static int f_close(void *c) { fake *s = c; return op(s) ? -1 : 0; }
static int f_rename(void *c, const char *a, const char *b) {
    fake *s = c;
    if (op(s)) return -1;
    vfile *from = find(s, a), *to = find(s, b);
    if (!from) return -1;
    if (to) { free(to->data); to->used = 0; }
    snprintf(from->name, sizeof from->name, "%s", b);
    return 0;
}
static void f_remove(void *c, const char *n) { fake *s = c; if (op(s)) return; vfile *f = find(s, n); if (f) { free(f->data); f->used = 0; } }
static uint64_t f_room(void *c) { return ((fake *)c)->room; }
static int f_admit(void *c, const char *n, const uint8_t *first, size_t k) { fake *s = c; (void)n; s->admits++; s->first_cart = k >= 4 && !memcmp(first, "TCRT", 4); return s->admit_result; }
static int f_finish(void *c, const char *n, const char *part, int is_cart) { fake *s = c; (void)n; s->finishes++; CHECK(find(s, part) != NULL); CHECK(is_cart == s->first_cart); return s->finish_result; }
static void f_progress(void *c, uint32_t done, uint32_t total) { fake *s = c; if (done < s->last_done || done > total) s->progress_bad++; s->last_done = done; s->progress_calls++; }

static t9_up_io io_of(fake *s) {
    static uint8_t buf[T9_UP_PIECE];
    return (t9_up_io){ f_recv, f_open, f_write, f_close, f_rename, f_remove, f_room, f_admit, f_finish, f_progress, buf, s };
}
static void reset(fake *s, const uint8_t *body, size_t len) {
    for (int i = 0; i < MAXF; i++) if (s->f[i].used) free(s->f[i].data);
    memset(s, 0, sizeof *s);
    s->body = body; s->body_len = len; s->piece = 1000; s->cut_after = (size_t)-1; s->crash_at = -1; s->room = 1 << 20;
}
static void destroy(fake *s) { reset(s, NULL, 0); }

static uint8_t *make_body(size_t n, uint8_t seed) { uint8_t *b = malloc(n); for (size_t i = 0; i < n; i++) b[i] = (uint8_t)(seed + i * 7 + (i >> 8)); return b; }

static void test_normal(void) {
    static fake s;
    uint8_t *body = make_body(10000, 3);
    reset(&s, body, 10000);
    t9_up_io io = io_of(&s);
    CHECK(t9_up_put(&io, "game.gb", 10000, 1 << 20) == 0);
    vfile *f = find(&s, "game.gb");
    CHECK(f && f->len == 10000 && !memcmp(f->data, body, 10000));
    CHECK(!find(&s, "game.gb.part"));
    CHECK(s.admits == 1 && s.finishes == 1 && !s.progress_bad && s.last_done == 10000 && s.progress_calls == 3);
    s.piece = 1;
    s.at = 0; s.admits = s.finishes = 0; s.progress_calls = 0; s.last_done = 0;
    CHECK(t9_up_put(&io, "game.gb", 10000, 1 << 20) == 0 && s.progress_calls == 3);
    destroy(&s); free(body);
}

static void test_refusals(void) {
    static fake s;
    uint8_t *body = make_body(9000, 9);
    reset(&s, body, 9000);
    t9_up_io io = io_of(&s);
    CHECK(t9_up_put(&io, "a.gb", 9000, 8999) == TC_RXR_BIG && s.admits == 0 && !find(&s, "a.gb") && !find(&s, "a.gb.part"));
    s.room = 8999;
    CHECK(t9_up_put(&io, "a.gb", 9000, 1 << 20) == TC_RXR_ROOM && s.admits == 0);
    s.room = 1 << 20;
    CHECK(t9_up_put(&io, "a.gb", 0, 1 << 20) == TC_RXR_NOT_CART);
    s.admit_result = TC_RXR_NO_PROG;
    CHECK(t9_up_put(&io, "a.xyz", 9000, 1 << 20) == TC_RXR_NO_PROG && s.admits == 1 && !find(&s, "a.xyz.part") && !find(&s, "a.xyz"));
    s.admit_result = 0; s.finish_result = TC_RXR_DECLINED; s.at = 0;
    CHECK(t9_up_put(&io, "a.t9", 9000, 1 << 20) == TC_RXR_DECLINED && !find(&s, "a.t9.part") && !find(&s, "a.t9"));
    s.finish_result = 0; s.at = 0; s.cut_after = 5000;
    CHECK(t9_up_put(&io, "a.gb", 9000, 1 << 20) == TC_RXR_FAILED && !find(&s, "a.gb.part") && !find(&s, "a.gb"));
    destroy(&s); free(body);
}

static void test_power_cut(void) {
    static fake s;
    uint8_t *old = make_body(6000, 1), *body = make_body(9000, 77);
    for (int replace = 0; replace < 2; replace++)
        for (int k = 0; k < 14; k++) {
            reset(&s, body, 9000);
            if (replace) {
                s.f[0].used = 1; snprintf(s.f[0].name, sizeof s.f[0].name, "game.gb"); s.f[0].data = malloc(FSIZE); memcpy(s.f[0].data, old, 6000); s.f[0].len = 6000;
            }
            s.crash_at = k;
            t9_up_io io = io_of(&s);
            int r = t9_up_put(&io, "game.gb", 9000, 1 << 20);
            vfile *f = find(&s, "game.gb");
            if (f) CHECK((f->len == 9000 && !memcmp(f->data, body, 9000)) || (replace && f->len == 6000 && !memcmp(f->data, old, 6000)));
            if (!s.crashed) { CHECK(r == 0 && f && f->len == 9000 && !find(&s, "game.gb.part")); }
            else if (!f) CHECK(!replace || k >= 6);
        }
    destroy(&s); free(old); free(body);
}

static void test_names(void) {
    char n[T9_UP_NAME_MAX + 1], e[16];
    CHECK(t9_up_name("Tetris%20%28World%29.gb", n) == 0 && !strcmp(n, "Tetris (World).gb"));
    CHECK(t9_up_name("a+b.t9", n) == 0 && !strcmp(n, "a b.t9"));
    CHECK(t9_up_name("..%2Fetc", n) < 0 && t9_up_name("a%2Fb", n) < 0 && t9_up_name("a%5Cb", n) < 0 && t9_up_name(".hidden", n) < 0 && t9_up_name("x.", n) < 0 && t9_up_name("", n) < 0);
    CHECK(t9_up_name("a%00b", n) < 0 && t9_up_name("a%0Ab", n) < 0 && t9_up_name("a%7Fb", n) < 0 && t9_up_name("a%FFb", n) < 0 && t9_up_name("a:b", n) < 0 && t9_up_name("x.part%20", n) < 0);
    char longname[100]; memset(longname, 'a', 99); longname[99] = 0;
    CHECK(t9_up_name(longname, n) < 0);
    longname[63] = 0;
    CHECK(t9_up_name(longname, n) == 0);
    CHECK(t9_up_ext("Tetris.GB", e) == 0 && !strcmp(e, "gb") && t9_up_ext("x.tar.gz", e) == 0 && !strcmp(e, "gz"));
    CHECK(t9_up_ext("noext", e) < 0 && t9_up_ext("x.", e) < 0 && t9_up_ext("x.toolongext", e) < 0 && t9_up_ext("x.a b", e) < 0);
}

static void test_datacart(void) {
    uint8_t *file = make_body(5000, 5);
    uint8_t hdr[T9_DC_HDR_MAX];
    size_t hl = t9_datacart_header(hdr, "Tetris (World).GB", "gameboy", 5000, 448 * 1024);
    uint32_t crc = t9_datacart_crc_add(t9_datacart_crc_start(hdr, hl), file, 5000);
    t9_datacart_crc_set(hdr, crc);
    uint8_t *cart = malloc(hl + 5000);
    memcpy(cart, hdr, hl); memcpy(cart + hl, file, 5000);
    tc_cart_info ci;
    CHECK(tc_cart_parse(cart, (uint32_t)(hl + 5000), &ci) == TC_CART_OK);
    CHECK(ci.type == TC_CART_DATA && !strcmp(ci.name, "Tetris (World)") && !strcmp(ci.target, "gameboy") && ci.file.n == 2 && !memcmp(ci.file.p, "gb", 2) && ci.raw_len == 5000 && ci.header_len == hl);
    uint8_t *out = malloc(5000);
    CHECK(tc_cart_body(&ci, out, 5000) == TC_CART_OK && !memcmp(out, file, 5000));
    cart[hl + 10] ^= 1;
    CHECK(tc_cart_parse(cart, (uint32_t)(hl + 5000), &ci) == TC_CART_OK && tc_cart_body(&ci, out, 5000) == TC_CART_CRC);
    FILE *f = fopen("test/build/dc-ours.t9", "wb");                                                                                /* test.sh compares this cartridge with the output of tools/pack.py for the same input file. */
    if (f) { cart[hl + 10] ^= 1; fwrite(cart, 1, hl + 5000, f); fclose(f); }
    f = fopen("test/build/dc-file.bin", "wb");
    if (f) { fwrite(file, 1, 5000, f); fclose(f); }
    free(cart); free(out); free(file);
}

int main(void) {
    test_normal();
    test_refusals();
    test_power_cut();
    test_names();
    test_datacart();
    printf(failures ? "test_upload: %d FAILED\n" : "test_upload: all passed\n", failures);
    return failures != 0;
}
