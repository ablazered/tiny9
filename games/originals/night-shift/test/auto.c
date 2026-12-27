/* Test that plays the whole game by its buttons, from the title through the career until the third rival is beaten. */
#include "tc_api.h"
static int auto_btn(int i), auto_btnp(int i, int a, int b);
#define btn auto_btn
#define btnp auto_btnp
#undef TC_EXPORT
#define TC_EXPORT(n)
#include "../src/main.c"
#undef TC_EXPORT
static void driver_new(Driver *d, const Skill *k, const Tune *t, u32 seed) { driver_plan(d, k, t); driver_reset(d, seed); }
#ifndef CAR_WISH
#define CAR_WISH 1
#endif
#ifndef FASTER
#define FASTER 1
#endif
static u32 held_, was_; static Driver ad; static const Skill AS = {.grip = 0.86f, .brake = 0.85f, .sway = 0.5f, .err = 0.10f, .nerve = 0.5f, .late = 5, .nitro = 1}; static int races_, tried_ = 1, done_;
static int auto_btn(int i) { return held_ >> i & 1; } static int auto_btnp(int i, int a, int b) { (void)a; (void)b; return (held_ & ~was_) >> i & 1; }
static void tell(const char *s) { char b[80]; add(add(add(add(add(b, "AUTO "), num(races_)), " "), cash(cr.money)), " "); char c[100]; add(add(c, b), s); printh(c); }
static u32 press(void) {
    static int last = -1, t; const int now_ = mode * 100 + (mode == CAREER_ ? scr : 0); if (now_ != last) { last = now_; t = 0; } t++; if (mode == RACE) { if (t == 1) { races_++; driver_new(&ad, &AS, &car[0], (u32)races_ * 31 + 9); } driver_look(&ad, &AS, K, NK, 0); const Keys k = drive_by(&ad, &K[0], &AS, &car[0], K[0].lap == LAPS - 1); return (u32)(k.left << BTN_LEFT | k.right << BTN_RIGHT | k.gas << BTN_A | k.brake << BTN_B | k.nos << BTN_X); }
    if (t < 40 || t % 12) return 0;
    if (mode == FILM_) return t > 60 ? 1u << BTN_A : 0; if (mode == TITLE) return menu ? 1u << BTN_UP : 1u << BTN_A;
    if (mode == DONE) { if (t < 90) return 0; if (t < 102) tell(career == DUEL ? res.won ? "DUEL WON" : "DUEL LOST" : "RACE"); return 1u << BTN_B; }
    if (mode == WON_) { if (t == 60) tell("THE LAST SCREEN"); return t > 200 ? 1u << BTN_A : 0; }
    if (mode != CAREER_ || prep_on || want_race) return 0; if (cr.rung >= RIVALS) { if (!done_) { done_ = 1; tell("ALL BEATEN"); } return 0; }
    if (scr == S_PICK) return cur != CAR_WISH ? 1u << BTN_DOWN : 1u << BTN_A; if (scr == S_RIVAL) return 1u << BTN_A; if (scr == S_AGAIN) return 1u << BTN_B;
    int b = -1, g = 9; static const u8 O[PARTS] = {ENGINE, TIRES, WEIGHT, NITRO}; for (int i = 0; i < PARTS; i++) if (cr.p[O[i]] < g && cr.p[O[i]] < sold()) { g = cr.p[O[i]]; b = O[i]; } const int can = b >= 0 && item_price(b) <= cr.money; static int rung = -1; if (rung != cr.rung) { rung = cr.rung; tried_ = 0; }
    if (scr == S_GARAGE) { if (!can) return 1u << BTN_B; if (cur != b) return 1u << BTN_DOWN; tell(PART[b]); tried_ = 0; return 1u << BTN_A; }
    const int to = can ? 2 : tried_ ? 1 : 0; if (cur != to) return 1u << (cur < to ? BTN_DOWN : BTN_UP); if (to == 0) tried_ = 1; return 1u << BTN_A;
}
__attribute__((export_name("init"))) void init_(void) { init(); }
__attribute__((export_name("update"))) void update_(void) { for (int i = 0; i < FASTER; i++) { was_ = held_; held_ = ready ? press() : 0; update(); if (mode != RACE || !ready) break; } }
__attribute__((export_name("draw"))) void draw_(void) { draw(); }
