#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "t9.h"
#include "user_store.h"
#include "expand.h"
#include "arena.h"

static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static uint8_t *img;
static uint32_t img_len;
static int rd(void *ctx, uint32_t off, void *dst, size_t n) { (void)ctx; if (off > img_len || n > img_len - off) return -1; memcpy(dst, img + off, n); return 0; }
static t9_flash part = { rd, NULL, NULL, NULL, 0, 4096 };
const t9_flash *t9_flash_partition(const char *name) { return strcmp(name, "carts") ? NULL : &part; }
int fake_log_errors;
const char *esp_err_to_name(int e) { (void)e; return ""; }

static int user_lists;
void t9_user_list(tc_store_item_fn item) { (void)item; user_lists++; }
int32_t t9_user_read(const char *key, uint8_t *buf, uint32_t cap) { (void)key; (void)buf; (void)cap; return -1; }
int32_t t9_user_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) { (void)key; (void)off; (void)buf; (void)len; return -1; }
int t9_user_delete(const char *key) { (void)key; return -1; }
int t9_user_info(uint64_t *total, uint64_t *free_bytes) { (void)total; (void)free_bytes; return -1; }

static tc_board board;
const tc_board *tc_board_cur = &board;
static uint8_t scratch[1 << 20];
uint8_t *tc_arena_scratch(void) { return scratch; }
uint32_t tc_arena_scratch_epoch(void) { return 0; }
static tc_blocks blocks = { .scratch = scratch };
const tc_blocks *tc_arena_blocks(void) { return &blocks; }
static const char *program;
const char *tc_program_id(void) { return program; }

static int listed;
static void name_one(void *ctx, const uint8_t *s, uint32_t n) { (void)ctx; (void)s; (void)n; listed++; }

int main(int argc, char **argv) {
    if (argc < 5) { printf("usage: test_expand_flash IMAGE PROGRAM BLOB COUNT\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { printf("cannot open %s\n", argv[1]); return 2; }
    img = malloc(1 << 24);
    img_len = (uint32_t)fread(img, 1, 1 << 24, f);
    fclose(f);
    part.size = img_len;
    board.body_max = sizeof scratch;
    program = argv[2];
    CHECK(t9_carts_init() == 0);
    CHECK(tc_expand_names(name_one, NULL) == atoi(argv[4]) && listed == atoi(argv[4]));
    CHECK(tc_expand_carts() == 1);
    const uint8_t *p; uint32_t len; char why[200];
    int r = tc_expand_read((const uint8_t *)argv[3], (uint32_t)strlen(argv[3]), &p, &len, why, sizeof why);
    CHECK(r == 0 && len > 0);
    for (int i = 0; i < 50; i++) { r = tc_expand_read((const uint8_t *)argv[3], (uint32_t)strlen(argv[3]), &p, &len, why, sizeof why); CHECK(r == 0); }
    CHECK(tc_expand_names(name_one, NULL) == atoi(argv[4]));
    CHECK(user_lists == 1);
    tc_expand_reset();
    CHECK(tc_expand_read((const uint8_t *)argv[3], (uint32_t)strlen(argv[3]), &p, &len, why, sizeof why) == 0 && user_lists == 2);
    program = "other";
    tc_expand_reset();
    CHECK(tc_expand_read((const uint8_t *)argv[3], (uint32_t)strlen(argv[3]), &p, &len, why, sizeof why) == -1 && tc_expand_carts() == 0);
    if (fails) return 1;
    printf("test_expand_flash: ok\n");
    return 0;
}
