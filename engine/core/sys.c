#include "tc.h"
#include "algo_cost.h"
#include "gfx_cost.h"
#include "tc_state.h"
#include "run.h"
#include "hib.h"
#include "pic.h"
#include "gray.h"
#include "cols.h"

enum { MAX_CLAMP_MS = 250, MAX_CATCHUP = 5, STEP_UNITS = 1000 };
enum { MENU_HOLD_MS = 1000, BAR_FROM_MS = 300 };
enum { ITEM_CONTINUE, ITEM_RESTART, ITEM_SHELL, ITEM_SETTINGS, ITEM_HELP, ITEM_ABOUT, ITEM_OFF,
       ITEM_DIFFICULTY, ITEM_VOLUME, ITEM_MUSIC, ITEM_SFX, ITEM_INVERT, ITEM_BACKLIGHT, ITEM_PICTURE, ITEM_LANGUAGE, ITEM_CHIP, ITEM_HINTS, ITEM_COLORS,
#ifdef TC_TRUE_TONES
       ITEM_TONES,
#endif
       ITEMS };
enum { PAGE_MAIN, PAGE_SETTINGS };
enum { PEND_NONE, PEND_EXIT, PEND_RESTART, PEND_CALL, PEND_ITEM };

__attribute__((weak)) void tc_host_exit_to_shell(void) {}
__attribute__((weak)) int tc_host_menu_key(void) { return 0; }
__attribute__((weak)) int tc_host_volume_load(void) { return -1; }
__attribute__((weak)) void tc_host_volume_store(int v) { (void)v; }

/* Holding START+SELECT opens the menu only on a device without a MENU button and without a host menu key. */
static int menu_gesture(void) { return !tc_board_now()->has_menu_button && !tc_host_menu_key(); }

static const tc_program *prog;
static void (*sleep_fn)(void);
static TC_STATE int fps = 60;
static TC_STATE int updates_since_draw;
static int started;
static uint32_t last_ms, frame_no;
enum { IDLE_MARGIN_US = 1500 };     /* Idle work stops this long before the next frame, because a garbage collector step is not interrupted. */
static uint64_t idle_from_us;
static uint32_t idle_slack_us;
static uint32_t acc;
#include "arena.h"
#define screen (tc_arena_blocks()->screen)
static uint8_t *save_buf(void) { return tc_arena_blocks()->save; }
static int save_dirty;
static uint32_t save_dirty_ms;

static uint32_t run_gen;
static int pending;
static void (*deferred)(void);
static int hib_requested;
enum { NOTICE_S = 4 };
enum { NOTICE_OFF_REFUSED, NOTICE_SAVE_REFUSED };
static uint32_t notice_until;
static int notice;
static TC_STATE int place, place_staged;
#ifdef TC_TRUE_TONES
static int tones_shown;
#endif
static int menu_open, menu_toggle, menu_sel, menu_top, menu_page;
static int help_open, help_scroll, help_max, help_page;
static char prog_label[TC_MENU_SLOTS + 1][TC_MENU_LABEL + 1];
static int prog_mask[TC_MENU_SLOTS + 1];                        /* Buttons that do not choose the program line in this slot (bit mask: 1 left, 2 right, 16 A/START). */
static TC_STATE int item_slot, item_buttons, item_menu_sel, reopen_sel = -1;
int (*tc_menu_item_hook)(int slot, int buttons);
static TC_STATE int volume = 10, volume_loaded;
static tc_state_t saved;
static struct { int (*fn)(const void *, uint32_t); const void *p; uint32_t n; const tc_program *prog; } again;

/* Growth of the longest part of a split, in thousandths, as the second core also serves panel and audio: 1000 (free) to 2000 (never free). */
int tc_par_busy_permille(void) {
    const tc_board *b = tc_board_now();
    const uint32_t period = 1000000u / (uint32_t)(tc_fps() > 0 ? tc_fps() : 60);
    const uint32_t audio = b->audio_core ? (uint32_t)((uint64_t)period * TC_COST_AUDIO_IDLE_PERMILLE / 1000u) + tc_chip_frame_cost().audio_us : 0;
    const uint32_t busy = b->conv_us + audio;
    if (!busy) return 1000;
    const uint32_t free_us = busy >= period ? 0 : period - busy;
    return (int)(2000ull * period / (period + free_us));
}
__attribute__((weak)) void tc_host_parallel(tc_par_fn fn, void *ctx, int parts) { for (int i = 0; i < parts; i++) fn(ctx, i); }

static TC_STATE int par_max = TC_PAR_MAX;
void tc_par_set_max(int n) { par_max = n < 1 ? 1 : n > TC_PAR_MAX ? TC_PAR_MAX : n; }
int tc_par_parts(void) {
    int n = tc_board_now()->col_cores;
    return !(tc.plain || tc_on_gray()) || n < 1 ? 1 : n > par_max ? par_max : n;
}
int tc_par_stripes_ok(int cw, int x0) { return (cw == 1 || cw == 2 || cw == 4 || cw == 8) && x0 % cw == 0; }
void tc_par_run(tc_par_fn fn, void *ctx, int parts) { if (parts > 1) tc_host_parallel(fn, ctx, parts); else fn(ctx, 0); }
void tc_par_charge(const uint32_t *units, int parts) {
    uint32_t m = 0;
    for (int i = 0; i < parts; i++) if (units[i] > m) m = units[i];
    tc_chip_acc.pixels += parts > 1 ? (uint32_t)((uint64_t)m * TC_COST_PAR_PERMILLE * (uint32_t)tc_par_busy_permille() / 1000000u) + (uint32_t)TC_COST_PAR_JOIN : m;
}

