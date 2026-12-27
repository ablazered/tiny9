#include "tc_api.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, __SIZE_TYPE__ n) { u8 *a = d; while (n--) *a++ = (u8)c; return d; }
#include "world.c"
#include "places.c"
#include "kettle.c"
#include "ai.c"
#include "draw.c"
#include "sound.c"
#include "art.h"

enum { TITLE, PLAY, GOAL = 3 };
enum { SHUT0 = 13, SHUT1 = 19 };
static int mode, two, mode_time, wins[2], ox, oy, armed, used_aim[2], used_boil[2], wipe, next_mode, next_two, next_place;
static u8 rival;

static void bury(void) {
    static const struct { const u8 *b; int w, h; } it[4] = {{CUP, CUP_W, CUP_H}, {SPOON, SPOON_W, SPOON_H}, {POT, POT_W, POT_H}, {FORK, FORK_W, FORK_H}};
    for (int n = 0, tries = 0; n < 6 && tries < 60; tries++) {
        int k = n & 3, w = it[k].w, h = it[k].h, x = 4 + n * (GW - 24) / 6 + (int)(ru() % 14), y = surf[x] + 9 + (int)(ru() % 30), ok = 1;
        if (y + h + 2 >= GH || x + w + 2 > GW) continue;
        for (int j = -4; j < h + 2; j += 2) for (int i = -2; i < w + 2; i++) ok &= T(x + i, y + j) == EARTH;
        if (!ok) continue;
        for (int j = -2; j < h + 2; j++) for (int i = -2; i < w + 2; i++) C(x + i, y + j) = (u8)(EARTH | (i >= 0 && i < w && j >= 0 && j < h && it[k].b[j * ((w + 7) / 8) + (i >> 3)] >> (7 - (i & 7)) & 1 ? PEBBLE : 0));
        n++;
    }
}
static void round_new(void) {
    int ya, yb, m = (int)((float)GW * INSET);
    world_new(m, GW + 1 - m, &ya, &yb);
    npuff = 0; for (int i = 0; i < 24; i++) hot[i].t = 0;
    kettle_new(&K[0], 0, (float)m + 0.5f, (float)ya); kettle_new(&K[1], 1, (float)(GW + 1 - m) + 0.5f, (float)yb);
    K[1].look = two && mode == PLAY ? L_CHECK : RIVAL[rival].look;
    if (mode == TITLE) { ai_new(&ai[0], 0.6f); ai_new(&ai[1], 0.6f); } else ai_rival(&ai[1], rival);
    mode_time = 0; armed = 0;
}
static void new_round(void) { round_new(); sky_begin(mode != TITLE); sky_far(); sky_near(); }
static void setup(int w, int h) {
    GW = w / 2; GH = h / 2;
    if (GW > 248) GW = 248;
    if (GH > 200) GH = 200;
    GW &= ~7; PW = GW * 2; PH = GH * 2; PB = PW / 8; blocks = 0xffffffffu >> (32 - GW / 8); ox = (w - PW) / 2; oy = h - PH;
    SPEED = root((float)GW / 200);
    sound_new();
}
static void game_step(const int *h, const int *t) {
    flowed = 0;
    cells_step(); cells_step(); level_step(); wood_step(); parts_step(); meet();
    for (int i = 0; i < 2; i++) kettle_step(&K[i], h[i], t[i]);
    if (splash_ev > 12) { for (int i = 0; i < np; i++) if (part[i].mass > 1 && part[i].kind == WATER && part[i].age > 8 && part[i].y > 0) {
        int x = (int)part[i].x, y = (int)part[i].y; if (y + 6 < GH && y > 0 && T(x, y + 5) != AIR) { hot[hot_i].x = (short)x; hot[hot_i].t = 90; hot_i = (hot_i + 1) % 24; break; } } }
    hot_step(); steam_step();
}
static int low_place(void) { return place_now == DAM ? SWAMP : DAM; }
static int match_over(void) { return wins[0] >= GOAL || wins[1] >= GOAL; }
static void go(int m, int t) { next_mode = m; next_two = t; next_place = m == TITLE && PH < 200 ? low_place() : (place_now + 1) % NPLACE; wipe = 1; }

