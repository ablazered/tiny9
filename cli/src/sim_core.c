/* Runs a game on the engine core with a fixed 1/fps clock and no file access. The CLI and the web page's WASM build share this code. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"
#include "run.h"
#include "tc.h"
#include "help.h"
#include "cart.h"
#include "lua_cost.h"

uint64_t sim_seed = 0x5EED;
uint64_t tc_host_entropy(void) { return sim_seed; }

static struct lua_State *game_L;
static void capture(struct lua_State *L) { game_L = L; }
static const uint8_t *blob_body;
static tc_blob_table blob_table;
static int prog_kind;
static const uint8_t *prog_bin;
static size_t prog_len;
void sim_set_program(int kind, const uint8_t *bin, size_t len) { prog_kind = kind; prog_bin = bin; prog_len = len; }
static int start(const void *src, uint32_t len) {     /* sim_lua() is not available for blobs, carts and WASM, which have no hook for the Lua state. */
    if (prog_kind == SIM_CART) return tc_cart_launch(prog_bin, (uint32_t)prog_len);
    if (prog_kind == SIM_WASM) return tc_run_wasm(prog_bin, (uint32_t)prog_len);
    if (prog_kind == SIM_SHELL) { tc_shell_force(TC_SHELL_C); return tc_run_shell(NULL, 0); }   /* The Lua launcher is a cart of the web page, so the CLI has only the C shell. */
    return blob_body ? tc_run_lua_data(src, len, blob_body, &blob_table) : tc_run_lua_ext(src, len, capture);
}
static int again(const void *src, uint32_t len) { return start(src, len); }
int sim_set_blobs(const uint8_t *body, size_t len, char *err, size_t errn) {
    blob_body = NULL;
    if (!body) return 0;
    int e = tc_cart_blobs(body, (uint32_t)len, &blob_table);
    if (e) { snprintf(err, errn, "the blob table is not valid (%s)", tc_cart_err_name(e)); return -1; }
    blob_body = body;
    return 0;
}
void *sim_lua(void) { return game_L; }

static void copy_msg(char *dst, size_t n, const char *s) { snprintf(dst, n, "%s", s ? s : ""); }

int sim_load(const char *src, size_t len, const char *profile, uint64_t seed, SimResult *r, SimClock *c) {
    sim_free(r);
    memset(r, 0, sizeof *r);
    memset(c, 0, sizeof *c);
    r->instr_seen = tc_lua_cost_instructions();
    r->song_seen = tc_music_song();
    const tc_board *bd = board_lookup(profile ? profile : BOARD_DEFAULT);
    if (!bd) return -1;
    sim_seed = seed;
    game_L = NULL;
    if (tc_board_set(bd)) return -1;
    tc_set_scale(1);
    if (tc_chip_mode() == TC_CHIP_ENFORCE) tc_chip_set_mode(TC_CHIP_SHOW);      /* SHOW replaces ENFORCE because in ENFORCE mode a tick can run 0 or 2 updates. */
    r->w = tc_phys_w(); r->h = tc_phys_h(); r->stride = tc_phys_stride();
    r->bbox[0] = r->bbox[1] = 1 << 20; r->bbox[2] = r->bbox[3] = -1;
    fflush(stdout);
    tc_lua_dev_accounting = 1;                                                  /* Check the heap limit against the device's memory layout, not the layout of the 64-bit host. */
    if (start(src, (uint32_t)len) != 0) {
        r->load_failed = 1;
        copy_msg(r->load_msg, sizeof r->load_msg, tc_lua_error_detail() ? tc_lua_error_detail() : tc_run_error());
        return 0;
    }
    if (prog_kind == SIM_LUA) tc_restart_note(again, src, (uint32_t)len);
    r->chip_profile = tc_chip_profile();
    r->max_refresh_hz = bd->max_refresh_hz;
    r->refresh_us = bd->max_refresh_hz ? 1000000u / bd->max_refresh_hz : 0;
    r->panel_full_us = bd->bus_hz ? (uint32_t)((uint64_t)bd->panel_frame_bytes * bd->bus_bits * 1000000u / bd->bus_hz) : 0;
    r->heap_cap = tc_lua_mem_cap; r->pool_cap = (uint32_t)bd->pool;
    r->fps = tc_fps();
    r->budget_us = 1000000 / r->fps;
    return 0;
}

int sim_tick(SimClock *c, int fps) {
    static int16_t abuf[TC_SAMPLE_RATE / 20 + 8];
    int ap = TC_SAMPLE_RATE / fps;
    int step = (1000 - c->rem + fps - 1) / fps;                            /* The timer in core/sys.c adds step * fps units and runs one update per 1000 units. */
    if (c->calls) c->rem += step * fps - 1000;
    c->now += (uint32_t)step; c->calls++;
    int upd = tc_advance(c->now);
    tc_audio_render(abuf, ap < (int)(sizeof abuf / sizeof *abuf) ? ap : (int)(sizeof abuf / sizeof *abuf));
    c->audible = tc_audio_peak() > 0;
    return upd;
}

