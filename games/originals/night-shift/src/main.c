#include "tc_api.h"
#include "base.c"
#include "drive.c"
#include "raster.c"
#include "car.c"
#include "city.c"
#include "hud.c"
static void town_draw(int n0), curbs_over(int n0);
#define OVER_BLUR(n) curbs_over(n)
#define world_draw(n) town_draw(n)
#include "frame.c"
#include "town.c"
#include "driver.c"
#include "parts.c"
#include "game.c"
#include "sound.c"
#include "career.c"
static int *best_at(void) { if (!career_on) return &best_cs[SLOT]; return &cr_best[SLOT_WAY]; }
#include "logo.h"
#define TITLE_NAME LOGO
#include "film.c"
static void career_won(void) { if (cr.rung != HALF && cr.rung < RIVALS) { career_home(); return; } career = 0; film_cuts = film_slot = 0; film_first = ORBIT; go_mode(WON_); film_next(); cut.hero = tune; film_set(0); }
static void pause_set(int on) { paused = on; pause_at = 0; ev_hit = ev_go = ev_count = ev_scrape = 0; music_pause(on); }
static void race_leave(void) { page = 0; if (!career) { race_new(); go_mode(TITLE); } else if (mode == DONE && career == DUEL && place_now == 1) career_won(); else career_home(); }
static void draw_pause(void) {
    const int w = 212, h = 92, x = (W - w) / 2, y = (H - h) / 2; box(x, y, w, h, 0); box(x + 2, y + 2, w - 4, h - 4, 1); put(&MID, "PAUSE", W / 2, y + 9, 1); const char *const T[2] = {"RESUME", mode == DONE ? "LEAVE" : "LEAVE RACE"};
    for (int i = 0; i < 2; i++) { const int r = y + 34 + i * 16; put(&SML, T[i], x + 69, r, 0); if (i == pause_at) for (int q = 0; q < 9; q++) row32(x + 57, r + q, ~0u << (31 - (q < 5 ? q : 8 - q)), 0); }
    if (mode != DONE) put(&SML, career ? "A LEFT RACE PAYS NOTHING" : nr == 1 ? "YOUR BEST LAPS ARE KEPT" : "A LEFT RACE DOES NOT COUNT", W / 2, y + 73, 1);
}
static int still;
_Static_assert(T_MENU - T_RACE == 4, "tune_pick");
static int tune_pick(void) {                        /* Returns 1 while the game waits, silent and frozen. The console takes 0.1 s to start a tune, which would break up the engine sound. */
    static int race = 3; static u32 seed; if (mode == COUNT && race_seed != seed) { seed = race_seed; race = (race + 1) & 3; }
    song_want = mode == FILM_ || mode == WON_ ? T_TITLE : mode == TITLE || mode == CAREER_ ? T_MENU : T_RACE + race; if (song_want != song_is) { still = 1; song_step(); sound_events(); return 1; } return 0;
}
static void draw_tune(void) {
    const int t = mt - 6; if (mode != COUNT || t < 0 || t > 96) return; const float in = fmin1(1, fmin1((float)t, (float)(96 - t)) / 8); const char *const n = TUNE_NAME[song_want]; int w = 12; for (const char *p = n; *p; p++) w += 13; if (w < 90) w = 90;
    const int x = (int)((in - 1) * (float)w), y = H - (H < 200 ? 58 : 64); box(0, y, imax(0, x + w), 33, 1); put(&SML, "ON THE RADIO", x + 6, y + 3, 0); put(&MID, n, x + 6, y + 15, 0);
}
static int step, ready, loaded;
enum { SAVED = 0x4e525245, SAVED4 = 0x4e525231 };
 static struct { int magic, best[NSAVE]; u8 manual, tune, way, level, gas_auto; } save;