__attribute__((weak)) int tc_host_chip_load(void) { return -1; }
__attribute__((weak)) void tc_host_chip_store(int mode) { (void)mode; }

enum { CHIP_CLOCK_UNITS = 60, CHIP_ASYNC_CAP = 8192 };   /* Chip clock: microseconds * 60, so a frame period at 60, 50 or 30 fps is an integer. */

static int chip_mode, chip_loaded;
static tc_chip_work upd, drw;
static uint32_t pend_audio, pend_rendered, pend_modem; /* Audio and modem work done by the host. Frames are charged for this work at the rendering rate of the chip. */
static tc_chip_work last_counts;
static tc_chip_cost last_cost;
static int64_t chip_vnow, chip_free, chip_next, chip_start;

uint32_t tc_chip_coeff_ns(int kind) { return kind >= 0 && kind < TC_CHIP_KINDS ? tc_board_now()->ns[kind] : 0; }
const char *tc_chip_profile(void) { return tc_board_now()->chip; }
#include "chip_panel.inc"
tc_chip_cost tc_chip_frame_cost(void) { return last_cost; }
tc_chip_work tc_chip_frame_counts(void) { return last_counts; }
static int same_name(const char *a, const char *b) {
    for (; *a && *b; a++, b++) if ((*a | 0x20) != *b) return 0;
    return !*a && !*b;
}
static int chip_machine_code;
void tc_chip_machine_code(int on) { chip_machine_code = on; }
int tc_chip_estimated(void) { return chip_machine_code && same_name(tc_board_now()->chip, "esp32s3"); }
static int chip_unmetered;
void tc_chip_unmetered(int kind) { chip_unmetered = kind; }
int tc_chip_unmetered_kind(void) { return chip_unmetered; }
void tc_chip_count_modem(uint32_t samples) { tc_chip_acc.modem_samples += samples; }

static void chip_resync(void) { chip_free = chip_next = chip_vnow; }

void tc_chip_set_mode(int mode) {
    chip_mode = mode < TC_CHIP_OFF ? TC_CHIP_OFF : mode > TC_CHIP_ENFORCE ? TC_CHIP_ENFORCE : mode;
    chip_loaded = 1;
    tc_host_chip_store(chip_mode);
    chip_resync();
}

static void chip_load_once(void) {
    if (chip_loaded) return;
    chip_loaded = 1;
    int m = tc_host_chip_load();
    if (m >= TC_CHIP_OFF && m <= TC_CHIP_ENFORCE) chip_mode = m;
}
int tc_chip_mode(void) { chip_load_once(); return chip_mode; }

static uint32_t cap_add(uint32_t pend, uint32_t add, uint32_t cap) { return pend + add > cap ? cap : pend + add; }

static void chip_fold_algo(void) {
    uint64_t sum = (uint64_t)tc_chip_acc.pixels + tc_algo_work;
    tc_chip_acc.pixels = sum > UINT32_MAX ? UINT32_MAX : (uint32_t)sum;
    tc_algo_work = 0;
}

static void chip_fold(void) {
    pend_audio = cap_add(pend_audio, tc_chip_acc.audio_samples, 16 * CHIP_ASYNC_CAP);
    pend_rendered = cap_add(pend_rendered, tc_chip_acc.audio_rendered, CHIP_ASYNC_CAP);
    pend_modem = cap_add(pend_modem, tc_chip_acc.modem_samples, CHIP_ASYNC_CAP);
    tc_chip_acc.audio_samples = tc_chip_acc.audio_rendered = tc_chip_acc.modem_samples = 0;
}

static void chip_begin(void) {
    chip_fold();
    tc_chip_acc.lua_ops = tc_chip_acc.wasm_ops = tc_chip_acc.pixels = tc_chip_acc.present_bytes = tc_chip_acc.ccalls = tc_chip_acc.hostcalls = 0;
    tc_algo_work = 0;
}

static uint32_t take(uint32_t *pend, uint32_t per_frame) {
    uint32_t n = *pend < per_frame ? *pend : per_frame;
    *pend -= n;
    return n;
}

static uint32_t price(uint32_t units, int kind) {
    return (uint32_t)(((uint64_t)units * tc_board_now()->ns[kind] + 500) / 1000);
}