TC_EXPORT("init") void init(void) {
    set_fps(30); rng ^= (u32)rndi(0x7fffffff) | 1; setup(width(), height());
    if (save_get(0, &rival, 1) != 0 || rival >= NRIVAL) rival = 0;
    mode = TITLE; if (PH < 200) place_now = DAM;
    new_round();
}

TC_EXPORT("update") void update(void) {
    int h[2] = {0, 0}, t[2] = {0, 0};
    sound_fill();                                   /* Fill the sound ring first, for even timing. The ring holds only 1.25 frames, and a long update before this call can empty the ring. */
    tick++; mode_time++;
    const int over = K[0].ko || K[1].ko, over_t = K[0].ko_t > K[1].ko_t ? K[0].ko_t : K[1].ko_t, a = btnp(BTN_A, -1, 0) || btnp(BTN_START, -1, 0), b = btnp(BTN_B, -1, 0);
    if (mode == TITLE) {
        for (int i = 0; i < 2; i++) ai_step(&ai[i], &K[i], &K[!i], &h[i], &t[i]);
        if (!wipe && (a || b)) { wins[0] = wins[1] = 0; go(PLAY, !a); next_place = HILLS; }
        else if (!wipe && over && over_t > 110) go(TITLE, 0);
    } else {
        int ab = btn(BTN_A) || btn(BTN_B), lr = btn(BTN_LEFT) || btn(BTN_RIGHT);
        if (!ab && !lr) armed = 1;
        t[0] = btn(BTN_UP) - btn(BTN_DOWN);
        if (two) { h[0] = lr; h[1] = btn(BTN_A) || btn(BTN_Y); t[1] = btn(BTN_X) - btn(BTN_B); }
        else { h[0] = ab || lr; ai_step(&ai[1], &K[1], &K[0], &h[1], &t[1]); }
        if (!armed) h[0] = 0;
        for (int i = 0; i < 2; i++) { used_aim[i] += t[i] != 0; used_boil[i] += h[i]; }
        if (over && over_t == 40) {
            if (!K[0].ko) wins[0]++;
            if (!K[1].ko) wins[1]++;
            if (!two && wins[0] == GOAL) { rival = (u8)((rival + 1) % NRIVAL); save_put(0, &rival, 1); }
        }
        if (!wipe && over && over_t > 55 && (a || b)) {
            if (b) go(TITLE, 0);
            else { go(PLAY, two); if (match_over()) { wins[0] = wins[1] = 0; if (!two && !K[0].ko && rival == 0) go(TITLE, 0); } }
        }
    }
    if (wipe) {
        wipe++;
        if (wipe == SHUT0 + 1) { mode = next_mode; two = next_two; place_now = next_place; round_new(); h[0] = h[1] = 0; }
        else if (wipe == SHUT0 + 2) sky_begin(mode != TITLE); else if (wipe == SHUT0 + 3) sky_far(); else if (wipe == SHUT0 + 4) sky_near();
        if (wipe > 32) wipe = 0;
    }
    if (wipe <= SHUT0 || wipe > SHUT0 + 4) game_step(h, t);
    sound_events(); sound_fill();
}

