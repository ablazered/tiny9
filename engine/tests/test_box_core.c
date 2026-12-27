#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "test.h"
#include "algo.h"
#include "algo_cost.h"

int test_failures;

#define NEAR(a, b) CHECK(fabsf((float)(a) - (float)(b)) < 1e-4f)

typedef struct { float f[6]; } box6;

static tc_view fview(float *p, uint32_t n) { return (tc_view){(uint8_t *)p, n, TC_AK_F32}; }

typedef struct { float x, y; uint32_t n; float hit[8][TC_HIT_W]; } result;

static result move(box6 *b, uint32_t n, uint32_t stride, int mask, float gx, float gy) {
    result r = {0};
    float pos[2];
    tc_view v = fview(b->f, n * stride);
    tc_box_list bx = {&v, n, stride, mask};
    tc_box_hits h = {&r.hit[0][0], 8, 0, 0};
    tc_boxes_move(&bx, 0, gx, gy, &h, pos);
    r.x = pos[0]; r.y = pos[1]; r.n = h.n;
    return r;
}

static void set6(box6 *b, int k, float x, float y, float w, float h, int type, int layer) { b[k] = (box6){{x, y, w, h, (float)type, (float)layer}}; }

static void test_responses(void) {
    box6 b[3];
    set6(b, 0, 0, 0, 8, 8, 0, 1);
    for (int type = 0; type < 5; type++) {
        set6(b, 1, 50, -2, 10, 20, type, 1);
        result r = move(b, 2, 6, -1, 100, 30);
        if (type == TC_BOX_ONEWAY) { CHECK_EQ(r.n, 0); NEAR(r.x, 100); NEAR(r.y, 30); continue; }
        CHECK_EQ(r.n, 1);
        NEAR(r.hit[0][TC_HIT_A], 0); NEAR(r.hit[0][TC_HIT_B], 1); NEAR(r.hit[0][TC_HIT_T], 0.42f); NEAR(r.hit[0][TC_HIT_NX], -1); NEAR(r.hit[0][TC_HIT_NY], 0);
        NEAR(r.hit[0][TC_HIT_X], 42); NEAR(r.hit[0][TC_HIT_Y], 12.6f); NEAR(r.hit[0][TC_HIT_AUX], 0);
        switch (type) {
        case TC_BOX_SLIDE: NEAR(r.x, 42); NEAR(r.y, 30); break;
        case TC_BOX_TOUCH: NEAR(r.x, 42); NEAR(r.y, 12.6f); break;
        case TC_BOX_CROSS: NEAR(r.x, 100); NEAR(r.y, 30); break;
        case TC_BOX_BOUNCE: NEAR(r.x, 42 - 58); NEAR(r.y, 30); break;
        }
    }
    b[1] = (box6){{0, 50, 100, 5, TC_BOX_ONEWAY, 1}};
    set6(b, 0, 10, 40, 8, 8, 0, 1);
    result r = move(b, 2, 6, -1, 10, 60);
    CHECK_EQ(r.n, 1); NEAR(r.y, 42); NEAR(r.hit[0][TC_HIT_NY], -1);
    set6(b, 0, 10, 52, 8, 8, 0, 1);
    r = move(b, 2, 6, -1, 10, 80); CHECK_EQ(r.n, 0); NEAR(r.y, 80);
    set6(b, 0, 10, 44, 8, 8, 0, 1);
    r = move(b, 2, 6, -1, 10, 30); CHECK_EQ(r.n, 0); NEAR(r.y, 30);
    set6(b, 0, 10, 41.9f, 8, 8, 0, 1);
    r = move(b, 2, 6, -1, 10, 60); CHECK_EQ(r.n, 1); NEAR(r.y, 42);
    set6(b, 0, 10, 42.1f, 8, 8, 0, 1);
    r = move(b, 2, 6, -1, 10, 60); CHECK_EQ(r.n, 0);
}

