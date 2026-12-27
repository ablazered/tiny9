#include <stdlib.h>
#include <time.h>
#include "tc.h"
#include "run.h"
#include "store.h"
#include "cover.h"
#include "board_json.h"

/* Lua's setjmp/longjmp compiles to wasm exceptions with this tag. wasi-libc does not define the tag, so this statement defines it. */
__asm__(".globl __c_longjmp\n.tagtype __c_longjmp i32\n__c_longjmp:\n");

#include "tones.h"
#include "pic.h"
#define EXPORT(n) __attribute__((export_name(n)))
#define IMPORT(n) __attribute__((import_module("env"), import_name(n)))

IMPORT("js_save_load") void js_save_load(const char *id, uint8_t *buf, int len);
IMPORT("js_store_count") int js_store_count(void);                        /* Takes a snapshot of the store listing and returns its length */
IMPORT("js_store_item") int js_store_item(int i, char *key, uint8_t *header, uint32_t *out);   /* Returns 0 with out = {builtin, header_len, file_len}, or -1 to skip the item */
IMPORT("js_store_read") int js_store_read(const char *key, uint8_t *dst, uint32_t cap);
IMPORT("js_store_read_at") int js_store_read_at(const char *key, uint32_t off, uint8_t *dst, uint32_t len);
IMPORT("js_store_put") int js_store_put(const char *key, const uint8_t *src, uint32_t len);
IMPORT("js_store_put_from") int js_store_put_from(const char *key, uint32_t len);
IMPORT("js_install_read") int js_install_read(uint32_t off, uint8_t *dst, uint32_t len);
IMPORT("js_pick_file") void js_pick_file(void);
IMPORT("js_listen") void js_listen(void);
IMPORT("js_file_open") void js_file_open(const char *program_id);   /* Installs the picked file as a data cart of program_id. NULL drops the file. */
IMPORT("js_store_delete") int js_store_delete(const char *key);
IMPORT("js_store_free") uint32_t js_store_free(void);
IMPORT("js_save_store") void js_save_store(const char *id, const uint8_t *buf, int len);
IMPORT("js_volume_load") int js_volume_load(void);
IMPORT("js_volume_store") void js_volume_store(int v);
IMPORT("js_setting_load") int js_setting_load(const char *key, int max);
IMPORT("js_setting_store") void js_setting_store(const char *key, int v);
IMPORT("js_chip_load") int js_chip_load(void);                            /* 0 off, 1 show, 2 enforce, or -1 */
IMPORT("js_chip_store") void js_chip_store(int mode);
IMPORT("js_menu_hint") int js_menu_hint(void);
IMPORT("js_invert_load") int js_invert_load(void);
IMPORT("js_invert_store") void js_invert_store(int on);

enum { AUDIO_BUF_SAMPLES = 4096 };
static int16_t audio_buf[AUDIO_BUF_SAMPLES];
static int peak_seen;

void tc_host_save_load(uint8_t *buf, int len) { js_save_load(tc_program_id(), buf, len); }
void tc_host_save_store(const uint8_t *buf, int len) { js_save_store(tc_program_id(), buf, len); }

