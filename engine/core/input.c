#include "tc.h"
#include "tc_state.h"

static uint32_t cur, seen, held, pressed, released;
static uint32_t used;
static uint32_t menu_down;
enum { CHORD_REPEAT_DELAY_MS = 400, CHORD_REPEAT_MS = 120 };
static uint32_t raw, chord_mask, chord_new, rep_btn;
static uint32_t rep_next, menu_t0;
static int menu_canceled, menu_t0_set, in_menu;
static uint32_t age[TC_BTN_COUNT];
static uint32_t menu_held, chord_t0;
static int swallowing, chording;
static uint32_t presses;

/* MENU: a short press opens the menu on release. MENU with another button is a chord, hidden from the game. A long hold of MENU alone powers off. */
void tc_set_buttons(uint32_t mask) {
    const uint32_t menu = mask & TC_BTN_MENU, now = mask & TC_BTN_ALL, fresh = now & ~raw;
    raw = now;
    if (fresh || (menu && !menu_down)) presses++;
    if (menu && !menu_down) { menu_t0_set = 0; menu_canceled = 0; }
    if (menu && !in_menu && fresh) {
        chord_mask |= fresh;
        chord_new |= fresh;
        menu_canceled = 1;
        if (fresh & (TC_BTN_UP | TC_BTN_DOWN)) { rep_btn = fresh & (TC_BTN_UP | TC_BTN_DOWN); rep_next = 0; }
    }
    if (!menu && menu_down && !menu_canceled) tc_host_menu_request();
    menu_down = menu;
    chord_mask &= now;
    mask = now & ~chord_mask;
    seen |= mask & ~cur;   /* Rising edges: a tap that ends before the next latch also counts. */
    cur = mask;
}

int tc_input_menu_ms(uint32_t now_ms) {
    if (!menu_down || menu_canceled || in_menu) return -1;
    if (!menu_t0_set) { menu_t0_set = 1; menu_t0 = now_ms; }
    return (int)(now_ms - menu_t0);
}

void tc_input_menu_cancel(void) { menu_canceled = 1; }
uint32_t tc_input_presses(void) { return presses; }
int tc_input_any_down(void) { return raw || menu_down; }

uint32_t tc_input_chord_take(uint32_t now_ms) {
    uint32_t out = chord_new;
    chord_new = 0;
    if (rep_btn && (!menu_down || !(chord_mask & rep_btn))) rep_btn = 0;
    if (rep_btn) {
        if (!rep_next) rep_next = now_ms + CHORD_REPEAT_DELAY_MS;
        else if (now_ms >= rep_next) { out |= rep_btn; rep_next = now_ms + CHORD_REPEAT_MS; }
    }
    return out;
}

void tc_input_latch(void) {
    uint32_t now = cur | seen;
    if (swallowing) {
        now = 0;
        if (!cur) swallowing = 0;
    }
    pressed = now & ~held;
    released = held & ~now;
    held = now;
    seen = 0;
    for (int i = 0; i < TC_BTN_COUNT; i++) age[i] = (pressed >> i & 1) || !(held >> i & 1) ? 0 : age[i] + 1;
}

void tc_input_swallow(void) { swallowing = 1; chording = 0; in_menu = 0; }

void tc_input_chord_reset(void) { in_menu = 0; chord_mask = chord_new = rep_btn = 0; }

int tc_input_chord_ms(uint32_t now_ms) {
    const uint32_t both = TC_BTN_START | TC_BTN_SELECT;
    if (swallowing || (cur & both) != both) { chording = 0; return -1; }
    if (!chording) { chording = 1; chord_t0 = now_ms; }
    return (int)(now_ms - chord_t0);
}

void tc_input_menu_begin(void) { menu_held = cur; seen = 0; chording = 0; in_menu = 1; chord_mask = chord_new = rep_btn = 0; }

uint32_t tc_input_menu_pressed(void) {
    uint32_t down = (cur | seen) & ~menu_held;
    menu_held = cur;
    seen = 0;
    return down;
}

uint32_t tc_input_used(void) { return used; }
void tc_input_set_used(uint32_t mask) { used = mask & TC_BTN_ALL; }

int tc_btn(uint32_t b) { used |= b & TC_BTN_ALL; return (held & b) != 0; }
int tc_btnp(uint32_t b) { used |= b & TC_BTN_ALL; return (pressed & b) != 0; }
int tc_btnr(uint32_t b) { used |= b & TC_BTN_ALL; return (released & b) != 0; }

int tc_btnrep(uint32_t b, int delay_frames, int rate_frames) {
    uint32_t d = delay_frames < 0 ? 0 : (uint32_t)delay_frames, r = rate_frames < 1 ? 1 : (uint32_t)rate_frames;
    used |= b & TC_BTN_ALL;
    for (int i = 0; i < TC_BTN_COUNT; i++)
        if ((b >> i & 1) && (held >> i & 1) && (age[i] == 0 || (age[i] >= d && (age[i] - d) % r == 0))) return 1;
    return 0;
}

int tc_btnrep_default(uint32_t b) {
    int fps = tc_fps();
    return tc_btnrep(b, fps / 5, fps / 15);
}