static void test_inside_and_edges(void) {
    box6 b[3];
    set6(b, 0, 3, 3, 8, 8, 0, 1); set6(b, 1, 0, 0, 10, 10, 0, 1);
    result r = move(b, 2, 6, -1, 5, 3);
    CHECK_EQ(r.n, 0); NEAR(r.x, 5); NEAR(r.y, 3);
    r = move(b, 2, 6, -1, 1, 3);
    CHECK_EQ(r.n, 1); NEAR(r.x, 3); NEAR(r.y, 3); NEAR(r.hit[0][TC_HIT_T], 0); NEAR(r.hit[0][TC_HIT_NX], 1); NEAR(r.hit[0][TC_HIT_X], 3);
    r = move(b, 2, 6, -1, 3, 3); CHECK_EQ(r.n, 0); NEAR(r.x, 3);
    set6(b, 1, 0, 0, 10, 10, TC_BOX_CROSS, 1);
    r = move(b, 2, 6, -1, 5, 3); CHECK_EQ(r.n, 1); NEAR(r.hit[0][TC_HIT_T], 0);
    set6(b, 0, 0, 0, 0, 0, 0, 1); set6(b, 1, 50, -5, 10, 10, 0, 1);
    r = move(b, 2, 6, -1, 100, 0); CHECK_EQ(r.n, 1); NEAR(r.x, 50);
    set6(b, 1, 50, 0, 10, 10, 0, 1);
    r = move(b, 2, 6, -1, 100, 0); CHECK_EQ(r.n, 0); NEAR(r.x, 100);
    set6(b, 0, 10, -50, 8, 8, 0, 1); set6(b, 1, 0, 0, 10, 100, 0, 1); set6(b, 2, 18, 0, 10, 100, 0, 1);
    r = move(b, 3, 6, -1, 10, 150); CHECK_EQ(r.n, 0); NEAR(r.y, 150);
    set6(b, 0, 0, 0, 8, 8, 0, 1); set6(b, 1, 20, 0, 10, 8, TC_BOX_CROSS, 1);
    r = move(b, 2, 6, -1, 100, 0); CHECK_EQ(r.n, 1); NEAR(r.hit[0][TC_HIT_T], 0.12f); NEAR(r.x, 100);
    box6 keep[3]; memcpy(keep, b, sizeof keep);
    move(b, 2, 6, -1, 100, 0); CHECK(!memcmp(keep, b, sizeof keep));
    r = move(b, 2, 6, -1, NAN, 0); CHECK_EQ(r.n, 0); NEAR(r.x, 0);
    b[1].f[0] = NAN; r = move(b, 2, 6, -1, 100, 0); CHECK_EQ(r.n, 0); NEAR(r.x, 100);
    set6(b, 1, 20, 0, 0, 10, 0, 1); r = move(b, 2, 6, -1, 100, 0); CHECK_EQ(r.n, 0);
    set6(b, 1, 20, 0, 10, 8, 0, 1); b[0].f[1] = NAN;
    r = move(b, 2, 6, -1, 100, 0); CHECK_EQ(r.n, 0);
}

static void test_masks_and_stride(void) {
    box6 b[4];
    set6(b, 0, 0, 0, 8, 8, 0, 1); set6(b, 1, 20, 0, 10, 8, TC_BOX_TOUCH, 2); set6(b, 2, 50, 0, 10, 8, TC_BOX_TOUCH, 4);
    result r = move(b, 3, 6, -1, 100, 0); CHECK_EQ(r.n, 1); NEAR(r.x, 12);
    r = move(b, 3, 6, 4, 100, 0); CHECK_EQ(r.n, 1); NEAR(r.x, 42);
    r = move(b, 3, 6, 6, 100, 0); NEAR(r.x, 12);
    r = move(b, 3, 6, 8, 100, 0); CHECK_EQ(r.n, 0); NEAR(r.x, 100);
    set6(b, 1, 20, 0, 10, 8, TC_BOX_TOUCH, 0);
    r = move(b, 3, 6, 4, 100, 0); NEAR(r.x, 42);
    r = move(b, 3, 6, 0, 100, 0); CHECK_EQ(r.n, 0);
    r = move(b, 3, 6, -1, 100, 0); NEAR(r.x, 12);
    float s4[12] = {0, 0, 8, 8, 20, 0, 10, 8, 50, 0, 10, 8};
    tc_view v = fview(s4, 12);
    tc_box_list bx = {&v, 3, 4, 0};
    tc_box_hits h = {NULL, 0, 0, 0};
    float pos[2];
    tc_boxes_move(&bx, 0, 100, 0, &h, pos);
    CHECK_EQ(h.n, 1); NEAR(pos[0], 12);
}