static void note_song(SimResult *r) {
    if (tc_music_song() == r->song_seen) return;
    r->song_seen = tc_music_song();
    if (r->nsongs == TC_KIT_SONGS) return;
    int k = r->nsongs++, n = tc_music_tracks() < TC_MUSIC_TRACKS ? tc_music_tracks() : TC_MUSIC_TRACKS;
    r->songs[k].ms = tc_music_length_ms();
    r->songs[k].ntrk = n;
    for (int t = 0; t < n; t++) r->songs[k].notes[t] = tc_music_track_range(t, &r->songs[k].lo[t], &r->songs[k].hi[t]);
}

static int band_flat(const uint8_t *s, int stride, int x0, int x1, int y0, int y1) {
    if (x1 <= x0 || y1 <= y0) return 1;
    int ref = (s[y0 * stride + (x0 >> 3)] >> (7 - (x0 & 7))) & 1;
    for (int y = y0; y < y1; y++)
        for (int bx = x0 >> 3; bx <= (x1 - 1) >> 3; bx++) {
            unsigned lo = bx * 8 < x0 ? (unsigned)(x0 - bx * 8) : 0, hi = bx * 8 + 8 > x1 ? (unsigned)(x1 - bx * 8) : 8;
            unsigned mask = (0xFFu >> lo) & (0xFFu << (8 - hi)) & 0xFFu;
            if ((s[y * stride + bx] & mask) != (ref ? mask : 0u)) return 0;
        }
    return 1;
}
static void note_bands(SimResult *r, const uint8_t *s) {
    const int k = tc_scale(), w = tc_width() * k, h = tc_height() * k, bw = w / 6, bh = h / 6;
    const int x0 = (r->w - w) / 2, y0 = (tc_game_h() - h) / 2, x1 = x0 + w, y1 = y0 + h;
    r->ink_frames++;
    r->screen_w = tc_width(); r->screen_h = tc_height();
    r->band_empty[0] += band_flat(s, r->stride, x0, x0 + bw, y0, y1);
    r->band_empty[1] += band_flat(s, r->stride, x0, x1, y0, y0 + bh);
    r->band_empty[2] += band_flat(s, r->stride, x1 - bw, x1, y0, y1);
    r->band_empty[3] += band_flat(s, r->stride, x0, x1, y1 - bh, y1);
}

/* Flicker: fine dots in 8x8 blocks that change and change back on consecutive frames. A liquid crystal display shows them as blurry gray. */
enum { FLICKER_BLOCKS = 24, FLICKER_NEED = 20, FLICKER_WINDOW = 30 };
static struct { uint8_t *was[2]; int bytes, frames, blocks[FLICKER_WINDOW]; } flick;
static void note_flicker(SimResult *r, const uint8_t *s) {
    const int bytes = tc_phys_bytes(), n = r->stride;
    if (!r->nhashes || flick.bytes != bytes) {
        for (int i = 0; i < 2; i++) flick.was[i] = realloc(flick.was[i], (size_t)bytes);
        flick.bytes = bytes; flick.frames = 0;
        memset(flick.blocks, 0, sizeof flick.blocks);
    }
    const uint8_t *const a = flick.was[0], *const b = flick.was[1];
    int blocks = 0, often = 0;
    if (flick.frames >= 2) for (int y = 0; y + 8 <= r->h; y += 8) for (int x = 0; x < n; x++) {
        int back = 0, fine = 0;
        for (int k = (y * n) + x; k < (y + 8) * n; k += n) {
            const unsigned next = (unsigned)b[k] << 1 | (x + 1 < n ? b[k + 1] >> 7 : b[k] & 1);
            back += __builtin_popcount((unsigned)(a[k] ^ b[k]) & (unsigned)(b[k] ^ s[k]));
            fine += __builtin_popcount((b[k] ^ next) & 0xFF);
        }
        blocks += back >= 16 && fine >= 16;
    }
    flick.blocks[flick.frames++ % FLICKER_WINDOW] = blocks;
    for (int i = 0; i < FLICKER_WINDOW; i++) often += flick.blocks[i] >= FLICKER_BLOCKS;
    if (often >= FLICKER_NEED && blocks * 64 > r->flicker_px) r->flicker_px = blocks * 64;
    uint8_t *const old = flick.was[0];
    flick.was[0] = flick.was[1]; flick.was[1] = old;
    memcpy(old, s, (size_t)bytes);
}