static uint8_t *shell_buf;
static uint32_t shell_len;
EXPORT("shell_alloc") uint8_t *wasm_shell_alloc(uint32_t n) {
    free(shell_buf);
    shell_len = n;
    return shell_buf = malloc(n ? n : 1);
}
EXPORT("shell_force") void wasm_shell_force(int kind) { tc_shell_force(kind); }   /* The page's ?shell=c|lua parameter. -1 selects the board's default. */
EXPORT("boot_shell") int wasm_boot_shell(void) { return shell_buf ? tc_run_shell(shell_buf, shell_len) : -1; }
void tc_host_exit_to_shell(void) { wasm_boot_shell(); }
/* Receiving carts by sound: the page calls rx_request, then copies 48 kHz samples into rx_buf(). */
enum { RX_CHUNK = 9600 };
static int16_t rx_samples[RX_CHUNK];
EXPORT("rx_request") void wasm_rx_request(void) { tc_shell_rx_request(); }
EXPORT("rx_buf") int16_t *wasm_rx_buf(void) { return rx_samples; }
EXPORT("rx_chunk") int wasm_rx_chunk(void) { return RX_CHUNK; }
EXPORT("rx_push") int wasm_rx_push(int n) {
    n = n < 0 ? 0 : n > RX_CHUNK ? RX_CHUNK : n;
    tc_chip_count_modem((uint32_t)n);
    return tc_shell_rx_push48(rx_samples, n);
}
EXPORT("rx_flush") int wasm_rx_flush(void) { return tc_shell_rx_flush(); }
EXPORT("rx_active") int wasm_rx_active(void) { return tc_shell_rx_active(); }
EXPORT("program_id") const char *wasm_program_id(void) { return tc_program_id(); }
int tc_host_volume_load(void) { return js_volume_load(); }
void tc_host_volume_store(int v) { js_volume_store(v); }
int tc_host_setting_load(const char *key, int max) { return js_setting_load(key, max); }
void tc_host_setting_store(const char *key, int v) { js_setting_store(key, v); }
int tc_host_chip_load(void) { return js_chip_load(); }
void tc_host_chip_store(int mode) { js_chip_store(mode); }
int tc_host_wasm_fast(int native) { return native || tc_chip_estimated() || tc_chip_mode() == TC_CHIP_OFF; }      /* A program compiled by the browser runs at native speed. The page does not show or keep the chip's speed for such a program. */
int tc_host_invert_load(void) { return js_invert_load(); }
void tc_host_invert_store(int on) { js_invert_store(on); }
/* Battery level in mV within the running board's range (board_num 12 and 13, on charger: 14). -1: no reading and no icon. */
int tc_host_menu_hint(void) { return js_menu_hint(); }
int tc_host_menu_key(void) { return 1; }                  /* The page has Esc, the menu button and the gamepad's Guide button, so START+SELECT belongs to the game */
static int battery_mv = -1;
int tc_host_battery_mv(void) { return battery_mv; }
EXPORT("battery_set") void wasm_battery_set(int mv) { battery_mv = mv; }
EXPORT("lang_get") int wasm_lang_get(void) { return tc_lang(); }
EXPORT("lang_set") void wasm_lang_set(int v) { tc_set_lang(v); }
EXPORT("tones") const uint32_t *wasm_tones(void) { return tc_tones_frame(); }
EXPORT("tones_debug") void wasm_tones_debug(int on) { tc_tones_debug(on); }
EXPORT("tones_get") int wasm_tones_get(void) { return tc_tones(); }
EXPORT("tones_set") void wasm_tones_set(int on) { tc_tones_set(on); }
EXPORT("chip_mode") int wasm_chip_mode(void) { return tc_chip_mode(); }
EXPORT("chip_fps") int wasm_chip_fps(void) { return tc_fps(); }
/* Microseconds of the last frame: 0 total, 1 Lua (with calls into C), 2 wasm3 (with host calls), 3 drawing, 4 audio, 5 modem */
EXPORT("chip_us") uint32_t wasm_chip_us(int part) {
    tc_chip_cost c = tc_chip_frame_cost();
    switch (part) {
    case 0: return c.total_us;
    case 1: return c.lua_us + c.ccall_us;
    case 2: return c.wasm_us + c.hostcall_us;
    case 3: return c.pixel_us + c.present_us + c.frame_us;
    case 4: return c.audio_us;
    default: return c.modem_us;
    }
}
/* A user JSON board is the last entry. Call board_select before the first program and board_switch during a program (restarts the program). */
static const tc_board *user_board;
static char user_error[200];
static const tc_board *board_at(int i) { return i < TC_CATALOG_COUNT ? &tc_catalog[i] : user_board; }
/* every file that includes the static catalog has its own copy, so a board is found by its id, not by its address */
static int board_index_of(const tc_board *b) {
    if (board_is_loaded(b)) return TC_CATALOG_COUNT;
    for (int i = 0; i < TC_CATALOG_COUNT; i++) { const char *x = tc_catalog[i].id, *y = b->id; while (*x && *x == *y) { x++; y++; } if (!*x && !*y) return i; }
    return 0;
}
EXPORT("board_count") int wasm_board_count(void) { return TC_CATALOG_COUNT + (user_board != NULL); }
EXPORT("color_ink") uint32_t wasm_color_ink(void) { return tc_color_ink(); }
EXPORT("color_paper") uint32_t wasm_color_paper(void) { return tc_color_paper(); }
EXPORT("color_count") int wasm_color_count(void) { return tc_color_count(); }
EXPORT("colors_get") int wasm_colors_get(void) { return tc_colors(); }
EXPORT("colors_set") void wasm_colors_set(int i) { tc_set_colors(i); }
EXPORT("color_name") const char *wasm_color_name(int i, int lang) { return tc_color_name(i, lang); }
EXPORT("color_entry") uint32_t wasm_color_entry(int i, int paper) { uint32_t ink, pap; tc_color_entry(i, &ink, &pap); return paper ? pap : ink; }
/* The way a game with colors becomes 1 bit ("Picture" in the menu of the console). -1: the program has drawn nothing with colors. */
EXPORT("pic_count") int wasm_pic_count(void) { return TC_PIC_MODES; }
EXPORT("pic_get") int wasm_pic_get(void) { return tc_pic_used() ? tc_pic_mode() : -1; }
EXPORT("pic_set") void wasm_pic_set(int mode) { tc_pic_mode_set(mode); }
EXPORT("pic_name") const char *wasm_pic_name(int mode) { return tc_pic_mode_name(mode, 1); }
EXPORT("board_index") int wasm_board_index(void) { return board_index_of(tc_board_now()); }
EXPORT("board_id") const char *wasm_board_id(int i) { return board_at(i)->id; }
EXPORT("board_name") const char *wasm_board_name(int i) { return board_at(i)->name; }
EXPORT("board_chip") const char *wasm_board_chip(int i) { return board_at(i)->chip; }
EXPORT("board_panel") const char *wasm_board_panel(int i) { return board_at(i)->panel; }
/* 0 width, 1 height, 2 full frame us on the panel bus (0: no bus), 3 ink 0xRRGGBB, 4 paper, 5 Lua heap, 6 code pool, 7 largest cart file, 8 store flash, 9 save size, 10 wasm, 11 modem, 12 battery full mV, 13 battery empty mV (0: not measured), 14 charger reading (0: none), 15 color panel */
EXPORT("board_num") uint32_t wasm_board_num(int i, int what) {
    const tc_board *b = board_at(i);
    switch (what) {
    case 0: return b->w;
    case 1: return b->h;
    case 2: return b->bus_hz ? (uint32_t)((uint64_t)b->panel_frame_bytes * b->bus_bits * 1000000u / b->bus_hz) : 0;
    case 3: return b->ink;
    case 4: return b->paper;
    case 5: return b->heap;
    case 6: return b->pool;
    case 7: return b->file_max;
    case 8: return b->store;
    case 9: return b->save;
    case 10: return b->wasm;
    case 12: return b->batt_full_mv;
    case 13: return b->batt_empty_mv;
    case 14: return b->batt_charging_mv;
    case 15: return b->color;
    default: return b->modem;
    }
}
EXPORT("board_select") int wasm_board_select(int i) { return i < 0 || i >= wasm_board_count() ? -1 : tc_board_set(board_at(i)); }
EXPORT("board_switch") int wasm_board_switch(int i) {
    tc_save_flush();
    if (wasm_board_select(i)) return -1;
    tc_restart_program();
    return 0;
}
/* The page copies JSON into board_user_alloc(n) and calls board_user_json. Returns the board index, or -1 with the reason in board_user_error. */
EXPORT("board_user_alloc") char *wasm_board_user_alloc(uint32_t n) { return malloc(n + 1); }
EXPORT("board_user_json") int wasm_board_user_json(char *text, uint32_t n, const char *id) {
    const tc_board *b = board_from_json(text, n, id && *id ? id : NULL, user_error, sizeof user_error);
    free(text);
    free((void *)id);                                                         /* allocated by the page with board_user_alloc, like text */
    if (!b) return -1;
    user_board = b;
    return TC_CATALOG_COUNT;
}
EXPORT("board_user_error") const char *wasm_board_user_error(void) { return user_error; }
EXPORT("save_flush") void wasm_save_flush(void) { tc_save_flush(); }