static void test_order(void) {
    box6 b[4];
    float expect_t;
    set6(b, 0, 0, 2, 8, 8, 0, 1);
    set6(b, 1, 50, 0, 10, 4, TC_BOX_CROSS, 1);
    set6(b, 2, 50, 4, 10, 4, TC_BOX_CROSS, 1);
    result r = move(b, 3, 6, -1, 100, 2);
    CHECK_EQ(r.n, 2); NEAR(r.hit[0][TC_HIT_B], 2); NEAR(r.hit[1][TC_HIT_B], 1);
    set6(b, 3, 50, 8, 10, 4, TC_BOX_CROSS, 1);
    set6(b, 1, 50, 0, 10, 4, TC_BOX_CROSS, 1); set6(b, 2, 50, 20, 10, 4, TC_BOX_CROSS, 1);
    r = move(b, 4, 6, -1, 100, 2); CHECK_EQ(r.n, 2); NEAR(r.hit[0][TC_HIT_B], 1); NEAR(r.hit[1][TC_HIT_B], 3);
    set6(b, 2, 70, 0, 10, 20, TC_BOX_CROSS, 1);
    r = move(b, 4, 6, -1, 100, 2); expect_t = r.hit[2][TC_HIT_T]; CHECK_EQ(r.n, 3); NEAR(r.hit[2][TC_HIT_B], 2); CHECK(expect_t > r.hit[1][TC_HIT_T]);
    set6(b, 0, 0, 0, 8, 8, 0, 1); set6(b, 1, 20, -10, 10, 30, TC_BOX_BOUNCE, 1);
    r = move(b, 2, 6, -1, 100, 0); CHECK_EQ(r.n, 1); NEAR(r.x, 12 - 88);
}

static void test_corner_and_tunnel(void) {
    box6 b[3];
    set6(b, 0, 30, 30, 8, 8, 0, 1); set6(b, 1, 50, 0, 10, 50, 0, 1); set6(b, 2, 0, 50, 100, 10, 0, 1);
    result r = move(b, 3, 6, -1, 80, 70);
    CHECK_EQ(r.n, 2); NEAR(r.x, 42); NEAR(r.y, 42);
    NEAR(r.hit[0][TC_HIT_B], 1); NEAR(r.hit[0][TC_HIT_NX], -1); NEAR(r.hit[1][TC_HIT_B], 2); NEAR(r.hit[1][TC_HIT_NY], -1);
    NEAR(r.hit[1][TC_HIT_X], 42); NEAR(r.hit[1][TC_HIT_Y], 42);
    set6(b, 0, 30, 30, 8, 8, 0, 1);
    r = move(b, 3, 6, -1, 80, 80); NEAR(r.x, 42); NEAR(r.y, 42);
    set6(b, 0, 0, 0, 8, 8, 0, 1); set6(b, 1, 5000, -10, 1, 20, 0, 1);
    r = move(b, 2, 6, -1, 10000, 0); CHECK_EQ(r.n, 1); NEAR(r.x, 4992);
}