static void chip_end_frame(void) {
    chip_fold_algo();
    chip_fold();
    drw = tc_chip_acc;
    last_counts.lua_ops = upd.lua_ops + drw.lua_ops;
    last_counts.wasm_ops = upd.wasm_ops + drw.wasm_ops;
    last_counts.pixels = upd.pixels + drw.pixels;
    last_counts.present_bytes = upd.present_bytes + drw.present_bytes;
    last_counts.ccalls = upd.ccalls + drw.ccalls;
    last_counts.hostcalls = upd.hostcalls + drw.hostcalls;
    uint32_t before = pend_rendered, r = take(&pend_rendered, (uint32_t)(TC_SAMPLE_RATE + fps / 2) / (uint32_t)fps);
    last_counts.audio_rendered = r;
    last_counts.audio_samples = take(&pend_audio, before ? (uint32_t)((uint64_t)pend_audio * r / before) : 0);
    last_counts.modem_samples = take(&pend_modem, 48000u / (uint32_t)fps);
    tc_chip_cost c = {
        .lua_us = price(last_counts.lua_ops, TC_CHIP_LUA), .wasm_us = tc_chip_estimated() ? (uint32_t)(((uint64_t)last_counts.wasm_ops * TC_COST_NATIVE_OP_NS + 500) / 1000) : price(last_counts.wasm_ops, TC_CHIP_WASM),
        .pixel_us = price(last_counts.pixels, TC_CHIP_PIXEL), .present_us = price(last_counts.present_bytes, TC_CHIP_PRESENT),
        .audio_us = price(last_counts.audio_samples, TC_CHIP_AUDIO), .modem_us = price(last_counts.modem_samples, TC_CHIP_MODEM),
        .frame_us = price(1, TC_CHIP_FRAME), .ccall_us = price(last_counts.ccalls, TC_CHIP_CCALL), .hostcall_us = price(last_counts.hostcalls, TC_CHIP_HOSTCALL),
    };
    c.panel_us = panel_us(screen);
    c.total_us = c.lua_us + c.wasm_us + c.pixel_us + c.present_us + (tc_board_now()->audio_core ? 0 : c.audio_us) + c.modem_us + c.frame_us + c.ccall_us + c.hostcall_us;
    if (tc_board_now()->audio_core && c.audio_us) c.total_us += (uint32_t)((uint64_t)c.total_us * TC_COST_AUDIO_BUS_PERMILLE / 1000u);   /* The audio task on the other core slows this core through the shared PSRAM bus. */
    c.period_us = tc_board_now()->panel_dma ? (c.panel_us > c.total_us ? c.panel_us : c.total_us) : c.total_us + c.panel_us;
    last_cost = c;
}

static void chip_clock(int first, uint32_t el_ms) {
    if (first) chip_vnow = chip_free = chip_next = 0;
    else chip_vnow += (int64_t)el_ms * 1000 * CHIP_CLOCK_UNITS;
}

static int chip_due(void) {
    chip_start = chip_free > chip_next ? chip_free : chip_next;
    return chip_start <= chip_vnow;
}

static void chip_frame_done(void) {
    chip_free = chip_start + (int64_t)last_cost.period_us * CHIP_CLOCK_UNITS;
    chip_next = chip_start + 1000000LL * CHIP_CLOCK_UNITS / fps;
}

static void chip_drop_backlog(void) { if (chip_next < chip_vnow) chip_next = chip_vnow; }
/* Color inversion at the output: the program setting XOR the user setting. The frame buffer is not changed. */

__attribute__((weak)) int tc_host_invert_load(void) { return -1; }
__attribute__((weak)) void tc_host_invert_store(int on) { (void)on; }

static int prog_invert, user_invert, invert_loaded;

int tc_invert(int mode) { return prog_invert = mode < 0 ? !prog_invert : mode != 0; }
int tc_user_invert(void) { return user_invert; }
int tc_output_inverted(void) { return prog_invert ^ user_invert; }

static void invert_set_user(int on) {
    invert_loaded = 1;
    user_invert = on != 0;
    tc_host_invert_store(user_invert);
}

static int invert_menu_step(int sel, uint32_t buttons) {
    if (sel != ITEM_INVERT || !(buttons & (TC_BTN_LEFT | TC_BTN_RIGHT | TC_BTN_A | TC_BTN_START))) return 0;
    invert_set_user(!user_invert);
    return 1;
}

void tc_set_user_invert(int on) {
    invert_set_user(on);
    tc_present(screen);
}

static void invert_run_start(void) {
    prog_invert = 0;
    if (invert_loaded) return;
    invert_loaded = 1;
    int v = tc_host_invert_load();
    if (v == 0 || v == 1) user_invert = v;
}
#include "lang_pack.inc"
#include "lang.inc"
#if TC_RECEIVE_SCREEN
#include "qr.inc"
#endif
#include "help.inc"
#include "board.h"

static const char *const BUILT_IN[] = {
    "sound",
    "music",
    "save",
    "algo",
    "sheet",
    "array",
    "fx",
    "data",
};
enum { BUILT_IN_ALL = sizeof BUILT_IN / sizeof BUILT_IN[0], BUILT_IN_WASM = 4 };      /* The first BUILT_IN_WASM parts are also available to WASM programs. */


