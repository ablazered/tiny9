#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#define exit tc_exit
#define clock tc_clock
#define srand tc_srand
#define frame tc_frame
#define memcpy game_memcpy
#define memset game_memset
#include "../src/main.c"
#undef exit
static int SW = 400, SH = 240, held, pressed, saved = -1, failed;
int width(void) { return SW; } int height(void) { return SH; } int set_fps(int f) { return f; } int rndi(int n) { return 12345 % n; }
int btn(int i) { return held >> i & 1; } int btnp(int i, int a, int b) { return pressed >> i & 1; }
int save_get(int o, void *p, int n) { if (saved < 0) return -1; *(u8 *)p = (u8)saved; return 0; } int save_put(int o, const void *p, int n) { saved = *(const u8 *)p; return 0; }
void cls(int c) {} void blit(const void *s, int w, int h, int x, int y, int f) {} int pcm_free(void) { return 736; } int pcm_push(const void *s, int n) { return n / 2; }

static void amounts(int *w, int *e) {
    *w = *e = 0;
    for (int y = 0; y < GH; y++) for (int x = 1; x <= GW; x++) { int t = T(x, y); *w += t == WATER || t == MUD; *e += t == EARTH || t == MUD; }
    for (int i = 0; i < np; i++) { int k = part[i].kind; if (k == WATER || k == MUD) *w += part[i].mass; if (k == EARTH || k == MUD) *e += part[i].mass; }
}
static void check(int ok, const char *what) { if (!ok) { printf("FAIL %dx%d place %d: %s\n", SW, SH, place_now, what); failed = 1; } }
static void rounds(void) {
    setup(SW, SH); int longest = 0;
    for (int g = 0; g < 4 * NPLACE; g++) {
        int w0, e0, w, e, p0, f = 0; rng = (u32)g * 7919u + 12345u; mode = PLAY; two = 0; wipe = 0; place_now = g % NPLACE; rival = (u8)(g % NRIVAL); new_round(); ai_new(&ai[0], 0.5f);
        amounts(&w0, &e0); p0 = poured;
        for (; f < 30 * 300 && !K[0].ko && !K[1].ko; f++) {
            int h[2], t[2]; for (int i = 0; i < 2; i++) ai_step(&ai[i], &K[i], &K[!i], &h[i], &t[i]);
            tick++; game_step(h, t); if (f % 8 == 0) draw();
            for (int i = 0; i < 2; i++) { float x, y; to_world(&K[i], (float)K[i].f * 33 * K[i].s, 8 * K[i].s, &x, &y); if (x < -1 || x > (float)GW + 3) { check(0, "a spout left the picture"); f = 99999; } }
        }
        amounts(&w, &e); check(K[0].ko || K[1].ko, "the round does not end"); check(e == e0, "earth was lost"); check(w - w0 == poured - p0, "water was lost"); if (f > longest) longest = f;
    }
    printf("rounds on %dx%d: longest %d s\n", SW, SH, longest / 30);
}
static void match(void) {
    init(); check(mode == TITLE, "no title"); int seen = 0, ends = 0, was = 0; Ai me; ai_new(&me, 1); pressed = 1 << BTN_A;
    for (int f = 0; f < 400000; f++) {
        update(); pressed = held = 0;
        if (wipe == SHUT0 + 1) ai_new(&me, 1);
        if (mode == TITLE) { if (seen && !wipe) break; continue; }
        seen |= 1 << place_now; int h, t; ai_step(&me, &K[0], &K[1], &h, &t); held = (h ? 1 << BTN_A : 0) | (t ? 1 << (t > 0 ? BTN_UP : BTN_DOWN) : 0);
        int o = K[0].ko ? K[0].ko_t : K[1].ko_t; if (o == 60 && was != 60) { pressed = 1 << BTN_A; ends++; } was = o;
    }
    check(mode == TITLE && seen == (1 << NPLACE) - 1, "the match did not go through all places back to the title"); check(saved == 0, "the save does not hold the first rival again");
    printf("match: %d rounds to the end\n", ends);
}
int main(void) {
    static const int Z[4][2] = {{400, 240}, {384, 168}, {400, 300}, {480, 320}};
    for (int i = 0; i < 4; i++) { SW = Z[i][0]; SH = Z[i][1]; rounds(); }
    SW = 400; SH = 240; match(); return failed;
}