static void test_resting(void) {
    for (int keep_speed = 0; keep_speed < 2; keep_speed++) {
        box6 b[2];
        set6(b, 0, 10.37f, 92.13f, 8, 8, 0, 1); set6(b, 1, 0, 100.25f, 200, 10, 0, 1);
        float vy = 0, y_rest = 100.25f - 8.0f;
        for (int frame = 0; frame < 1000; frame++) {
            vy += 0.31f;
            result r = move(b, 2, 6, -1, b[0].f[0] + 0.1f * (frame % 3 - 1), b[0].f[1] + vy);
            b[0].f[0] = r.x; b[0].f[1] = r.y;
            if (!keep_speed) {
                if (r.n) vy = 0;
            } else if (vy > 400) vy = 400;
            if (frame >= 30) {
                CHECK_EQ(r.n, 1); CHECK(r.hit[0][TC_HIT_T] == 0.0f); CHECK(r.y == y_rest);
                if (r.y != y_rest || r.hit[0][TC_HIT_T] != 0.0f) { printf("  frame %d: y %.9g t %g hits %u\n", frame, r.y, r.hit[0][TC_HIT_T], r.n); break; }
            }
        }
    }
}

static void test_epsilon(void) {
    box6 b[2];
    set6(b, 1, 0, 100.25f, 200, 10, 0, 1);
    float starts[5] = {92.25f - 0.0005f, 92.25f + 0.0005f, nextafterf(92.25f, 0.0f), nextafterf(92.25f, 200.0f), 92.25f};
    for (int k = 0; k < 5; k++) {
        set6(b, 0, 10, starts[k], 8, 8, 0, 1);
        result r = move(b, 2, 6, -1, 10, starts[k] + 3);
        CHECK_EQ(r.n, 1); CHECK(r.y == 92.25f); CHECK(r.hit[0][TC_HIT_T] == 0.0f); CHECK(r.hit[0][TC_HIT_NY] == -1.0f);
    }
    set6(b, 0, 10, 92.25f - 0.002f, 8, 8, 0, 1);
    result r = move(b, 2, 6, -1, 10, 92.25f + 3);
    CHECK_EQ(r.n, 1); CHECK(r.hit[0][TC_HIT_T] > 0.0f); CHECK(r.y == 92.25f);
    set6(b, 1, 18.0005f, 0, 10, 200, 0, 1);
    set6(b, 0, 10, 0, 8, 8, 0, 1);
    r = move(b, 2, 6, -1, 10, 100); CHECK_EQ(r.n, 0); CHECK(r.y == 100.0f);
}

static void test_box_query(void) {
    float f[24] = {0, 0, 10, 10, 20, 0, 10, 10, 5, 5, 4, 0, 8, 8, 4, 4, 0, 0, 0, 0, -5, -5, 10, 10};
    tc_view v = fview(f, 24);
    tc_box_list bx = {&v, 6, 4, -1};
    float out[3 * TC_HIT_W];
    tc_box_hits h = {out, 3, 0, 0};
    tc_box_query(&bx, 8, 8, 4, 4, &h);
    CHECK_EQ(h.n, 2); NEAR(out[TC_HIT_A], -1); NEAR(out[TC_HIT_B], 0); NEAR(out[TC_HIT_T], 0); NEAR(out[TC_HIT_X], 8); NEAR(out[TC_HIT_Y], 8);
    NEAR(out[TC_HIT_NX], 1); NEAR(out[TC_HIT_NY], 0);
    NEAR(out[TC_HIT_B + TC_HIT_W], 3);
    tc_box_query(&bx, 20, 0, 5, 5, &h); CHECK_EQ(h.n, 1);
    tc_box_query(&bx, 10, 0, 10, 8, &h); CHECK_EQ(h.n, 0);
    tc_box_query(&bx, 5, 5, 0, 0, &h); CHECK_EQ(h.n, 1);
    tc_box_query(&bx, 0, 5, 0, 0, &h); CHECK_EQ(h.n, 0);
    h = (tc_box_hits){NULL, 0, 0, 0};
    tc_box_query(&bx, 5, 5, 0, 0, &h); CHECK_EQ(h.n, 1);
    tc_box_hits small = {out, 1, 0, 0};
    tc_box_query(&bx, 0, 0, 100, 100, &small); CHECK_EQ(small.n, 1); CHECK(small.full);
    tc_box_query(&bx, NAN, 0, 4, 4, &h); CHECK_EQ(h.n, 0);
}