static int has_part(const char *name, int n) {
    if (!name) return 0;
    for (int i = 0; i < n; i++)
        if (same_name(name, BUILT_IN[i])) return 1;
    return 0;
}
int tc_has(const char *name) { return has_part(name, BUILT_IN_ALL); }
static int program_fast;
void tc_program_fast(int on) { program_fast = on; }
int tc_has_wasm(const char *name) { return has_part(name, BUILT_IN_WASM) || (program_fast && name && same_name(name, "fast")); }
#if TC_RECEIVE_SCREEN
#include "receive.inc"
#endif
#include "colors.inc"
#include "backlight.inc"
#include "hints.inc"
#include "chords.inc"
static void kbd_run_start(void);
static const uint8_t item_text[ITEMS] = { S_CONTINUE, S_RESTART, S_SHELL, S_SETTINGS, S_HOWTO, S_ABOUT, S_TURN_OFF, S_DIFFICULTY, S_VOLUME, S_MUSIC, S_SFX, S_INVERT, S_BACKLIGHT, S_CH_PICTURE, S_LANGUAGE, S_CHIP, S_HINTS, S_COLORS };

void tc_run(const tc_program *p) {
    prog = p;
    tc_gray_stop();
    sleep_fn = NULL;
    again.fn = NULL;
    again.prog = p;
    run_gen++;
    place = place_staged;
    place_staged = TC_PLACE_GAME;
    menu_open = menu_toggle = 0;
    kbd_run_start();
    pending = PEND_NONE;
    tc_audio_pause(0);
    if (!volume_loaded) {
        volume_loaded = 1;
        int v = tc_host_volume_load();
        if (v >= 0 && v <= 10) volume = v;
        tc_audio_set_gain(volume);
    }
    settings_run_start();
    hints_run_start();
    menu_hint_run_start();
    battery_run_start();
    chip_load_once();
    invert_run_start();
    tc_pic_run_start();
#ifdef TC_TRUE_TONES
    tc_tones_load();
    tones_shown = 0;
#endif
    chord_run_start();
    fps = 60;
    updates_since_draw = 0;
    started = 0;
    acc = 0;
    notice_until = notice_until > frame_no ? notice_until - frame_no : 0;
    frame_no = 0;
    tc_audio_reset();
    tc_input_set_used(0);
    tc_srand(tc_host_entropy());
    tc_save_flush();                    /* Write the pending save of the previous program under its own id before the save of the new program is read. */
    memset(save_buf(), 0, (size_t)tc_save_size());
    tc_host_save_load(save_buf(), tc_save_size());
    if (p && p->init) p->init();
}

void tc_place_stage(int p) { place_staged = p; }

void tc_restart_note(int (*fn)(const void *, uint32_t), const void *p, uint32_t n) {
    again.fn = fn;
    again.p = p;
    again.n = n;
}

int tc_set_fps(int f) {
    if (f < TC_FPS_MIN || f > TC_FPS_MAX) return -1;
    fps = f;
    return 0;
}

int tc_fps(void) { return fps; }

int tc_late(void) { return updates_since_draw; }

/* Host time in seconds since 1970. 0 means that there is no clock. */
__attribute__((weak)) int64_t tc_host_unix_time(void) { return 0; }
int tc_clock(void) {
    int64_t t = tc_host_unix_time();
    return t < 0 ? 0 : t > INT32_MAX ? INT32_MAX : (int)t;
}

int tc_volume(void) { return volume; }

void tc_set_volume(int v) {
    volume = v < 0 ? 0 : v > 10 ? 10 : v;
    volume_loaded = 1;
    tc_audio_set_gain(volume);
    tc_host_volume_store(volume);
}

__attribute__((weak)) int tc_host_can_hibernate(void) { return 0; }
__attribute__((weak)) int tc_host_can_receive(void) { return 0; }
__attribute__((weak)) void tc_host_receive_open(void) {}
__attribute__((weak)) int tc_host_can_listen(void) { return 1; }
__attribute__((weak)) void tc_host_listen(void) {}
void tc_run_sleep(void (*fn)(void)) { sleep_fn = fn; }
void tc_hibernate_request(void) { hib_requested = 1; }
static void notice_show(int which) { notice = which; notice_until = frame_no + (uint32_t)(NOTICE_S * fps) + 1; }
void tc_hibernate_refused(void) { notice_show(NOTICE_OFF_REFUSED); }
void tc_save_refused(void) { notice_show(NOTICE_SAVE_REFUSED); }
int tc_hibernate_requested(void) {
    const int r = hib_requested;
    hib_requested = 0;
    if (r && sleep_fn) sleep_fn();      /* The program frees data that can be rebuilt. The host takes the snapshot next, with the runtime alive. */
    return r;
}
void tc_request_exit(void) { pending = PEND_EXIT; }
void tc_defer(void (*fn)(void)) { deferred = fn; pending = PEND_CALL; }
void tc_host_menu_request(void) { menu_toggle ^= 1; }

void tc_menu_item(int slot, const char *label, int mask) {
    if (slot < 1 || slot > TC_MENU_SLOTS) return;
    prog_mask[slot] = mask;
    memset(prog_label[slot], 0, sizeof prog_label[slot]);
    if (label) memcpy(prog_label[slot], label, (size_t)(slen(label) <= TC_MENU_LABEL ? slen(label) : tc_utf8_cut(label, TC_MENU_LABEL)));
}

