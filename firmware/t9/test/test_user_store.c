#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "uvol.h"
#include "t9.h"
#include "user_store.h"
#include "datacart.h"
#include "board.h"
#include "cart.h"

static tc_board test_board = { .file_max = 448 * 1024 };
const tc_board *tc_board_cur = &test_board;

static int failures;
#define CHECK(c) do { if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
int fake_log_errors;
const char *esp_err_to_name(int e) { (void)e; return "err"; }

enum { SECTOR = 4096, PART = 64 * SECTOR };
static uint8_t flash[PART];
static int f_read(void *c, uint32_t off, void *d, size_t n) { (void)c; if (off + n > PART) return -1; memcpy(d, flash + off, n); return 0; }
static int f_erase(void *c, uint32_t off, size_t n) { (void)c; memset(flash + off, 0xFF, n); return 0; }
static int f_write(void *c, uint32_t off, const void *src, size_t n) { (void)c; for (size_t i = 0; i < n; i++) flash[off + i] &= ((const uint8_t *)src)[i]; return 0; }
static const t9_flash FL = { f_read, f_erase, f_write, NULL, PART, SECTOR };
const t9_flash *t9_flash_partition(const char *name) { return strcmp(name, "user") ? NULL : &FL; }

void tc_store_data_key(const char *target, const char *name, char *out) { snprintf(out, 61, "%s/%s", target, name); }

static uint8_t gb_hdr[200];
static uint32_t gb_hdr_len;
static void make_program_header(void) {
    uint8_t *p = gb_hdr;
    memset(p, 0, sizeof gb_hdr);
    memcpy(p, "TCRT", 4); p[4] = 1; p[5] = 1; p[8] = 1;
    p += 24;
    *p++ = 8; memcpy(p, "Game Boy", 8); p += 8;
    *p++ = 0;
    *p++ = 7; memcpy(p, "gameboy", 7); p += 7;
    *p++ = 0x09; *p++ = 6; *p++ = 0; memcpy(p, "gb gbc", 6); p += 6;
    gb_hdr_len = (uint32_t)(p - gb_hdr);
    gb_hdr[10] = (uint8_t)gb_hdr_len; gb_hdr[11] = (uint8_t)(gb_hdr_len >> 8);
}
void t9_carts_programs(void (*fn)(void *ctx, const tc_cart_info *ci), void *ctx) {
    tc_cart_info ci;
    if (!tc_cart_parse_header(gb_hdr, gb_hdr_len, &ci)) fn(ctx, &ci);
}

static int listed;
static char keys[16][80]; static uint32_t lens[16], hdr_lens[16]; static int builtin_flag[16]; static uint8_t hdr_copy[16][T9_DC_HDR_MAX + 64];
static void on_item(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len) {
    if (listed < 16) { snprintf(keys[listed], sizeof keys[0], "%s", key); lens[listed] = file_len; hdr_lens[listed] = header_len; builtin_flag[listed] = builtin; memcpy(hdr_copy[listed], header, header_len < sizeof hdr_copy[0] ? header_len : sizeof hdr_copy[0]); listed++; }
}
static int find(const char *key) { for (int i = 0; i < listed; i++) if (!strcmp(keys[i], key)) return i; return -1; }
static void relist(void) { listed = 0; t9_user_list(on_item); }
static void put(const char *name, const void *data, size_t n) {
    CHECK(t9_user_put_begin(name, (uint32_t)n, NULL) == 0 && t9_user_put_write(data, (uint32_t)n) == 0 && t9_user_put_end(1) == 0);
}
static const char *seek; static int seen;
static void seek_one(void *c, const char *key, uint32_t size, int kind, const char *program, const char *save_key) { (void)c; (void)size; (void)kind; (void)program; (void)save_key; seen |= !strcmp(key + 2, seek); }
static int exists(const char *name) { seek = name; seen = 0; t9_user_each(seek_one, NULL); return seen; }

static int kinds, files;
static void each(void *c, const char *key, uint32_t size, int kind, const char *program, const char *save_key) { (void)c; (void)size; (void)program; (void)save_key; files++; kinds += kind == T9_USER_FILE && !strcmp(key, "u/notes.xyz"); }