static void test_segs_boxes(void) {
    float segs[4 * 4] = {0, 5, 30, 5,   0, 5, 30, 25,   12, 5, 40, 5,   0, 0, 0, 0}, boxes[4 * 4] = {10, 0, 10, 10,   25, 0, 10, 10,   0, 20, 0, 5,   10, 12, 5, 5};
    tc_view sv = fview(segs, 16), bv = fview(boxes, 16);
    tc_box_list bl = {&bv, 4, 4, -1};
    float out[8 * TC_HIT_W];
    _Alignas(8) char scratch[4 * 24 + 8];
    CHECK(tc_segs_boxes_scratch(4) <= sizeof scratch);
    tc_box_hits h = {out, 8, 0, 0};
    tc_segs_boxes(&sv, 3, 4, &bl, TC_SEG_ALL, &h, scratch, NULL);
    CHECK_EQ(h.n, 5);
    NEAR(out[TC_HIT_A], 0); NEAR(out[TC_HIT_B], 0); NEAR(out[TC_HIT_T], 1.0f / 3.0f); NEAR(out[TC_HIT_NX], -1); NEAR(out[TC_HIT_AUX], 2.0f / 3.0f); NEAR(out[TC_HIT_X], 10); NEAR(out[TC_HIT_Y], 5);
    NEAR(out[TC_HIT_W + TC_HIT_B], 1); NEAR(out[TC_HIT_W + TC_HIT_T], 25.0f / 30.0f);
    NEAR(out[2 * TC_HIT_W + TC_HIT_A], 1); NEAR(out[2 * TC_HIT_W + TC_HIT_B], 3); NEAR(out[2 * TC_HIT_W + TC_HIT_T], 0.35f); NEAR(out[2 * TC_HIT_W + TC_HIT_NY], -1);
    NEAR(out[3 * TC_HIT_W + TC_HIT_A], 2); NEAR(out[3 * TC_HIT_W + TC_HIT_B], 0); NEAR(out[3 * TC_HIT_W + TC_HIT_T], 0); NEAR(out[3 * TC_HIT_W + TC_HIT_NX], -1);
    NEAR(out[4 * TC_HIT_W + TC_HIT_B], 1);
    tc_segs_boxes(&sv, 3, 4, &bl, 0, &h, scratch, NULL);
    CHECK_EQ(h.n, 3); NEAR(out[TC_HIT_B + TC_HIT_W], 3);
    float delta[4] = {0, 5, 30, 0};
    tc_view dv = fview(delta, 4);
    tc_segs_boxes(&dv, 1, 4, &bl, TC_SEG_ALL | TC_SEG_DELTA, &h, scratch, NULL); CHECK_EQ(h.n, 2);
    tc_box_hits count = {NULL, 0, 0, 0};
    tc_segs_boxes(&sv, 3, 4, &bl, TC_SEG_ALL, &count, scratch, NULL); CHECK_EQ(count.n, 5);
    float graze[4] = {0, 10, 30, 10};
    dv = fview(graze, 4); tc_segs_boxes(&dv, 1, 4, &bl, TC_SEG_ALL, &h, scratch, NULL); CHECK_EQ(h.n, 0);
    tc_box_hits cap1 = {out, 1, 0, 0};
    tc_segs_boxes(&sv, 3, 4, &bl, TC_SEG_ALL, &cap1, scratch, NULL); CHECK_EQ(cap1.n, 1); CHECK(cap1.full);
    float typed[4 * 6] = {10, 0, 10, 10, TC_BOX_ONEWAY, 1,   25, 0, 10, 10, TC_BOX_CROSS, 2,   0, 20, 0, 5, 0, 1,   10, 12, 5, 5, TC_BOX_TOUCH, 0};
    tc_view tv = fview(typed, 24);
    tc_box_list tl = {&tv, 4, 6, -1};
    tc_segs_boxes(&sv, 3, 4, &tl, TC_SEG_ALL, &h, scratch, NULL); CHECK_EQ(h.n, 5);
    tl.mask = 2; tc_segs_boxes(&sv, 3, 4, &tl, TC_SEG_ALL, &h, scratch, NULL);
    CHECK_EQ(h.n, 2); NEAR(out[TC_HIT_B], 1); NEAR(out[TC_HIT_W + TC_HIT_A], 2); NEAR(out[TC_HIT_W + TC_HIT_B], 1);
    tl.mask = 1; tc_segs_boxes(&sv, 3, 4, &tl, TC_SEG_ALL, &h, scratch, NULL);
    CHECK_EQ(h.n, 2); NEAR(out[TC_HIT_B], 0); NEAR(out[TC_HIT_W + TC_HIT_B], 0);
    tl.mask = 0; tc_segs_boxes(&sv, 3, 4, &tl, TC_SEG_ALL, &h, scratch, NULL); CHECK_EQ(h.n, 0);
    tl.mask = 3; tc_segs_boxes(&sv, 3, 4, &tl, 0, &h, scratch, NULL); CHECK_EQ(h.n, 2);
    bl.mask = 2; tc_segs_boxes(&sv, 3, 4, &bl, TC_SEG_ALL, &h, scratch, NULL); CHECK_EQ(h.n, 5);
}