void tc_menu_clear(void) { memset(prog_label, 0, sizeof prog_label); memset(prog_mask, 0, sizeof prog_mask); }

static int prog_slot(int nth) {
    for (int s = 1; s <= TC_MENU_SLOTS; s++) if (prog_label[s][0] && nth-- == 0) return s;
    return 0;
}

/* Called between frames only. */
static void run_pending(void) {
    int what = pending;
    pending = PEND_NONE;
    tc_save_flush();
    if (what == PEND_EXIT) tc_host_exit_to_shell();
    else if (what == PEND_CALL) deferred();
    else if (what == PEND_ITEM) {
        if (tc_menu_item_hook && tc_menu_item_hook(item_slot, item_buttons)) { menu_toggle = 1; reopen_sel = item_menu_sel; }
    }
    else if (what == PEND_RESTART) {
        if (again.fn) again.fn(again.p, again.n);
        else tc_run(again.prog);
    }
}

typedef struct { int s, row, pw, ph, px, py, big, items, vis; } menu_box;

static int prog_lines(void) {
    int n = 0;
    for (int s = 1; s <= TC_MENU_SLOTS; s++) n += prog_label[s][0] != 0;
    return n;
}

/* The line at menu position i: an ITEM_* id, or ITEMS + n for program line n. Turn off is always last. */
static int line_id(int i) {
    const int prog = menu_page == PAGE_MAIN ? prog_lines() : 0, top = sys_items() - (menu_page == PAGE_MAIN && tc_host_can_hibernate());
    return i < top ? item_id(i) : i < top + prog ? ITEMS + i - top : item_id(i - prog);
}

static menu_box menu_geometry(void) {
    int w = tc_width(), h = tc_height();
    menu_box m;
    m.big = w >= 320 && h >= 200;
    m.s = m.big ? 2 : 1;
    int pad = m.big ? 28 : 4, row = m.big ? 24 : h >= 160 ? 16 : 10, min_row = m.big ? 18 : h >= 160 ? 12 : 10;
    int room = h - (m.big ? 16 : 0);
    m.items = sys_items() + (menu_page == PAGE_MAIN ? prog_lines() : 0);
    m.vis = m.items < (room - pad) / min_row ? m.items : (room - pad) / min_row;
    m.row = row;
    if (m.vis * row + pad > room) m.row = (room - pad) / m.vis;
    m.ph = m.vis * m.row + pad;
    m.pw = m.big ? 340 : w - (w >= 160 ? 16 : 0);
    m.px = (w - m.pw) / 2;
    m.py = (h - m.ph) / 2;
    return m;
}

static void menu_follow(const menu_box *m) {
    if (menu_sel < menu_top) menu_top = menu_sel;
    if (menu_sel >= menu_top + m->vis) menu_top = menu_sel - m->vis + 1;
}

static void game_restore(void) {
    tc = saved;
    memcpy(tc.fb, tc_arena_blocks()->fb_saved, (size_t)tc_phys_bytes());
}
static void menu_frame(void) {
    game_restore();
    tc_present_flip(screen, 0);                 /* 0: no progress bar. The present call of the menu inverts the whole screen once. */
    chrome_paint(screen, 0);
    tc_set_screen_phys();
    memcpy(tc.fb, screen, (size_t)tc_phys_bytes());
}

static void menu_enter(void) {
    menu_open = 1;
    menu_sel = reopen_sel >= 0 ? reopen_sel : 0;
    reopen_sel = -1;
    menu_top = 0;
    menu_page = PAGE_MAIN;
    help_open = about_open = 0;
    tc_save_flush();
    battery_poll();
    saved = tc;
    memcpy(tc_arena_blocks()->fb_saved, tc.fb, (size_t)tc_phys_bytes());
    menu_frame();
    menu_box m = menu_geometry();
    menu_follow(&m);
    tc_audio_pause(1);
    tc_input_menu_begin();
}

static void menu_close(uint32_t now_ms) {
    menu_open = 0;
    game_restore();
    tc_present(screen);
    chrome_paint(screen, tc_output_inverted() ? 0xFF : 0x00);
    tc_audio_pause(0);
    tc_input_swallow();
    diff_menu_closed();
    acc = 0;
    chip_resync();
    last_ms = now_ms;
}

#include "kbd.inc"

static void menu_paint(void);

static void menu_draw(void) {
    int dither = tc.dither, mode = tc.drawmode, step = tc.text_step, icons = tc.icons;
    tc_surface_end();
    tc_modes(16, TC_DRAW_INK);
    tc.text_step = tc.icons = 0;
    menu_paint();
    tc_modes(dither, mode);
    tc.text_step = step;
    tc.icons = icons;
}

#ifdef TC_TRUE_TONES
static const char *tones_label(void);
static int tones_on;
#endif
static const char *item_label(int id, int full) {
#ifdef TC_TRUE_TONES
    if (id == ITEM_TONES) return tones_label();
#endif
    return tr(item_text[id], full);
}