void sim_note_frame(SimResult *r, SimClock *c) {
    if ((tc_frame() & 7) == 0) tc_lua_heap_sample();
    r->audible_frames += c->audible; r->onsets += c->audible && !c->prev_audible; c->prev_audible = c->audible;
    note_song(r);
    tc_chip_cost cc = tc_chip_frame_cost();
    uint64_t seen = tc_lua_cost_instructions();                      /* w.lua_ops holds price units weighted by instruction kind, not an instruction count. */
    uint32_t instr = (uint32_t)(seen - r->instr_seen);
    r->instr_seen = seen;
    if (instr > r->instr_max) r->instr_max = instr;
    if (cc.total_us > r->us_max) { r->us_max = cc.total_us; r->worst_frame = tc_frame(); }
    if ((long)cc.total_us > r->budget_us) r->over_budget++;
    r->estimated = tc_chip_estimated();
    if ((long)(cc.total_us * (uint64_t)(r->estimated ? SIM_EST_LOW : 100) / 100) > r->budget_us) r->over_surely++;
    if (cc.panel_us > r->panel_max_us) r->panel_max_us = cc.panel_us;
    r->panel_sum_us += cc.panel_us;
    if (cc.panel_us > cc.total_us && (long)cc.panel_us > r->budget_us) r->bus_limited++;
    uint64_t period = cc.period_us;
    if (period < r->refresh_us) period = r->refresh_us;
    if (period < (uint64_t)r->budget_us) period = (uint64_t)r->budget_us;
    r->period_sum_us += period;
    r->instr_sum += instr; r->us_sum += cc.total_us; r->timed_frames++;
    const uint8_t *s = tc_screen();
    uint32_t h = 2166136261u; int ink = 0;
    for (int i = 0, n = tc_phys_bytes(); i < n; i++) {
        uint8_t b = s[i]; h = (h ^ b) * 16777619u; ink += __builtin_popcount(b);
        if (!b) continue;
        int y = i / r->stride, x0 = (i % r->stride) * 8, hi = 7, lo = 0;
        while (!((b >> hi) & 1)) hi--;
        while (!((b >> lo) & 1)) lo++;
        if (x0 + 7 - hi < r->bbox[0]) r->bbox[0] = x0 + 7 - hi;
        if (x0 + 7 - lo > r->bbox[2]) r->bbox[2] = x0 + 7 - lo;
        if (y < r->bbox[1]) r->bbox[1] = y;
        if (y > r->bbox[3]) r->bbox[3] = y;
    }
    if (ink > r->ink_max) r->ink_max = ink;
    if (ink) note_bands(r, s);
    note_flicker(r, s);
    if (r->nhashes && h != c->last_hash) r->changes++;
    c->last_hash = h;
    if (r->nhashes == r->caphashes) { r->caphashes = r->caphashes ? r->caphashes * 2 : 256; r->hashes = realloc(r->hashes, sizeof(uint32_t) * (size_t)r->caphashes); }
    r->hashes[r->nhashes++] = h;
}