static uint32_t rng_state = 99;
static uint32_t rnd32(void) { rng_state = rng_state * 1664525u + 1013904223u; return rng_state >> 8; }

typedef struct { const uint8_t *g; int w, h, cell, mask, oneway, outside; } rgrid;

static int ref_solid(const rgrid *r, int cx, int cy, int vertical, int dir) {
    if (cx < 0 || cy < 0 || cx >= r->w || cy >= r->h) return r->outside;
    int v = r->g[cy * r->w + cx];
    if (r->oneway && (v & r->oneway)) return vertical && dir > 0;
    return (v & r->mask) != 0;
}

static int fdiv(int a, int b) { return a / b - (a % b != 0 && (a < 0) != (b < 0)); }

static int ref_axis(const rgrid *r, int *x, int *y, int bw, int bh, int d, int horiz) {
    int hit = 0, dir = d > 0 ? 1 : -1;
    for (int s = 0; s < (d < 0 ? -d : d) && !hit; s++) {
        int lead = horiz ? (dir > 0 ? *x + bw - 1 : *x) : (dir > 0 ? *y + bh - 1 : *y), next = lead + dir;
        if (fdiv(next, r->cell) != fdiv(lead, r->cell)) {
            int a0 = fdiv(horiz ? *y : *x, r->cell), a1 = fdiv(horiz ? *y + bh - 1 : *x + bw - 1, r->cell), blocked = 0;
            for (int a = a0; a <= a1 && !blocked; a++) blocked = horiz ? ref_solid(r, fdiv(next, r->cell), a, 0, dir) : ref_solid(r, a, fdiv(next, r->cell), 1, dir);
            if (blocked) { hit = dir; break; }
        }
        if (horiz) *x += dir; else *y += dir;
    }
    return hit;
}