static const char *row_value(int id, int full, char *buf) {
    static const uint8_t chip_text[] = { S_OFF, S_ON, S_CHIP_ENFORCE };
    if (id == ITEM_CHIP) return tr(chip_text[chip_mode], full);
    if (id == ITEM_INVERT) return tr(user_invert ? S_ON : S_OFF, full);
    if (id == ITEM_HINTS) return tr(hints_on ? S_ON : S_OFF, full);
#ifdef TC_TRUE_TONES
    if (id == ITEM_TONES) return tr(tones_on ? S_ON : S_OFF, full);
#endif
    if (id == ITEM_COLORS) return tc_color_name(color_sel, lang);
    if (id == ITEM_SETTINGS) return "\xe2\x96\xba";
    return settings_value(id, buf);
}

static void menu_paint(void) {
    if (help_open) {
        help_max = tc_help_draw(tc_help_running(), help_scroll, &help_page);
        if (help_scroll > help_max) help_scroll = help_max;
        tc_present(screen);
        return;
    }
    if (about_open) {
        about_paint();
        tc_present(screen);
        return;
    }
    menu_box m = menu_geometry();
    int in = m.big ? 14 : 3, top = m.big ? 12 : 2;
    tc_color(0);
    tc_rectfill(m.px, m.py, m.pw, m.ph);
    tc_color(1);
    tc_rect(m.px, m.py, m.pw, m.ph);
    if (m.big) tc_rect(m.px + 2, m.py + 2, m.pw - 4, m.ph - 4);
    int rx = m.px + m.pw - in - (m.vis < m.items ? 6 * m.s : 0);
    for (int k = 0; k < m.vis; k++) {
        int i = menu_top + k;
        int y = m.py + top + k * m.row;
        tc_color(1);
        if (i == menu_sel) tc_rectfill(m.px + (m.big ? 6 : 1), y - (m.big && m.row >= 24 ? 2 : 0), m.pw - (m.big ? 12 : 2), m.big ? (m.row >= 24 ? 22 : m.row - 1) : m.row);
        tc_color(i != menu_sel);
        const int line = line_id(i), sys = line < ITEMS, id = sys ? line : -1;
        char vbuf[TC_DIFF_NAME_MAX + 1];
        char own[TC_MENU_LABEL + 4];
        const int room = rx - m.px - in, gap = tc_text_width(" ");
        if (!sys) tc_text_fit(prog_label[prog_slot(line - ITEMS)], room / m.s, own, sizeof own);
        const char *label = sys ? item_label(id, 1) : own, *v = row_value(id, 1, vbuf);
        int vs = m.s;
        if ((tc_text_width(label) + (v ? gap + tc_text_width(v) : 0)) * m.s > room) {
            if (m.big) vs = 1;
            else if (sys) { label = item_label(id, 0); v = row_value(id, 0, vbuf); }
        }
        tc_text_scaled(label, m.px + in, y, m.s, m.s);
        if (v) tc_text_scaled(v, rx - tc_text_width(v) * vs, y + (vs < m.s ? (m.row - 10) / 2 - 1 : 0), vs, vs);
        if (id == ITEM_DIFFICULTY && diff_next) {
            const char *t = tr(S_NEXT_GAME, m.big);
            int vx = rx - tc_text_width(v) * m.s - (m.big ? 8 : tc_text_width(" "));
            tc_text_scaled(t, vx - tc_text_width(t), y + (m.big ? (m.row - 10) / 2 - 1 : 0), 1, 1);
        }
        if (k == 0 && menu_top > 0) tc_text_scaled("\xe2\x96\xb2", m.px + m.pw - in - 6 * m.s, y, m.s, m.s);
        if (k == m.vis - 1 && menu_top + m.vis < m.items) tc_text_scaled("\xe2\x96\xbc", m.px + m.pw - in - 6 * m.s, y, m.s, m.s);
    }
    if (menu_page == PAGE_MAIN && battery_level() >= 0) {
        tc_color(0);
        tc_rectfill(tc_width() - BATT_ICON_W - 2, 0, BATT_ICON_W + 2, BATT_ICON_H + 2);
        battery_icon(tc_width() - BATT_ICON_W - 1, 1, battery_level(), 0);
    }
    tc_present(screen);
}

static int help_step(uint32_t b) {
    int to = help_scroll + ((b & TC_BTN_DOWN) ? 1 : 0) - ((b & TC_BTN_UP) ? 1 : 0) + ((b & TC_BTN_RIGHT) ? help_page : 0) - ((b & TC_BTN_LEFT) ? help_page : 0);
    to = to < 0 ? 0 : to > help_max ? help_max : to;
    if (b & (TC_BTN_A | TC_BTN_B | TC_BTN_START)) { help_open = 0; menu_frame(); return 1; }
    int changed = to != help_scroll;
    help_scroll = to;
    return changed;
}

static int about_step(uint32_t b) {
    if (b & (TC_BTN_A | TC_BTN_B | TC_BTN_START)) { about_open = 0; menu_frame(); return 1; }
    int page = (about_page + ((b & TC_BTN_RIGHT) ? 1 : 0) + ((b & TC_BTN_LEFT) ? ABOUT_PAGES - 1 : 0)) % ABOUT_PAGES;
    int to = page != about_page ? 0 : about_scroll + ((b & TC_BTN_DOWN) ? 1 : 0) - ((b & TC_BTN_UP) ? 1 : 0);
    to = to < 0 ? 0 : to > about_max ? about_max : to;
    int changed = page != about_page || to != about_scroll;
    about_page = page;
    about_scroll = to;
    return changed;
}