/* The prog_alloc block stays until the next prog_alloc: wasm3 keeps pointers into the module bytes while the program runs. */
static void *prog_buf;
EXPORT("prog_alloc") void *wasm_prog_alloc(uint32_t n) {
    void *next = malloc(n);
    if (!next) return NULL;
    free(prog_buf);
    return prog_buf = next;
}
static char id_buf[64];
EXPORT("id_buf") char *wasm_id_buf(void) { return id_buf; }
EXPORT("set_id") void wasm_set_id(void) { id_buf[sizeof id_buf - 1] = 0; tc_set_program_id(id_buf); }
void tc_host_store_list(tc_store_item_fn item) {
    static char key[TC_STORE_KEY_MAX + 1];
    static uint8_t header[TC_STORE_LIST_HDR_MAX];
    int n = js_store_count();
    for (int i = 0; i < n; i++) {
        uint32_t out[3];
        if (js_store_item(i, key, header, out) == 0) item(key, (int)out[0], header, out[1], out[2]);
    }
}
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap) { return js_store_read(key, buf, cap); }
int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) { return js_store_read_at(key, off, buf, len); }
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len) { return js_store_put(key, buf, len); }
int tc_host_store_put_from(const char *key, uint32_t len, tc_cart_read_fn rd, void *ctx) { (void)rd; (void)ctx; return js_store_put_from(key, len); }   /* rd is not used: the page has the bytes. */
int tc_host_store_delete(const char *key) { return js_store_delete(key); }
int tc_host_can_pick_file(void) { return 1; }
void tc_host_pick_file(void) { js_pick_file(); }
void tc_host_listen(void) { js_listen(); }
static char pick_id[256];
EXPORT("pick_id") char *wasm_pick_id(void) { return pick_id; }
EXPORT("file_offer") void wasm_file_offer(uint32_t size) { pick_id[sizeof pick_id - 1] = 0; tc_file_offer(pick_id, size); }
void tc_host_file_open(const char *program_id) { js_file_open(program_id); }
uint32_t tc_host_store_free(void) { return js_store_free(); }