static void test_gridmove(void) {
    int bad = 0, hits = 0;
    for (int round = 0; round < 3000; round++) {
        int cell = round % 3 == 0 ? 8 : round % 3 == 1 ? 5 : 16, w = 3 + (int)(rnd32() % 10), h = 3 + (int)(rnd32() % 8);
        uint8_t g[13 * 11];
        for (int i = 0; i < w * h; i++) g[i] = (uint8_t)(rnd32() % 4 == 0 ? 1 + rnd32() % 3 : 0);
        int mask = round % 4 == 0 ? -1 : round % 4 == 1 ? 1 : round % 4 == 2 ? 2 : 3, oneway = round % 5 == 0 ? 4 : 0, outside = round % 4 == 2 || round % 7 == 0;
        if (oneway) for (int i = 0; i < w * h; i++) if (rnd32() % 5 == 0) g[i] |= 4;
        rgrid ref = {g, w, h, cell, mask, oneway, outside};
        tc_view gv = {g, (uint32_t)(w * h), TC_AK_U8};
        tc_cellgrid c = {&gv, w, h, cell, mask, oneway, outside};
        int x = (int)(rnd32() % (uint32_t)(w * cell + 20)) - 10, y = (int)(rnd32() % (uint32_t)(h * cell + 20)) - 10, bw = 1 + (int)(rnd32() % 14), bh = 1 + (int)(rnd32() % 14);
        int dx = (int)(rnd32() % 61) - 30, dy = (int)(rnd32() % 61) - 30, rx = x, ry = y;
        float o[4];
        const float in[6] = {(float)x, (float)y, (float)bw, (float)bh, (float)dx, (float)dy};
        int hx = ref_axis(&ref, &rx, &ry, bw, bh, dx, 1), hy = ref_axis(&ref, &rx, &ry, bw, bh, dy, 0);
        tc_gridmove(&c, in, o);
        if ((int)o[0] != rx || (int)o[1] != ry || (int)o[2] != hx || (int)o[3] != hy) {
            if (bad++ < 5) printf("  gridmove round %d: cell %d mask %d oneway %d outside %d box %d,%d %dx%d move %d,%d: got %d,%d hit %d,%d want %d,%d hit %d,%d\n", round, cell, mask, oneway, outside, x, y, bw, bh, dx, dy,
                                  (int)o[0], (int)o[1], (int)o[2], (int)o[3], rx, ry, hx, hy);
        }
        hits += hx != 0 || hy != 0;
    }
    CHECK_EQ(bad, 0);
    CHECK(hits > 300);
    uint8_t g[4] = {0, 0, 0, 0};
    tc_view gv = {g, 4, TC_AK_U8};
    tc_cellgrid c = {&gv, 2, 2, 8, -1, 0, 1};
    float o[4];
    const float far_[6] = {2, 2, 4, 4, 1e9f, 0};
    tc_gridmove(&c, far_, o); CHECK_EQ(o[0], 16 - 4); CHECK_EQ(o[2], 1);
    c.outside = 0; tc_gridmove(&c, far_, o); CHECK_EQ(o[0], 1000000000); CHECK_EQ(o[2], 0);
    for (int i = 0; i < 400; i++) {
        const float sp = (float)(1 + rnd32() % 4000) / 997.0f, bw2 = 1.0f + (float)(rnd32() % 60) / 8.0f; float v[6] = {8.5f, 0, bw2, 6, sp, 0}, r[4] = {0}; int n = 0;
        uint8_t wall[6] = {0, 0, 0, 0, 1, 0}; tc_view wv = {wall, 6, TC_AK_U8}; const tc_cellgrid wc = {&wv, 6, 1, 8, -1, 0, 0};
        do { tc_gridmove(&wc, v, r); CHECK(r[0] + bw2 <= 32.0f && (r[2] == 1 || r[0] > v[0])); v[0] = r[0]; } while (r[2] == 0 && ++n < 40000);
        CHECK(r[2] == 1 && r[0] == 32.0f - bw2);
        tc_gridmove(&wc, v, r); CHECK(r[2] == 1 && r[0] == 32.0f - bw2);
        v[4] = -sp; tc_gridmove(&wc, v, r); CHECK(r[2] == 0 && r[0] < v[0]);
    }
    int64_t cx, cy;
    CHECK_EQ(tc_gridbox(&c, 0, 0, 16, 16, &cx, &cy), 0); CHECK_EQ(cx, -1);
    g[3] = 1; g[1] = 2;
    CHECK_EQ(tc_gridbox(&c, 4, 4, 8, 8, &cx, &cy), 2); CHECK_EQ(cx, 1); CHECK_EQ(cy, 0);
    CHECK_EQ(tc_gridbox(&c, 8, 8, 8, 8, &cx, &cy), 1); CHECK_EQ(cx, 1); CHECK_EQ(cy, 1);
    c.mask = 0x80; c.outside = 1;
    CHECK_EQ(tc_gridbox(&c, -8, -8, 32, 32, &cx, &cy), 16 - 4); CHECK_EQ(cx, -1); CHECK_EQ(cy, -1);
    c.mask = 1;
    CHECK_EQ(tc_gridbox(&c, 0, 0, 0, 8, &cx, &cy), 0);
}