static void menu_goto(int page, int item) {
    menu_page = page;
    menu_sel = menu_top = 0;
    for (int i = 0; i < sys_items(); i++) if (item_id(i) == item) menu_sel = i;
}

static int menu_step(uint32_t now_ms, int toggle) {
    uint32_t b = tc_input_menu_pressed();
    int shown = 0;
    if ((help_open || about_open) && !toggle) {
        shown = help_open ? help_step(b) : about_step(b);
        if (shown) menu_draw();
        return shown;
    }
    menu_box box = menu_geometry();
    int act = -1, n = box.items;
    if (toggle) act = ITEM_CONTINUE;
    else if (b & TC_BTN_B) {
        if (menu_page == PAGE_SETTINGS) { menu_goto(PAGE_MAIN, ITEM_SETTINGS); shown = 1; }
        else { act = ITEM_CONTINUE; toggle = 1; }
    }
    if (b & TC_BTN_UP) { menu_sel = (menu_sel + n - 1) % n; shown = 1; }
    if (b & TC_BTN_DOWN) { menu_sel = (menu_sel + 1) % n; shown = 1; }
    int sel = line_id(menu_sel) < ITEMS ? line_id(menu_sel) : -1;
    shown |= settings_menu_step(sel, b);
    if (sel == ITEM_CHIP && (b & (TC_BTN_LEFT | TC_BTN_RIGHT | TC_BTN_A | TC_BTN_START))) {
        tc_chip_set_mode((chip_mode + ((b & TC_BTN_LEFT) ? TC_CHIP_ENFORCE : 1)) % (TC_CHIP_ENFORCE + 1));
        shown = 1;
    }
    shown |= invert_menu_step(sel, b);
    if (b & (TC_BTN_A | TC_BTN_START)) act = menu_sel;
    if (sel < 0 && (b & (TC_BTN_A | TC_BTN_START | TC_BTN_LEFT | TC_BTN_RIGHT))) {   /* Program lines also receive left and right, because menuitem callbacks read these buttons. */
        act = menu_sel;
        item_menu_sel = menu_sel;
        item_slot = prog_slot(line_id(menu_sel) - ITEMS);
        item_buttons = (b & TC_BTN_LEFT ? 1 : 0) | (b & TC_BTN_RIGHT ? 2 : 0) | (b & (TC_BTN_A | TC_BTN_START) ? 16 : 0);
        if (item_buttons & prog_mask[item_slot]) act = -1;
    }
    if (act >= 0 && !toggle) act = line_id(act);
    if (act == ITEM_HELP) { help_open = 1; help_scroll = 0; menu_draw(); return 1; }
    if (act == ITEM_ABOUT) { about_open = 1; about_page = about_scroll = 0; menu_draw(); return 1; }
    if (act == ITEM_SETTINGS) { menu_goto(PAGE_SETTINGS, ITEM_DIFFICULTY); act = -1; shown = 1; box = menu_geometry(); }
    if (act >= ITEM_DIFFICULTY && act < ITEMS) act = -1;
    if (act >= 0) {
        menu_close(now_ms);
        if (act == ITEM_OFF) hib_requested = 1;
        pending = act == ITEM_RESTART ? PEND_RESTART : act == ITEM_SHELL ? PEND_EXIT : act >= ITEMS ? PEND_ITEM : PEND_NONE;
        return 1;
    }
    if (shown) { box = menu_geometry(); menu_follow(&box); menu_draw(); }
    return shown;
}

static void draw_bar(int held_ms) {
    enum { BH = 8 };
    int bw = tc_phys_w() - 20 < 100 ? tc_phys_w() - 20 : 100, bx = (tc_phys_w() - bw) / 2, by = tc_phys_h() - 14 < 0 ? 0 : tc_phys_h() - 14;
    int flip = tc_output_inverted();
    int fill = (held_ms - BAR_FROM_MS) * (bw - 4) / (MENU_HOLD_MS - BAR_FROM_MS);
    for (int y = 0; y < BH && by + y < tc_phys_h(); y++)
        for (int x = 0; x < bw; x++) {
            int ink = x < 1 || y < 1 || x >= bw - 1 || y >= BH - 1 || (x >= 2 && x < 2 + fill && y >= 2 && y < BH - 2);
            int px = bx + x;
            uint8_t *byte = &screen[(by + y) * tc_phys_stride() + (px >> 3)], bit = (uint8_t)(0x80 >> (px & 7));
            *byte = (ink ^ flip) ? (uint8_t)(*byte | bit) : (uint8_t)(*byte & ~bit);
        }
}

#include "tones.inc"

static void run_update(void) {
    chip_begin();
    tc_input_latch();
    hints_after_latch();
    battery_update();
    tc_audio_pump();
    updates_since_draw++;
    if (prog->update) prog->update();
    tc_gray_show();
    frame_no++;
    chip_fold_algo();
    upd = tc_chip_acc;
}