static void bits(const u8 *b, int w, int h, int x, int y, int ink) {
    int nb = (w + 7) / 8;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (b[j * nb + (i >> 3)] >> (7 - (i & 7)) & 1) dot(x + i, y + j, ink);
}
static void sign(const u8 *b, int w, int h, int x, int y) {
    x -= w / 2; y -= h / 2;
    for (int d = 0; d < 9; d++) if (d != 4) bits(b, w, h, x + (d % 3 - 1) * 2, y + (d / 3 - 1) * 2, 0);
    bits(b, w, h, x, y, 1);
}
static void box(int x0, int y0, int x1, int y1, int w) { for (int y = y0; y <= y1; y++) if (y < y0 + w || y > y1 - w) hs(y, x0, x1, 1); else { hs(y, x0, x1, 1); hs(y, x0 + w, x1 - w, 0); } }
static void over_kettle(const Kettle *k, const u8 *b, int w, int h, int dx, int dy) { int x = flo(PX(k->x)) + dx, y = flo(PY(k->y - 50 * k->s)); if (y < 20) y = 20; sign(b, w, h, x, y + dy); }
#define SIGN(n) n, n##_W, n##_H
static void draw_wipe(void) {
    float r = (float)(wipe < 16 ? wipe : 32 - wipe) / 15 * ((float)PH * 0.26f > (float)PW * 0.16f ? (float)PH * 0.26f : (float)PW * 0.16f);
    for (int p = 0; p < 2; p++) for (int j = 0; j < 5; j++) for (int i = 0; i < 6; i++) { float d = r * 1.12f - (float)((i * 5 + j * 3) % 7) * 2; if (d > 3) disc((float)(PW * i) / 5 + (float)(j % 2) * (float)PW / 10 - (float)PW / 40, (float)(PH * j) / 4, d - (float)p * 1.5f, !p); }
}
static void draw_all(void) {
    draw_cells();
    draw_kettle(&K[0], &K[1]); draw_kettle(&K[1], &K[0]);
    if (wipe < 9 || wipe > 23) { draw_parts(); draw_steam(); }
    draw_lid(&K[0]); draw_lid(&K[1]);
    if (mode == TITLE) {
        int w = LOGO_W + 26, x = (PW - w) / 2, y = 4;
        box(x - 2, y - 2, x + w + 1, y + LOGO_H + 13, 2); box(x + 2, y + 2, x + w - 3, y + LOGO_H + 9, 1); bits(LOGO, LOGO_W, LOGO_H, x + 13, y + 6, 1);
        y = PH - 25; x = PW / 2;
        box(x - 104, y - 21, x + 104, y + 20, 1);
        for (int i = 0; i < 2; i++) {
            Kettle k = {0}, o = {0}; k.s = o.s = 0.42f; k.f = 1; o.f = -1; k.aim = o.aim = 0.125f; k.grip = o.grip = 1; k.look = L_BLACK; o.look = i ? L_CHECK : RIVAL[rival].look;
            int c = x - 98 + i * 104; k.x = (float)c / 2 + 20; o.x = (float)c / 2 + (i ? 39 : 39); k.y = o.y = (float)(y + 13) / 2; k.smirk = i; o.smirk = i;
            sign(i ? BT_B : BT_A, BT_A_W, BT_A_H, c + 11, y);
            draw_kettle(&k, &o); if (i) draw_kettle(&o, &k);
        }
    } else {
        for (int i = 0; i < 2; i++) for (int j = 0; j < GOAL; j++) {
            int x = i ? PW - 17 - j * 26 : 16 + j * 26;
            if (j < wins[i]) sign(SIGN(SCORE), x, 15 - (match_over() && wins[i] == GOAL ? flo(4 * fabs1(fsin((float)(tick + j * 4) / 24))) : 0)); else sign(SIGN(SAUCER), x, 23);
        }
        const int over = K[0].ko || K[1].ko, ot = K[0].ko_t > K[1].ko_t ? K[0].ko_t : K[1].ko_t;
        for (int i = 0; i < (two ? 2 : 1) && !over; i++) {
            const Kettle *k = &K[i]; const int press = mode_time / 12 & 1;
            if (used_boil[i] < 25) { if (i || !two) over_kettle(k, SIGN(BT_A), 0, press * 2); else over_kettle(k, SIGN(PAD_LR), 0, press * 2); }
            else if (used_aim[i] < 12) { if (i) { over_kettle(k, SIGN(BT_X), -12, 0); over_kettle(k, SIGN(BT_B), 12, 0); } else over_kettle(k, SIGN(PAD_UD), 0, 0); }
        }
        if (over && ot > 55 && ot / 14 % 3) over_kettle(&K[K[0].ko != 0], SIGN(BT_A), 0, 0);
    }
    if (wipe) draw_wipe();
}
TC_EXPORT("draw") void draw(void) {
    if (wipe >= SHUT0 && wipe <= SHUT1) { if (wipe == SHUT1) draw_cells(); cls(0); return; }
    if (ox | oy) cls(0);
    draw_all(); present(ox, oy);
}