static void test_vec_collide(void) {
    enum { N = 200, GW = 10, GH = 8 };
    for (int pass = 0; pass < 2; pass++) {
        uint8_t g[GW * GH];
        for (int i = 0; i < GW * GH; i++) g[i] = (uint8_t)(rnd32() % 5 == 0);
        float f[4][N]; int32_t q[4][N];
        for (int i = 0; i < N; i++) {
            f[0][i] = (float)(rnd32() % 100) - 10; f[1][i] = (float)(rnd32() % 80) - 10; f[2][i] = (float)((int)(rnd32() % 9) - 4); f[3][i] = (float)((int)(rnd32() % 9) - 4);
            for (int k = 0; k < 4; k++) q[k][i] = (int32_t)f[k][i];
        }
        tc_view v[4], gv = {g, GW * GH, TC_AK_U8};
        for (int k = 0; k < 4; k++) v[k] = pass ? (tc_view){(uint8_t *)q[k], N, TC_AK_I32} : fview(f[k], N);
        tc_cellgrid c = {&gv, GW, GH, 10, -1, 0, 0};
        float bounce = 0.5f, fr = 0.75f;
        int want_blocked = 0;
        float ref[4][N];
        for (int i = 0; i < N; i++) for (int k = 0; k < 4; k++) ref[k][i] = pass ? (float)q[k][i] : f[k][i];
        for (int i = 0; i < N; i++) {
            float px = ref[0][i], py = ref[1][i], vx = ref[2][i], vy = ref[3][i];
            int ox = (int)floorf((px - vx) / 10), oy = (int)floorf((py - vy) / 10), nx = (int)floorf(px / 10), ny = (int)floorf(py / 10);
            int bx = nx >= 0 && nx < GW && oy >= 0 && oy < GH && g[oy * GW + nx];
            int cx = bx ? ox : nx;
            int by = cx >= 0 && cx < GW && ny >= 0 && ny < GH && g[ny * GW + cx];
            if (bx) px -= vx;
            if (by) py -= vy;
            if (bx || by) {
                want_blocked++;
                vx = vx * (bx ? -bounce : fr); vy = vy * (by ? -bounce : fr);
                if (pass) { vx = floorf(vx); vy = floorf(vy); }
            }
            ref[0][i] = px; ref[1][i] = py; ref[2][i] = vx; ref[3][i] = vy;
        }
        uint32_t got = tc_vec_collide(&v[0], &v[1], &v[2], &v[3], N, &c, bounce, fr);
        CHECK_EQ((int)got, want_blocked);
        int bad = 0;
        for (int i = 0; i < N; i++) for (int k = 0; k < 4; k++) {
            float have = pass ? (float)q[k][i] : f[k][i];
            if (fabsf(have - ref[k][i]) > 1e-4f) { if (bad++ < 5) printf("  vec_collide pass %d body %d array %d: %g, want %g\n", pass, i, k, have, ref[k][i]); }
        }
        CHECK_EQ(bad, 0);
        CHECK(want_blocked > 10);
    }
}

int main(void) {
    test_responses();
    test_inside_and_edges();
    test_masks_and_stride();
    test_order();
    test_corner_and_tunnel();
    test_resting();
    test_epsilon();
    test_box_query();
    test_segs_boxes();
    test_gridmove();
    test_vec_collide();
    if (test_failures) { printf("test_box_core: %d failures\n", test_failures); return 1; }
    printf("test_box_core: boxes_move, box_query, segs_boxes, gridmove, gridbox, vec_collide ok\n");
    return 0;
}