static void run_draw(void) {
    chip_begin();
    if (prog->draw) prog->draw();
    tc_gray_show();
    updates_since_draw = 0;
    tc_present(screen);
#ifdef TC_TRUE_TONES
    if (tc.over) tones_present(tc_output_inverted() ? 0xFF : 0x00); else
#endif
    chrome_paint(screen, tc_output_inverted() ? 0xFF : 0x00);
    chip_end_frame();
}

int tc_advance(uint32_t now_ms) {
    if (!prog) return 0;
    if (backlight_poll(now_ms)) {               /* The key press that wakes the backlight is ignored. */
        menu_toggle = 0;
        tc_input_menu_cancel();
        if (menu_open || kbd_state == KBD_OPEN) tc_input_menu_pressed();
        else tc_input_swallow();
    }
    int toggle = menu_toggle;
    menu_toggle = 0;
    if (kbd_state == KBD_OPEN) {
        int shown = kbd_step(now_ms, toggle);
        run_pending();
        return shown;
    }
    if (menu_open) {
        int shown = menu_step(now_ms, toggle);
        run_pending();
        return shown;
    }
    int chord = menu_gesture() ? tc_input_chord_ms(now_ms) : -1;
    if (toggle || chord >= MENU_HOLD_MS) {
        menu_enter();
        menu_draw();
        return 1;
    }
    chords_poll(now_ms);
    int first = !started, enforce = chip_mode == TC_CHIP_ENFORCE && !chip_unmetered;
    uint32_t el = 0;
    if (first) {
        started = 1;
        acc = STEP_UNITS;
    } else {
        int32_t d = (int32_t)(now_ms - last_ms);
        el = d < 0 ? 0 : (uint32_t)d;
        if (el > MAX_CLAMP_MS) el = MAX_CLAMP_MS;
        acc += el * (uint32_t)fps;
    }
    last_ms = now_ms;
    if (save_dirty && now_ms - save_dirty_ms >= TC_SAVE_FLUSH_MS) tc_save_flush();
    if (enforce) chip_clock(first, el);
    int n = 0, drawn = 0;
    while (n < MAX_CATCHUP && pending == PEND_NONE && kbd_state != KBD_PENDING && (enforce ? chip_due() : acc >= STEP_UNITS)) {
        if (!enforce) acc -= STEP_UNITS;
        run_update();
        n++;
        if (!enforce) {
            drawn = 0;                      /* While catching up, draw after every second update, so that at most one frame in a row is skipped. */
            if (n % 2 == 0 && pending == PEND_NONE) { run_draw(); drawn = 1; }
            continue;
        }
        drawn = pending == PEND_NONE;
        if (drawn) run_draw();
        chip_frame_done();
    }
    if (enforce) {
        if (n == MAX_CATCHUP) chip_drop_backlog();
    } else {
        acc %= STEP_UNITS;
    }
    diff_after_updates();
    if (pending != PEND_NONE) {
        uint32_t gen = run_gen;
        run_pending();
        if (gen != run_gen) return n;
    }
    if (n) {
        if (!drawn) run_draw();
        if (chord >= BAR_FROM_MS) draw_bar(chord);
    }
    if (kbd_state == KBD_PENDING && pending == PEND_NONE) {     /* After a kbd_open call, draw the frame of that call first, then open the keyboard over the frame. */
        kbd_enter();
        return n ? n : 1;
    }
    idle_from_us = tc_host_now_us();
    const int64_t due = chip_free > chip_next ? chip_free : chip_next;
    idle_slack_us = enforce ? (due > chip_vnow ? (uint32_t)((due - chip_vnow) / CHIP_CLOCK_UNITS) : 0)
                            : (uint32_t)((uint64_t)(STEP_UNITS - acc) * 1000u / (uint32_t)fps);
    return n;
}

uint32_t tc_idle(void) {
    const uint64_t spent = tc_host_now_us() - idle_from_us;
    return spent + IDLE_MARGIN_US >= idle_slack_us ? 0 : tc_lua_idle((uint32_t)(idle_slack_us - spent - IDLE_MARGIN_US));
}

uint32_t tc_frame(void) { return frame_no; }
const uint8_t *tc_screen(void) { return screen; }

int tc_save_size(void) { return (int)tc_board_now()->save; }

int tc_save_get(int off, void *dst, int len) {
    if (off < 0 || len < 0 || off > tc_save_size() - len) return -1;
    memcpy(dst, save_buf() + off, (size_t)len);
    return 0;
}

int tc_save_put(int off, const void *src, int len) {
    if (off < 0 || len < 0 || off > tc_save_size() - len) return -1;
    memcpy(save_buf() + off, src, (size_t)len);
    if (!save_dirty) save_dirty_ms = last_ms;
    save_dirty = 1;
    return 0;
}

void tc_save_flush(void) {
    if (!save_dirty) return;
    save_dirty = 0;
    tc_host_save_store(save_buf(), tc_save_size());
}

/* The host calls this after a board profile switch to apply the new limits. */
void tc_restart_program(void) {
    if (again.fn) again.fn(again.p, again.n);
    else if (again.prog) tc_run(again.prog);
}