/* The host copies the file into the install_alloc(n) block and calls install(n). install(n) frees the block. */
static uint8_t *install_buf;
EXPORT("install_alloc") uint8_t *wasm_install_alloc(uint32_t n) { free(install_buf); return install_buf = malloc(n ? n : 1); }
EXPORT("install") int wasm_install(uint32_t n) {
    int r = tc_cart_install(install_buf, n);
    free(install_buf);
    install_buf = NULL;
    return r;
}
/* A ranged cart is not loaded into engine memory. The host copies only the header to install_alloc. js_install_read reads the rest. */
static int32_t install_read(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) { (void)ctx; return js_install_read(off, dst, n) == 0 ? (int32_t)n : -1; }
EXPORT("install_ranged") int wasm_install_ranged(uint32_t header_len, uint32_t file_len) {
    int r = tc_cart_install_ranged(install_buf, header_len, file_len, install_read, NULL);
    free(install_buf);
    install_buf = NULL;
    return r;
}
static char key_buf[TC_STORE_KEY_MAX + 1];
EXPORT("key_buf") char *wasm_key_buf(void) { return key_buf; }
EXPORT("store_delete") int wasm_store_delete(void) { key_buf[TC_STORE_KEY_MAX] = 0; return tc_store_delete(key_buf); }
EXPORT("store_message") const char *wasm_store_message(void) { return tc_store_message(); }
EXPORT("store_scan") int wasm_store_scan(void) { return tc_store_scan(); }
EXPORT("store_key") const char *wasm_store_key(int i) { return tc_store_entry_at(i)->key; }
EXPORT("store_name") const char *wasm_store_name(int i) { return tc_store_entry_at(i)->name; }
EXPORT("store_target") const char *wasm_store_target(int i) { return tc_store_entry_at(i)->target; }
EXPORT("store_num") uint32_t wasm_store_num(int i, int what) {
    const tc_store_entry *e = tc_store_entry_at(i);
    return what == 0 ? e->type : what == 1 ? e->builtin : what == 2 ? e->version : e->file_len;
}
EXPORT("boot_cart") int wasm_boot_cart(const uint8_t *file, uint32_t n) { return tc_cart_launch(file, n); }
EXPORT("boot_lua") int wasm_boot_lua(const char *src, uint32_t n) { return tc_run_lua(src, n); }
EXPORT("boot_wasm") int wasm_boot_wasm(const uint8_t *bin, uint32_t n) { return tc_run_wasm(bin, n); }
EXPORT("error_text") const char *wasm_error_text(void) { return tc_run_error(); }
EXPORT("error_detail") const char *wasm_error_detail(void) { return tc_lua_error_detail(); }
EXPORT("advance") int wasm_advance(uint32_t now_ms) { return tc_advance(now_ms); }
EXPORT("idle") uint32_t wasm_idle(void) { return tc_idle(); }
uint64_t tc_host_now_us(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}
int64_t tc_host_unix_time(void) { return (int64_t)time(NULL); }
static int audio_latency_ms;
EXPORT("set_audio_latency") void wasm_set_audio_latency(int ms) { audio_latency_ms = ms; }
int tc_host_audio_latency_ms(void) { return audio_latency_ms; }
EXPORT("set_buttons") void wasm_set_buttons(uint32_t mask) { tc_set_buttons(mask); }
/* key is a code point or TC_KEY_*. */
EXPORT("kbd_active") int wasm_kbd_active(void) { return tc_kbd_active(); }
EXPORT("kbd_key") void wasm_kbd_key(uint32_t key) { tc_kbd_key(key); }
EXPORT("screen") const uint8_t *wasm_screen(void) { return tc_screen(); }

EXPORT("audio_pull") const int16_t *wasm_audio_pull(int n) {
    if (n < 0) n = 0;
    if (n > AUDIO_BUF_SAMPLES) n = AUDIO_BUF_SAMPLES;
    tc_audio_render(audio_buf, n);
    int p = tc_audio_peak();
    if (p > peak_seen) peak_seen = p;
    return audio_buf;
}

EXPORT("dbg") int wasm_dbg(int what) {
    switch (what) {
    case 5: return (int)tc_frame();
    case 7: return tc_volume();
    case 6: { int p = peak_seen; peak_seen = 0; return p; }
    default: return 0;
    }
}