static int cmp_u32(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return x < y ? -1 : x > y; }
static int item_words(const char *s, int n) {
    int w = 0;
    for (int i = 0; i < n;) {
        while (i < n && (s[i] == ' ' || s[i] == '\t')) i++;
        int real = 0, any = 0;
        for (; i < n && s[i] != ' ' && s[i] != '\t'; i++, any = 1) { unsigned char c = (unsigned char)s[i]; if (isalnum(c) || (c >= 0xC3 && c <= 0xD4)) real = 1; }
        w += any && real;
    }
    return w;
}
static void note_long_help(SimResult *r) {
    const tc_help_text *t = tc_help_running();
    r->help_long = 0; r->help_long_text[0] = 0;
    {
        const char *s = t->how;
        while (*s) {
            const char *e = strchr(s, '\n'); int n = e ? (int)(e - s) : (int)strlen(s);
            if (item_words(s, n) > TC_HELP_ITEM_WORDS) {
                if (!r->help_long) snprintf(r->help_long_text, sizeof r->help_long_text, "%.*s%s", n > 40 ? 40 : n, s, n > 40 ? "..." : "");
                r->help_long |= TC_HELP_HOW;
            }
            s += n; if (*s) s++;
        }
    }
}
void sim_finish(SimResult *r) {
    r->frames_run = (int)tc_frame();
    tc_lua_heap_sample();
    r->heap_peak = tc_lua_heap_device_peak(); r->pool_used = tc_lua_pool_used(); r->code_in_heap = tc_lua_code_in_heap();
    uint32_t *sorted = malloc(sizeof(uint32_t) * (size_t)(r->nhashes + 1));
    if (r->nhashes) memcpy(sorted, r->hashes, sizeof(uint32_t) * (size_t)r->nhashes);
    qsort(sorted, (size_t)r->nhashes, sizeof(uint32_t), cmp_u32);
    r->distinct = 0;
    for (int i = 0; i < r->nhashes; i++) r->distinct += i == 0 || sorted[i] != sorted[i - 1];
    free(sorted);
    r->help_present = tc_help_present();
    r->help_cut = tc_help_running()->cut;
    r->diff_unused = tc_difficulty_count() > 0 && !tc_difficulty_used();
    uint32_t face = tc_input_used() & (TC_BTN_A | TC_BTN_B | TC_BTN_X | TC_BTN_Y);
    int nface = 0;
    for (; face; face &= face - 1) nface++;
    r->hints_missing = nface >= 3 && !tc_hints_called();
    r->hints_undeclared = tc_hints_called() && !tc_hints_zone();
    r->hints_unused = tc_hints_zone() && !tc_hints_called();
    snprintf(r->hints_long, sizeof r->hints_long, "%s", tc_hints_long() ? tc_hints_long() : "");
    note_long_help(r);
    r->run_error[0] = 0;
    if (tc_run_error()) copy_msg(r->run_error, sizeof r->run_error, tc_lua_error_detail() ? tc_lua_error_detail() : tc_run_error());
}
/* An open system keyboard stops tc_frame(). The keyboard gets input from the records of its frame: one key per tick, all buttons released. */
typedef struct { int frame, n, cur, auto_answer; const char *p; KbdRec rec[KBD_REC_MAX]; } KbdRun;
static void kbd_open_run(const SimCfg *c, KbdRun *k) {
    static const KbdRec autos[2] = {{0, KBD_REC_TEXT, "AAA123"}, {0, KBD_REC_DONE, ""}};
    k->frame = (int)tc_frame(); k->n = k->cur = k->auto_answer = 0; k->p = NULL;
    for (int i = 0; c->kbd && i < c->kbd->n; i++) if (c->kbd->rec[i].frame == k->frame) k->rec[k->n++] = c->kbd->rec[i];
    if (!k->n && c->kbd_auto) { memcpy(k->rec, autos, sizeof autos); k->n = 2; k->auto_answer = 1; }
}
static void kbd_tick(KbdRun *k, SimResult *r) {
    if (k->cur >= k->n) { r->kbd_stuck = k->frame + 1; return; }
    const KbdRec *q = &k->rec[k->cur];
    if (q->kind == KBD_REC_TEXT) {
        if (!k->p) k->p = q->text;
        uint32_t cp = tc_utf8_next(&k->p);
        if (cp) { tc_kbd_key(cp); return; }
        k->p = NULL; k->cur++;
        return;
    }
    tc_kbd_key(q->kind == KBD_REC_DONE ? TC_KEY_ENTER : TC_KEY_ESCAPE);
    k->cur++;
    r->kbd_answers++; r->kbd_auto_answers += k->auto_answer;
}
int sim_run(const SimCfg *c, SimResult *r) {
    SimClock clk;
    static KbdRun kbd;
    int kbd_was = 0;
    memset(r, 0, sizeof *r);
    sim_fresh_saves();
    sim_set_program(c->kind, c->bin, c->bin_len);
    if (sim_load(c->src, c->len, c->profile, c->seed, r, &clk) < 0) return -1;
    if (r->load_failed) return 0;
    while ((int)tc_frame() < c->frames && clk.calls < c->frames * 4 + 64) {
        const uint32_t before = tc_frame();
        if (tc_kbd_active()) {
            if (!kbd_was || kbd.frame != (int)before) kbd_open_run(c, &kbd);
            kbd_was = 1;
            tc_set_buttons(0);
            kbd_tick(&kbd, r);
            if (r->kbd_stuck) break;
        } else {
            kbd_was = 0;
            tc_set_buttons(c->masks && (int)before < c->frames ? c->masks[before] & TC_BTN_ALL : 0);
        }
        if (sim_tick(&clk, r->fps) <= 0 || tc_frame() == before || tc_kbd_active()) continue;   /* A tick with an open keyboard runs no update. Neither such a tick nor the update that opens the keyboard is a game frame. */
        sim_note_frame(r, &clk);
        if (c->on_frame) { Frame f = {tc_screen(), r->w, r->h, r->stride}; c->on_frame(c->ctx, (int)tc_frame(), &f); }
    }
    sim_finish(r);
    sim_set_program(SIM_LUA, NULL, 0);
    return 0;
}
void sim_free(SimResult *r) { free(r->hashes); r->hashes = NULL; r->nhashes = r->caphashes = 0; }