#define GHOST_AT (512 + SLOT / NLEVEL * 2304)       /* Ghost offset in the save. One ghost is kept for each car and way, from the level driven last. */
static void ghost_load(void) { if (save_get(GHOST_AT, &ghost, (int)sizeof ghost) != 0 || ghost.magic != SAVED || ghost.slot != SLOT || ghost.n < 2 || ghost.n > NGHOST) ghost.cs = ghost.n = 0; }
static void bitmap(const u8 *b, int w, int h, int x, int y, int ink) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (b[j * (w >> 3) + (i >> 3)] >> (7 - (i & 7)) & 1) dot(x + i, y + j, ink); }
TC_EXPORT("init") void init(void) {
    set_fps(30); W = imin(FW, width()) & ~15; H = imin(FH, height()); ox_ = (width() - W) / 2; oy_ = (height() - H) / 2; rng ^= (u32)rndi(0x7fffffff) | 1;
    film_seed = hash(rng ^ (u32)clock() * 2654435761u);      /* The random seed of the web page is the same at every start. The time of day makes the film seed differ. */
   
    _Static_assert(sizeof save <= CR_AT, "the career begins there");
    if (save_get(0, &save, (int)sizeof save) == 0 && save.magic == SAVED4) { for (int i = 0; i < NSAVE; i++) best_cs[i] = save.best[i]; manual = save.manual; tune = save.tune % NTUNE; gas_auto = save.gas_auto; }
    if (save.magic != SAVED4) tune = 1; else { way_no = save.way / 2 % NPLAY; way_back = save.way & 1; level = save.level % NLEVEL; }
    ghost_load();
    cr_load(); for (int i = 0; i < 8; i++) cr_best[i] = cr.best[i] * 10;
}
/* The data cart of the city is in the list of games. Starting the cart from the list runs this game (docs/cart.md, Ranged data carts). */
__attribute__((export_name("cart_start"))) int cart_start(int len) { (void)len; return 0; }
TC_EXPORT("update") void update(void) {
    if (!ready) {
        for (int k = 0; k < 4 && !loaded; k++) if (!load_step(step++)) { loaded = 1;
            town_load(); if (!city_open()) lost = 1;
            blob_new(); wet_new(); shine_new(); dither_new(25, 92); hud_new(0); sound_new(); 
            return;
        }
        if (loaded && (lost || prep_step(0))) { ready = 1; if (!lost) { go_mode(FILM_); film_next(); while (!song_step()) { } } }
        return;
    }
    if (lost) return;
    sound_fill();
    if (mode == WON_) {
        if (prep_on || cars_key != looks_key()) { sound_fill(); sound_events(); if (!prep_step(0)) return; film_set(0); }
        if (tune_pick()) return;
        const int was = film_cuts; tick++; mt++; film_step(); if (film_cuts != was) { cut.hero = tune; film_set(0); } int any = 0; for (int i = 0; i < 10; i++) any |= btnp(i, -1, 0); if (any && mt > 45) { shot.on = 0; film_dark = 0; dither_new(25, 92); career_home(); } sound_events(); return;
    }
    if (mode == FILM_) {
        static int leave; tick++; for (int i = 0; i < 10; i++) leave |= btnp(i, -1, 0); if (leave) { if (!prep_step(1)) return; leave = 0; shot.on = 0; film_dark = 0; dither_new(25, 92); if (!lost) { race_new(); go_mode(TITLE); } return; } film_step(); mt++; sound_events(); return;
    }
    if (paused) {
        if (btnp(BTN_UP, -1, 0) || btnp(BTN_DOWN, -1, 0)) pause_at ^= 1; const int a = btnp(BTN_A, -1, 0); if (a && pause_at) { pause_set(0); race_leave(); } else if (a || btnp(BTN_START, -1, 0) || btnp(BTN_B, -1, 0)) pause_set(0); sound_events(); return;
    }
    if ((mode == COUNT || mode == RACE || mode == DONE) && !prep_on && !want_race && btnp(BTN_START, -1, 0)) { pause_set(1); sound_events(); return; }
    Keys k = {btn(BTN_LEFT), btn(BTN_RIGHT), btn(BTN_A), btn(BTN_B), btn(BTN_X), btn(BTN_Y), btnp(BTN_UP, -1, 0), btnp(BTN_DOWN, -1, 0), btnp(BTN_A, -1, 0) || btnp(BTN_START, -1, 0), btnp(BTN_SELECT, -1, 0), btnp(BTN_START, -1, 0), btnp(BTN_LEFT, -1, 0), btnp(BTN_RIGHT, -1, 0), btnp(BTN_B, -1, 0), btnp(BTN_X, -1, 0)};
    const int was = BEST, wm = manual + gas_auto * 2, wt = tune, slot = SLOT, was_career = career_on;
    if (tune_pick()) return;
    static int held; held = k.gas ? 4 : held ? held - 1 : 0; k.gas = held > 0 && (k.gas || !k.brake); if (gas_auto && mode == RACE) { k.nos |= k.gas; k.gas = !k.brake; }
    { static Keys kept_; static int wait; if (wait) { kept_.left_p |= k.left_p; kept_.right_p |= k.right_p; kept_.up |= k.up; kept_.down |= k.down; } else if (cars_key != looks_key() || want_race || (mode == TITLE && k.start && menu >= QUICK_ && (way_is != SLOT_WAY || plan_is != plan_key()))) { wait = 1; kept_ = k; } if (wait) { if (!prep_step(want_race || (mode == TITLE && kept_.start && menu >= QUICK_))) return; wait = 0; k = kept_; if (lost) return; if (want_race) { want_race = 0; page = 0; race_new(); go_mode(COUNT); return; } } }
    game_step(&k); if (!career_on && !was_career && (slot != SLOT || wt != tune || was != best_cs[slot] || wm != manual + gas_auto * 2)) { save.magic = SAVED4; for (int i = 0; i < NSAVE; i++) save.best[i] = best_cs[i]; save.manual = (u8)manual; save.tune = (u8)tune; save.level = (u8)level; save.gas_auto = (u8)gas_auto; save.way = (u8)SLOT_WAY; save_put(0, &save, (int)sizeof save); }
    if (new_ghost) { new_ghost = 0; ghost.magic = SAVED; save_put(GHOST_AT, &ghost, (int)sizeof ghost); } if (new_tune) { new_tune = 0; ghost_load(); }
    sound_events(); if (beep_t) beep_t--;
}
static void center(const Font *f, const char *s, int y) { put(f, s, W / 2, y, 1); }
static void draw_film(void) {
    static float was = -1; if (film_dark != was) { was = film_dark; const int d = (int)(film_dark * 102); dither_new(25 + d, imin(127, 92 + d)); }
    static const View v; picture(&v, 0, tick); const int b = H * 11 / 120, w = TITLE_NAME.w, h = TITLE_NAME.h; black_rows(0, b); black_rows(H - b, H);
    if (mode == WON_) { draw_won(); return; }
    if ((cut.kind == HIGH || cut.kind == RISE) && film_t >= (int)(BAR * 0.75f) && w <= W) { const int x = (W - w) / 2 + 6, y = H - b - h - H / 16; bitmap(TITLE_NAME.b, w, h, x, y, 1); bitmap(TITLE_NAME.a, w, h, x, y, 0); }
    if (mt > (int)(5 * BAR) && mt / 16 % 3) center(&SML, "PRESS A", H - b + (b - 10) / 2);
}
static void card(int y) {
    static const char *const WORDS[NTUNE] = {"TURNS AT ONCE, BRAKES LATE", "SLIDE IT: A PUSH ON THE WAY OUT", "HEAVY IN BENDS, KING OF STRAIGHTS"}, *const SCALE[3] = {"ENGINE", "BENDS", "SLIDE"}; static const u8 HAS[NTUNE][3] = {{2, 5, 1}, {3, 3, 5}, {5, 2, 3}};
    const int x = W < 320 ? 8 : W / 2 - 112; for (int r = y - 4; r < y + 58; r++) for (int q = x - 8; q < x + 230; q += 32) row32(q, r, x + 230 - q < 32 ? ~0u << (32 - (x + 230 - q)) : ~0u, 1);
    put(&MID, TUNE[tune].name, x, y, 0); const Tune t = tune_of(tune, level); put(&SML, "KM/H", x + 222, y + 4, 2); put(&MID, num((int)(GTOP[GEARS] * t.top * 3.6f)), x + 190, y, 2); put(&SML, WORDS[tune], x, y + 18, 0);
    for (int i = 0; i < 3; i++) { const int a = x + i * 76; put(&SML, SCALE[i], a, y + 32, 0); for (int q = 0; q < 5; q++) for (int r = 0; r < 6; r++) row32(a + q * 12, y + 45 + r, q < HAS[tune][i] || r == 0 || r == 5 ? 0xffc00000u : 0x80400000u, 0); }
}
static void line_two(const char *a, const char *b, int y) { put(&SML, a, W / 2 - 84, y, 0); put(&SML, b, W / 2 + 84, y, 2); }
static void draw_done(const Hud *h) {
    static const int PAY[NRACE] = {600, 350, 150, 60}, MEDAL_PAY[4] = {0, 300, 180, 80}; static const char *const M[4] = {"NO MEDAL", "GOLD", "SILVER", "BRONZE"}; const int y0 = H < 200 ? 4 : 14, st = H < 200 ? 11 : 14, md = medal(K[0].done_cs, 0); char b[16];
    if (mt < 40) { put(&BIG, num(place_now), W / 2 - 8, 60, 1); static const char *const ORD[4] = {"ST", "ND", "RD", "TH"}; put(&SML, ORD[place_now - 1], W / 2 + 8, 61, 0); return; }
    if (!page) for (int i = 0; i < NRACE; i++) { const int c = h->gap[i], y = y0 + i * st; put(&SML, num(i + 1), W / 2 - 84, y, 0); put(&SML, h->names[i], W / 2 - 66, y, 0); put(&SML, K[c].done_cs ? clock_s(K[c].done_cs) : "-:--.--", W / 2 + 84, y, 2); if (!c) for (int x = W / 2 - 90; x < W / 2 + 90; x += 2) dot(x, y + 11, 0); }
    else {
        char *p = b; for (const char *q = num(score.clean); *q;) *p++ = *q++; *p++ = '/'; for (const char *q = num(score.bends); *q;) *p++ = *q++; *p = 0;
        line_two("CLEAN BENDS", b, y0); line_two("LATE BRAKES", num(score.late), y0 + st); line_two("DRIFT, M", num((int)score.drift), y0 + st * 2); line_two("BEST LAP", BEST ? clock_s(BEST) : "-:--.--", y0 + st * 3);
    }
    char *p = b; *p++ = '$'; for (const char *q = num(PAY[place_now - 1] + MEDAL_PAY[md] + score.clean * 10 + style / 20); *q;) *p++ = *q++; *p = 0; put(&MID, M[md], W / 2 - 84, y0 + st * 4 + 4, 0); put(&MID, b, W / 2 + 84, y0 + st * 4 + 4, 2); if (mt > 75 && mt / 16 % 3) center(&SML, page ? "A - AGAIN   DOWN - TITLE" : "A - NEXT", y0 + st * 4 + 26);
}
TC_EXPORT("draw") void draw(void) {
    if (!ready) { cls(7); return; }
    if (lost) { cls(0); over_new(); black_rows(0, H); center(&MID, "THE CITY IS MISSING", H / 2 - 20); center(&SML, "INSTALL ITS CITY CARTRIDGE TOO", H / 2 + 8); over_show(); return; }
    if (mode == FILM_ || mode == WON_) { still = 0; if (!prep_on) { draw_film(); over_show(); } return; }
    if (prep_on) return;
    if (still) { still = 0; return; }
    if (paused) { over_new(); draw_pause(); over_show(); return; }
    View v; Hud h; game_view(&v, &h); dim[0] = mode == TITLE ? H / 9 - 2 : H < 200 ? 0 : 8; dim[1] = mode == TITLE ? CARD ? 0 : dim[0] + TITLE_NAME.h + 4 : mode == DONE && mt >= 40 && !career ? (H < 200 ? 86 : 112) : 0; picture(&v, mode == TITLE || mode == CAREER_ || (mode == DONE && mt >= 40) ? 0 : &h, tick);
    if (mode == TITLE) { const int lw = TITLE_NAME.w, y = H / 9; if (!CARD) bitmap(TITLE_NAME.b, lw, TITLE_NAME.h, (W - lw) / 2 + 6, y, 1); if (!CARD) bitmap(TITLE_NAME.a, lw, TITLE_NAME.h, (W - lw) / 2 + 6, y, 0); for (int y = H - 20; y < H; y++) for (int x = 0; x < 64; x += 32) row32(x, y, ~0u, 1); if (tick / 16 % 3) put(&SML, "A - START", 6, H - 16, 0); 
        static char way_name[24]; { char *p = way_name; for (const char *q = WAYS[way_no].name; *q;) *p++ = *q++; if (way_back) for (const char *q = ", BACK"; *q;) *p++ = *q++; *p = 0; }
        const char *const T[LINES] = {
            cr.begun ? "CAREER" : "NEW CAREER",
            nr > 1 ? "QUICK RACE" : "ALONE", way_name, TUNE[tune].name, LEVEL[level].name, gas_auto ? "GAS - AUTO" : "GAS - HOLD", manual ? "GEARS - MANUAL" : "GEARS - AUTO"}; const int st = H < 200 ? 12 : 14, top = H - LINES * st - 6; for (int y = top - 4; y < H; y++) for (int x = W - 160; x < W; x += 32) row32(x, y, ~0u, 1);
        for (int i = 0; i < LINES; i++) { const int y = top + i * st, at = i == menu && i >= QUICK_ ? put(&SML, "<  ", W - 142, y, 0) : W - 142, end = put(&SML, T[i], at, y, 0); if (i == menu) { if (i >= QUICK_) put(&SML, ">", end + 8, y, 0); for (int q = 0; q < 9; q++) row32(W - 153, y + q, ~0u << (31 - (q < 5 ? q : 8 - q)), 0); } }
        if (CARD) card(H < 200 ? 4 : 12);
    }
    if (mode == CAREER_) draw_career(); draw_tune();
    if (career && mode == DONE) { if (mt >= 40) career_done(); else draw_done(&h); }
    if (mode == DONE && !career) draw_done(&h);
    over_show();
}