int main(void) {
    make_program_header();
    memset(flash, 0xFF, sizeof flash);
    {
        static t9_uvol v; t9_uvol_writer w;
        CHECK(t9_uvol_open(&v, &FL) == 0 && t9_uvol_begin(&v, &w, ".image", 18, NULL) == 0 && t9_uvol_write(&w, "saved.t9\nother.t9\n", 18) == 0 && t9_uvol_commit(&w) == 0);
    }
    CHECK(t9_user_mount() == 0);
    uint8_t rom[5000];
    for (unsigned i = 0; i < sizeof rom; i++) rom[i] = (uint8_t)(i * 31 + 7);
    FILE *f = fopen("test/build/dc-ours.t9", "rb");          /* test/test_upload.c makes this data cart file. */
    static uint8_t cart[8000];
    size_t cn = f ? fread(cart, 1, sizeof cart, f) : 0;
    if (f) fclose(f);
    CHECK(cn > 100);
    const uint32_t id0 = t9_user_id();
    put("Tetris.GB", rom, sizeof rom);
    const uint32_t id1 = t9_user_id();
    CHECK(id1 != id0 && t9_user_id() == id1);
    put("notes.xyz", "hello", 5);
    const uint32_t id2 = t9_user_id();
    CHECK(id2 != id1 && t9_user_delete("u/notes.xyz") == 0 && t9_user_id() != id2);
    put("notes.xyz", "hello", 5);
    CHECK(t9_user_id() != id2);
    put("saved.t9", cart, cn);
    CHECK(t9_user_put_begin(".hidden.gb", 10, NULL) == -2);
    CHECK(t9_user_put_begin("half.gb", 100, NULL) == 0 && t9_user_put_write(rom, 50) == 0);
    relist();
    CHECK(find("u/Tetris.GB") >= 0 && find("u/saved.t9") >= 0);
    CHECK(find("u/notes.xyz") < 0 && find("u/half.gb") < 0 && listed == 2);
    uint8_t got[60];
    CHECK(t9_user_put_read(0, got, 50) == 50 && !memcmp(got, rom, 50) && t9_user_put_read(0, got, 51) == -1);
    CHECK(t9_user_put_end(0) == 0 && !exists("half.gb"));
    uint64_t total, freeb;
    CHECK(t9_user_info(&total, &freeb) == 0 && total == PART && freeb == PART - 6 * SECTOR && t9_user_put_room() == PART - 6 * SECTOR - UVOL_HDR);
    int t = find("u/Tetris.GB");
    CHECK(!builtin_flag[t] && lens[t] == hdr_lens[t] + sizeof rom && builtin_flag[find("u/saved.t9")] == 2);
    t = find("u/Tetris.GB");
    tc_cart_info ci;
    CHECK(tc_cart_parse_header(hdr_copy[t], hdr_lens[t], &ci) == 0 && ci.type == TC_CART_DATA && !strcmp(ci.target, "gameboy") && !strcmp(ci.name, "Tetris") && ci.file.n == 2 && !memcmp(ci.file.p, "gb", 2));
    static uint8_t buf[8000];
    int32_t n = t9_user_read("u/Tetris.GB", buf, sizeof buf);
    CHECK(n == (int32_t)lens[t]);
    CHECK(tc_cart_parse(buf, (uint32_t)n, &ci) == TC_CART_OK && ci.raw_len == sizeof rom);
    static uint8_t out[8000];
    CHECK(tc_cart_body(&ci, out, sizeof out) == TC_CART_OK && !memcmp(out, rom, sizeof rom));
    CHECK(t9_user_read("u/Tetris.GB", buf, 100) == -1);
    CHECK(t9_user_read("u/saved.t9", buf, sizeof buf) == (int32_t)cn && !memcmp(buf, cart, cn));
    CHECK(t9_user_read_at("u/saved.t9", 5, buf, 40) == 40 && !memcmp(buf, cart + 5, 40));
    CHECK(t9_user_read_at("u/saved.t9", cn - 3, buf, 3) == 3 && t9_user_read_at("u/saved.t9", cn - 3, buf, 4) == -1 && t9_user_read_at("u/saved.t9", cn + 1, buf, 0) == -1);
    {
        static uint8_t whole[8000], part[8000];
        const int32_t wn = t9_user_read("u/Tetris.GB", whole, sizeof whole);
        CHECK(wn == (int32_t)lens[t]);
        CHECK(t9_user_read_at("u/Tetris.GB", 0, part, (uint32_t)wn) == wn && !memcmp(part, whole, (size_t)wn));
        const uint32_t hl = hdr_lens[t];
        CHECK(t9_user_read_at("u/Tetris.GB", hl + 7, part, 100) == 100 && !memcmp(part, whole + hl + 7, 100));
        CHECK(t9_user_read_at("u/Tetris.GB", hl - 3, part, 10) == 10 && !memcmp(part, whole + hl - 3, 10));
        CHECK(t9_user_read_at("u/Tetris.GB", (uint32_t)wn - 1, part, 2) == -1 && t9_user_read_at("u/notes.xyz", 0, part, 4) == -1);
    }
    {
        static uint8_t part[8000];
        test_board.file_max = 1000;
        uint8_t h12[12];
        CHECK(t9_user_read_at("u/Tetris.GB", 0, h12, 12) == 12 && (h12[6] & TC_CART_FLAG_RANGED) && h12[8] == 1);
        const uint32_t hl = (uint32_t)(h12[10] | h12[11] << 8);
        CHECK(t9_user_read_at("u/Tetris.GB", 0, part, hl) == (int32_t)hl && part[20] == 0 && part[21] == 0 && part[22] == 0 && part[23] == 0);
        tc_cart_info ci;
        CHECK(tc_cart_parse_header(part, hl, &ci) == 0 && (ci.flags & TC_CART_FLAG_RANGED) && ci.total_len == hl + sizeof rom);
        CHECK(t9_user_read_at("u/Tetris.GB", hl + 100, part, 50) == 50 && !memcmp(part, rom + 100, 50));
        test_board.file_max = 448 * 1024;
    }
    {
        uint32_t sz = 0; static uint8_t got[8000];
        CHECK(t9_user_file_size("u/Tetris.GB", &sz) == 0 && sz == sizeof rom && t9_user_file_read("u/Tetris.GB", 0, got, sz) == (int32_t)sz && !memcmp(got, rom, sz));
        CHECK(t9_user_file_read("u/Tetris.GB", sz - 1, got, 2) == -1 && t9_user_file_size("u/.image", &sz) == -1 && t9_user_file_size("u/none", &sz) == -1);
    }
    {
        const char *n63 = "Tobu Tobu Girl (Tangram Games, 2016) homebrew release v1.2 x.gb";
        char k[80]; snprintf(k, sizeof k, "u/%s", n63);
        CHECK(strlen(n63) == 63 && t9_user_put_begin(n63, sizeof rom, NULL) == 0 && t9_user_put_write(rom, sizeof rom) == 0 && t9_user_put_end(1) == 0);
        relist();
        CHECK(find(k) >= 0 && t9_user_read(k, buf, sizeof buf) == (int32_t)lens[find(k)]);
        tc_cart_info c2;
        CHECK(tc_cart_parse_header(hdr_copy[find(k)], hdr_lens[find(k)], &c2) == 0 && !strcmp(c2.name, "Tobu Tobu Girl (Tangram Games, 2016) homebrew release v1.2 x"));
        char n64[80]; snprintf(n64, sizeof n64, "%sx", n63);
        CHECK(t9_user_put_begin(n64, 10, NULL) == -2 && t9_user_delete(k) == 0);
    }
    CHECK(t9_user_read_at("u/../x", 0, buf, 4) == -1);
    CHECK(t9_user_read("u/../x", buf, sizeof buf) == -1 && t9_user_read("u/notes.xyz", buf, sizeof buf) == -1 && t9_user_read("gameboy", buf, sizeof buf) == -1);
    CHECK(t9_user_delete("u/../Tetris.GB") == -1 && t9_user_delete("u/a/b") == -1 && t9_user_delete("u/.image") == -1 && t9_user_delete("x") == -1 && exists("Tetris.GB"));
    CHECK(t9_user_delete("u/Tetris.GB") == 0 && !exists("Tetris.GB") && t9_user_delete("u/Tetris.GB") == -1);
    CHECK(t9_user_delete("u/saved.t9") == 0 && !exists("saved.t9"));
    relist();
    CHECK(listed == 0 && exists("notes.xyz"));
    t9_user_each(each, NULL);
    CHECK(files == 1 && kinds == 1);
    {
        mkdir("test/build/sdfs", 0755);
        char p[300]; snprintf(p, sizeof p, "test/build/sdfs/Tetris.gb"); FILE *f = fopen(p, "wb"); fwrite(rom, 1, sizeof rom, f); fclose(f);
        snprintf(p, sizeof p, "test/build/sdfs/.image"); f = fopen(p, "wb"); fputs("Tetris.gb\n", f); fclose(f);
        snprintf(p, sizeof p, "test/build/sdfs/old.gb"); remove(p);
        t9_user_add_volume('s', "test/build/sdfs");
        relist();
        CHECK(listed == 1 && find("s/Tetris.gb") == 0 && builtin_flag[0] == 0);
        static uint8_t whole[8000];
        CHECK(t9_user_read("s/Tetris.gb", whole, sizeof whole) == (int32_t)lens[0] && t9_user_read_at("s/Tetris.gb", hdr_lens[0], whole, 10) == 10 && !memcmp(whole, rom, 10));
        CHECK(t9_user_read("s/../x", whole, sizeof whole) == -1 && t9_user_read("x/Tetris.gb", whole, sizeof whole) == -1);
        files = kinds = 0; t9_user_each(each, NULL);
        CHECK(files == 2);
        CHECK(t9_user_delete("s/Tetris.gb") == 0 && t9_user_delete("s/Tetris.gb") == -1);
        relist();
        CHECK(listed == 0);
    }
    printf(failures ? "test_user_store: %d FAILED\n" : "test_user_store: all passed\n", failures);
    return failures != 0;
}
