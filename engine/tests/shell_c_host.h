#ifndef SHELL_C_HOST_H
#define SHELL_C_HOST_H
#include "boards.h"
#include <stdio.h>
#include <stdlib.h>
#include "run.h"
#include "store.h"
#include "test.h"
#include "lang_shell.inc"

static int can_pick, can_wifi, picked, wifi_opened;
int tc_host_can_pick_file(void) { return can_pick; }
void tc_host_pick_file(void) { picked++; }
int tc_host_can_receive(void) { return can_wifi; }
void tc_host_receive_open(void) { wifi_opened++; }

typedef struct { char key[TC_STORE_KEY_MAX + 1]; uint8_t *data; uint32_t len; int builtin, used; } file_t;
static file_t files[24];
static struct { char id[64]; uint8_t img[TC_SAVE_SIZE]; int used; } slots[8];
static uint32_t clock_ms;

static void add(const char *key, const char *path, int builtin) {
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s (run tests/run.sh)\n", path); exit(2); }
    for (int i = 0; i < 24; i++) {
        if (files[i].used) continue;
        fseek(f, 0, SEEK_END);
        files[i].len = (uint32_t)ftell(f);
        fseek(f, 0, SEEK_SET);
        files[i].data = malloc(files[i].len);
        if (fread(files[i].data, 1, files[i].len, f) != files[i].len) exit(2);
        snprintf(files[i].key, sizeof files[i].key, "%s", key);
        files[i].builtin = builtin;
        files[i].used = 1;
        break;
    }
    fclose(f);
}
static file_t *find(const char *key) {
    for (int i = 0; i < 24; i++) if (files[i].used && !strcmp(files[i].key, key)) return &files[i];
    return NULL;
}
void tc_host_store_list(tc_store_item_fn item) {
    for (int i = 0; i < 24; i++)
        if (files[i].used) item(files[i].key, files[i].builtin, files[i].data, files[i].data[10] | files[i].data[11] << 8, files[i].len);
}
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) {
    file_t *f = find(key);
    if (!f || f->len > cap) return -1;
    memcpy(buf, f->data, f->len);
    return (int32_t)f->len;
}
static int store_puts;
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) { (void)key; (void)buf; (void)len; store_puts++; return -1; }
int tc_host_store_delete(const char *key) {
    file_t *f = find(key);
    if (!f || f->builtin) return -1;
    free(f->data);
    f->used = 0;
    return 0;
}
uint32_t tc_host_store_free(void) { return 123456; }
static int slot_for(int create) {
    for (int i = 0; i < 8; i++) if (slots[i].used && !strcmp(slots[i].id, tc_program_id())) return i;
    for (int i = 0; create && i < 8; i++)
        if (!slots[i].used) { slots[i].used = 1; snprintf(slots[i].id, sizeof slots[i].id, "%s", tc_program_id()); return i; }
    return -1;
}
void tc_host_save_load(uint8_t *buf, int len) { int i = slot_for(0); if (i < 0) memset(buf, 0, (size_t)len); else memcpy(buf, slots[i].img, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { int i = slot_for(1); CHECK(i >= 0); if (i >= 0) memcpy(slots[i].img, buf, (size_t)len); }
static const uint8_t dummy_cart[] = "not read by the C shell";
void tc_host_exit_to_shell(void) { CHECK_EQ(tc_run_shell(dummy_cart, sizeof dummy_cart), 0); }

static char drawn[4096];
static int bad;
static char bad_what[160];
static int clip_on, clip_x, clip_y, clip_w, clip_h;
static void outside(const char *what, int x, int y, int w, int h, const char *s) {
    int in_screen = x >= 0 && y >= 0 && w >= 0 && h >= 0 && x + w <= tc_width() && y + h <= tc_height();
    int apart = clip_on && (x + w <= clip_x || x >= clip_x + clip_w || y + h <= clip_y || y >= clip_y + clip_h);
    int in_clip = clip_on && x >= clip_x && y >= clip_y && x + w <= clip_x + clip_w && y + h <= clip_y + clip_h;
    if (apart || (clip_on ? in_clip : in_screen)) return;
    if (!bad++) snprintf(bad_what, sizeof bad_what, "%s %d,%d %dx%d on %dx%d: %.40s", what, x, y, w, h, tc_width(), tc_height(), s);
}
static void keep(const char *s) { size_t n = strlen(drawn); snprintf(drawn + n, sizeof drawn - n, "%s\n", s); }
void __real_tc_cls(int c);
void __wrap_tc_cls(int c) { drawn[0] = 0; clip_on = 0; __real_tc_cls(c); }
int __real_tc_text(const char *s, int x, int y);
int __wrap_tc_text(const char *s, int x, int y) { keep(s); outside("text", x, y, tc_text_width(s), tc_font_h(), s); return __real_tc_text(s, x, y); }
int __real_tc_textbox(const char *s, int len, int x, int y, int w, int align, int draw);
int __wrap_tc_textbox(const char *s, int len, int x, int y, int w, int align, int draw) {
    if (draw) { keep(s); outside("textbox", x, 0, w, 0, s); }
    return __real_tc_textbox(s, len, x, y, w, align, draw);
}
void __real_tc_rect(int x, int y, int w, int h);
void __wrap_tc_rect(int x, int y, int w, int h) { outside("rect", x, y, w, h, ""); __real_tc_rect(x, y, w, h); }
void __real_tc_rectfill(int x, int y, int w, int h);
void __wrap_tc_rectfill(int x, int y, int w, int h) { outside("rectfill", x, y, w, h, ""); __real_tc_rectfill(x, y, w, h); }
void __real_tc_hline(int x0, int x1, int y);
void __wrap_tc_hline(int x0, int x1, int y) { outside("hline", x0, y, x1 - x0 + 1, 1, ""); __real_tc_hline(x0, x1, y); }
void __real_tc_clip(int x, int y, int w, int h);
void __wrap_tc_clip(int x, int y, int w, int h) {
    clip_on = 0;
    outside("clip", x, y, w, h, "");
    clip_on = 1; clip_x = x; clip_y = y; clip_w = w; clip_h = h;
    __real_tc_clip(x, y, w, h);
}
void __real_tc_clip_reset(void);
void __wrap_tc_clip_reset(void) { clip_on = 0; __real_tc_clip_reset(); }
static int seen(const char *ru) { return strstr(drawn, tc_sys_tr(ru)) != NULL; }

static void frames(int n) { while (n-- > 0) tc_advance(clock_ms += 34); }
static void tap(uint32_t mask) { tc_set_buttons(mask); frames(1); tc_set_buttons(0); frames(1); }
static void taps(uint32_t mask, int n) { while (n-- > 0) tap(mask); }
static void boot(const tc_board *b, int kind) {
    tc_shell_force(kind);
    bad = 0;
    CHECK_EQ(tc_board_set(b), 0);
    CHECK_EQ(tc_run_shell(dummy_cart, sizeof dummy_cart), 0);
    frames(2);
    CHECK(tc_run_error() == NULL);
    CHECK(!strcmp(tc_program_id(), "launcher"));
}
static void to_top(void) {
    taps(TC_BTN_B, 2);
    for (int i = 0; i < 64 && !strstr(drawn, "\n1/"); i++) tap(TC_BTN_UP);
}
static void to_add(void) { to_top(); tap(TC_BTN_UP); }
static void leave_program(const char *id) {
    CHECK(!strcmp(tc_program_id(), id));
    CHECK(tc_run_error() == NULL);
    tc_request_exit();
    frames(2);
    CHECK(!strcmp(tc_program_id(), "launcher"));
}
#endif
