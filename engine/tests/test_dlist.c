#include "phys.h"
#include <stdlib.h>
#include "run_host.h"
#include "algo.h"
#include "algo_cost.h"
#include "gfx_cost.h"
#include "gfx_list.h"
#include "tc_state.h"

static uint32_t seed = 99;
static int rnd(int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 8) % (uint32_t)n); }

enum { SCREEN_W = 400, SCREEN_H = 240 };

static void model_line(uint8_t *m, const int *l, int on, int period, int *counter, int joint) {
    int x = l[0], y = l[1];
    const int dx = abs(l[2] - l[0]), sx = l[0] < l[2] ? 1 : -1, dy = -abs(l[3] - l[1]), sy = l[1] < l[3] ? 1 : -1;
    int err = dx + dy, first = joint;
    for (;;) {
        if (!first) {
            const int px = x - tc.cam_x, py = y - tc.cam_y;
            if (*counter % period < on && px >= tc.clip_x0 && px < tc.clip_x1 && py >= tc.clip_y0 && py < tc.clip_y1) m[py * SCREEN_W + px] = 1;
            (*counter)++;
        }
        first = 0;
        if (x == l[2] && y == l[3]) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
}

static void test_dash_model(void) {
    enum { N = 40 };
    for (int round = 0; round < 6; round++) {
        release();
        tc_camera(round % 2 ? 5 : 0, round % 2 ? -3 : 0);
        if (round > 1) tc_clip(20, 10, 250, 150);
        static float list[N * 4];
        static int lines[N][4];
        static uint8_t model[SCREEN_W * SCREEN_H];
        const int on = 1 + rnd(5), off = 1 + rnd(5);
        memset(model, 0, sizeof model);
        memset(tc.fb, 0, (size_t)tc.stride * (size_t)tc.h);
        int counter = 0;
        for (int i = 0; i < N; i++) {
            const int joint = i > 0 && i % 3 != 0;
            for (int j = 0; j < 4; j++) lines[i][j] = rnd(520) - 60;
            if (joint) { lines[i][0] = lines[i - 1][2]; lines[i][1] = lines[i - 1][3]; }
            for (int j = 0; j < 4; j++) list[i * 4 + j] = (float)lines[i][j] + (rnd(4) / 4.0f);
            model_line(model, lines[i], on, on + off, &counter, joint);
        }
        tc_view v = {(uint8_t *)list, N * 4, TC_AK_F32};
        CHECK_EQ(tc_dlist_draw(TC_DLIST_LINE, &v, N, 4, -1, on + off * 256), N);
        int bad = 0;
        for (int y = 0; y < SCREEN_H; y++) for (int x = 0; x < SCREEN_W; x++) bad += ((tc.fb[y * tc.stride + x / 8] >> (7 - x % 8)) & 1) != model[y * SCREEN_W + x];
        if (bad) printf("test_dlist: dashed lines round %d (on %d off %d): %d pixels differ from the model\n", round, on, off, bad);
        CHECK_EQ(bad, 0);
    }
}

static void test_dash_phase(void) {
    release();
    tc_dash d = {3, 8, 0, 0};
    tc_line_dash(0, 0, 100000, 0, &d);
    CHECK_EQ(d.phase, 100001 % 8);
    tc_line_dash(-1000, 500, -900, 500, &d);
    CHECK_EQ(d.phase, (100001 + 101) % 8);
    d.phase = 0; d.joint = 1;
    tc_line_dash(5, 5, 5, 5, &d);
    CHECK_EQ(d.phase, 0);
    d.joint = 1;
    tc_line_dash(5, 5, 9, 5, &d);
    CHECK_EQ(d.phase, 4);
}

static uint8_t frame_a[T_PHYS_BYTES], frame_b[T_PHYS_BYTES];

static void frame_of(const char *src, uint8_t *out) {
    run(src);
    CHECK(tc_run_error() == NULL);
    if (tc_run_error()) printf("  error: %s\n", tc_run_error());
    step(0, 3);
    CHECK(tc_run_error() == NULL);
    memcpy(out, tc.fb, sizeof frame_a);
}

static const struct { const char *state; int paper; } STATES[] = {
    {"", 0}, {"camera(7, -3) clip(10, 8, 300, 200)", 0}, {"fillp(0x5a5a)", 0}, {"drawmode(1) fillp(0x3c3c)", 0}, {"drawmode(2)", 7}, {"dither(8)", 0}, {"pattern(3)", 0}, {"fillp(0x5a5a) drawmode(1) camera(-4, 9)", 7}};

static const char *const KINDS[] = {"pset", "line", "rect", "rectfill", "circ", "circfill"};

static void test_lists_equal_single_calls(void) {
    static const char fmt[] =
        "local USE, N, K, COL = %d, 24, '%s', %d\n"
        "local L, s = array(N * 5, 'f32'), 12345\n"
        "local function r(m) s = (s * 1103515245 + 12345) & 0x7fffffff return (s >> 8) %% m end\n"
        "for i = 0, N - 1 do\n"
        "  for j = 0, 3 do L[i * 5 + j] = r(440) - 20 + r(4) / 4 end\n"
        "  if K == 'circ' or K == 'circfill' then L[i * 5 + 2] = r(40) + 0.5 end\n"
        "  L[i * 5 + 4] = 99\n"
        "end\n"
        "function _draw()\n"
        "  cls(%d) %s\n"
        "  if USE == 1 then drawlist(K, L, N, 5, COL)\n"
        "  elseif USE == 0 then for i = 0, N - 1 do\n"
        "    local o = i * 5 local x0, y0, x1, y1 = L[o], L[o + 1], L[o + 2], L[o + 3]\n"
        "    if K == 'pset' then pset(x0, y0, COL) elseif K == 'line' then line(x0, y0, x1, y1, COL) elseif K == 'rect' then rect(x0, y0, x1, y1, COL)\n"
        "    elseif K == 'rectfill' then rectfill(x0, y0, x1, y1, COL) elseif K == 'circ' then circ(x0, y0, x1, COL) else circfill(x0, y0, x1, COL) end\n"
        "  end end\n"
        "end\n";
    static uint8_t blank[T_PHYS_BYTES];
    for (size_t st = 0; st < sizeof STATES / sizeof *STATES; st++)
        for (int k = 0; k < 6; k++)
            for (int col = 6; col <= 9; col += 3) {
                static char src[6144];
                uint8_t *out[3] = {frame_b, frame_a, blank};
                for (int use = 0; use <= 2; use++) {
                    snprintf(src, sizeof src, fmt, use, KINDS[k], col, STATES[st].paper, STATES[st].state);
                    frame_of(src, out[use]);
                }
                const int same = memcmp(frame_a, frame_b, sizeof frame_a) == 0, drew = memcmp(frame_a, blank, sizeof frame_a) != 0;
                if (!same || !drew) printf("test_dlist: %s, color %d, state \"%s\": %s\n", KINDS[k], col, STATES[st].state, same ? "nothing drawn" : "differs from the single calls");
                CHECK(same);
                CHECK(drew);
            }
}

static void test_shapelist_equal_single_calls(void) {
    static const char fmt[] =
        "local USE, M, SAVED = %d, 40, %d\n"
        "local R, s = array(M * 12, 'f32'), 777\n"
        "local function r(m) s = (s * 1103515245 + 12345) & 0x7fffffff return (s >> 8) %% m end\n"
        "local NP = {[0] = 2, 4, 4, 4, 2, 2, 4, 6, 6, 8}\n"
        "for i = 0, M - 1 do local o = i * 12\n"
        "  R[o] = r(10) R[o + 1] = r(16) R[o + 2] = ({0, 0, 0x5a5a, 0x3c3c, 0xf0f0})[1 + r(5)] R[o + 3] = r(8)\n"
        "  for j = 4, 11 do R[o + j] = r(200) + 20 + r(4) / 4 end\n"
        "  if R[o] == SHAPE_CIRC or R[o] == SHAPE_CIRCFILL then R[o + 6] = r(25) end\n"
        "end\n"
        "local function form(k, v, c)\n"
        "  if k == 0 then pset(v[1], v[2], c) elseif k == 1 then line(v[1], v[2], v[3], v[4], c) elseif k == 2 then rect(v[1], v[2], v[3], v[4], c) elseif k == 3 then rectfill(v[1], v[2], v[3], v[4], c)\n"
        "  elseif k == 4 then circ(v[1], v[2], v[3], c) elseif k == 5 then circfill(v[1], v[2], v[3], c) elseif k == 6 then ovalfill(v[1], v[2], v[3], v[4], c)\n"
        "  elseif k == 7 then tri(v[1], v[2], v[3], v[4], v[5], v[6], c) elseif k == 8 then trifill(v[1], v[2], v[3], v[4], v[5], v[6], c) else polyfill(v, c) end\n"
        "end\n"
        "local function edge(k, v, c)\n"
        "  if k == 3 then rect(v[1], v[2], v[3], v[4], c) elseif k == 5 then circ(v[1], v[2], v[3], c) elseif k == 6 then oval(v[1], v[2], v[3], v[4], c)\n"
        "  elseif k == 8 then tri(v[1], v[2], v[3], v[4], v[5], v[6], c) elseif k == 9 then poly(v, c) end\n"
        "end\n"
        "local OFF = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {-2, 0}, {2, 0}, {0, -2}, {0, 2}}\n"
        "function _draw()\n"
        "  cls(%d) fillp(SAVED) %s\n"
        "  if USE == 1 then shapelist(R, M)\n"
        "  elseif USE == 0 then for i = 0, M - 1 do local o = i * 12\n"
        "    local k, col, pat, fl, v = R[o], R[o + 1], R[o + 2], R[o + 3], {}\n"
        "    for j = 1, 8 do v[j] = R[o + 3 + j] end\n"
        "    if fl & 6 ~= 0 then fillp(0)\n"
        "      if fl & 4 ~= 0 then for _, d in ipairs(OFF) do local w = {} for j = 1, 8 do w[j] = j <= NP[k] and v[j] + d[2 - j %% 2] or v[j] end form(k, w, 0) end end\n"
        "      if fl & 2 ~= 0 then form(k, v, 0) end\n"
        "    end\n"
        "    fillp(pat ~= 0 and pat or SAVED)\n"
        "    form(k, v, col) if fl & 1 ~= 0 then edge(k, v, col) end\n"
        "    fillp(SAVED)\n"
        "  end end\n"
        "end\n";
    static const struct { int saved; const char *state; int paper; } cases[] = {{0, "", 0}, {0xa5a5, "", 0}, {0, "camera(-9, 4) clip(8, 8, 330, 190)", 7}, {0x0f0f, "drawmode(1)", 7}};
    static uint8_t blank[T_PHYS_BYTES];
    static char src[8192];
    for (size_t c = 0; c < sizeof cases / sizeof *cases; c++) {
        uint8_t *out[3] = {frame_b, frame_a, blank};
        for (int use = 0; use <= 2; use++) {
            snprintf(src, sizeof src, fmt, use, cases[c].saved, cases[c].paper, cases[c].state);
            frame_of(src, out[use]);
        }
        const int same = memcmp(frame_a, frame_b, sizeof frame_a) == 0, drew = memcmp(frame_a, blank, sizeof frame_a) != 0;
        if (!same) printf("test_dlist: shapelist case %zu differs from the single calls\n", c);
        CHECK(same);
        CHECK(drew);
    }
}

static const char lua_checks[] =
    "local function flag(i, ok) dset(i, ok and 1 or 0) end\n"
    "local function A(t) local a = array(#t, 'f32') for i = 1, #t do a[i - 1] = t[i] end return a end\n"
    "local function sig() local h = 0 for y = 0, 63 do for x = 0, 79 do h = (h * 31 + pget(x, y)) & 0x7fffffff end end return h end\n"
    "local function same(a, b) cls(0) a() local h1 = sig() cls(0) b() return h1 == sig(), h1 end\n"
    "local function row(y, x0, x1, want) for x = x0, x1 do if pget(x, y) ~= (want(x) and 7 or 0) then return false end end return true end\n"
    "local function ring(x, y) return pget(x, y) end\n"
    "function _draw()\n"
    "  if frame() ~= 1 then return end\n"
    "  -- 0: the color of the call, the pen unchanged; 1: n beyond the array is cut and the count returned\n"
    "  cls(0) color(7) local n = drawlist('pset', A{4, 4}, 1, nil, 0) pset(50, 50) flag(0, n == 1 and pget(50, 50) == 7 and pget(4, 4) == 0)\n"
    "  cls(0) color(0) drawlist('pset', A{4, 4}, 1, 2, 7) flag(1, pget(4, 4) == 7)\n"
    "  cls(0) flag(2, drawlist('pset', A{1, 1, 2, 2, 3, 3}, 1000) == 3 and drawlist('pset', A{1, 1, 2, 2, 3, 3}, 0) == 0 and drawlist('pset', A{1, 1, 2}, 5) == 1)\n"
    "  cls(0) color(7) flag(3, drawlist('pset', A{1, 1, 2, 2, 3, 3, 4}, 9, 3) == 2 and pget(1, 1) == 7 and pget(2, 3) == 7 and pget(2, 2) == 0 and pget(3, 3) == 0)\n"
    "  -- 4..8: dashes, 3 on 2 off (515): one pattern per call, across lines, a joint pixel once\n"
    "  local D = 3 + 2 * 256\n"
    "  cls(0) drawlist('line', A{0, 5, 39, 5}, 1, nil, 7, D) flag(4, row(5, 0, 39, function(x) return x % 5 < 3 end))\n"
    "  cls(0) drawlist('line', A{0, 10, 9, 10, 9, 10, 19, 10}, 2, nil, 7, D) flag(5, row(10, 0, 19, function(x) return x % 5 < 3 end))\n"
    "  cls(0) drawlist('line', A{0, 20, 9, 20, 0, 22, 4, 22}, 2, nil, 7, D) flag(6, row(20, 0, 9, function(x) return x % 5 < 3 end) and row(22, 0, 4, function(x) return x % 5 < 3 end))\n"
    "  cls(0) drawlist('line', A{0, 30, 9, 30}, 1, nil, 7, D) drawlist('line', A{0, 32, 9, 32}, 1, nil, 7, D) flag(7, row(30, 0, 9, function(x) return x % 5 < 3 end) and row(32, 0, 9, function(x) return x % 5 < 3 end))\n"
    "  cls(0) drawlist('line', A{0, 40, 20, 60}, 1, nil, 7, D) local ok = true for k = 0, 20 do ok = ok and pget(k, 40 + k) == (k % 5 < 3 and 7 or 0) end flag(8, ok)\n"
    "  -- 9: off 0 is the solid line; 10: stride above the record's width equals the single calls; 11: the constants equal the names\n"
    "  flag(9, same(function() line(3, 4, 70, 40, 7) end, function() drawlist('line', A{3, 4, 70, 40}, 1, nil, 7, 9) end))\n"
    "  flag(10, same(function() rect(3, 4, 30, 40, 7) rect(10, 5, 50, 20, 7) end, function() drawlist('rect', A{3, 4, 30, 40, -1, -1, 10, 5, 50, 20, -1, -1}, 2, 6, 7) end))\n"
    "  flag(11, same(function() drawlist('circfill', A{20, 20, 9}, 1, nil, 7) end, function() drawlist(DLIST_CIRCFILL, A{20, 20, 9}, 1, nil, 7) end) and DLIST_PSET == 0 and DLIST_CIRCFILL == 5)\n"
    "  -- 12: errors (nothing is drawn): a kind that does not exist, a stride below the fields, no array; n below 0 draws nothing and returns 0\n"
    "  cls(0) local e1 = pcall(drawlist, 'blob', A{1, 1}, 1) local e2 = pcall(drawlist, 'rect', A{1, 1, 5, 5}, 1, 3) local e3 = drawlist('pset', A{1, 1}, -1, nil, 7) ~= 0 or shapelist(A{1, 7, 0, 0, 1, 1, 9, 9, 0, 0, 0, 0}, -1) ~= 0\n"
    "  local e4 = pcall(drawlist, 'pset', {1, 1}, 1) local e5 = pcall(drawlist, DLIST_CIRCFILL + 1, A{1, 1, 1}, 1) flag(12, not (e1 or e2 or e3 or e4 or e5) and sig() == 0)\n"
    "  -- 13..17: shapelist records of 12: kind, color, pattern, flags, x0, y0, x1, y1, x2, y2, x3, y3\n"
    "  local function rec(kind, col, pat, fl, x0, y0, x1, y1) return {kind, col, pat, fl, x0, y0, x1, y1, 0, 0, 0, 0} end\n"
    "  local function cat(...) local t = {} for _, r in ipairs{...} do for _, v in ipairs(r) do t[#t + 1] = v end end return t end\n"
    "  cls(0) local bad = pcall(shapelist, A(cat(rec(3, 7, 0, 0, 5, 5, 9, 9), rec(10, 7, 0, 0, 20, 20, 30, 30))), 2)\n"
    "  flag(13, not bad and sig() == 0 and shapelist(A(rec(3, 7, 0, 0, 5, 5, 9, 9)), 50) == 1 and pget(7, 7) == 7 and SHAPE_RECTFILL == DLIST_RECTFILL and SHAPE_QUADFILL == 9 and SHAPE_HALO == 4\n"
    "    and same(function() pset(3, 4, 7) end, function() shapelist(A(rec(SHAPE_PSET, 7, 0, 0, 3, 4, 0, 0)), 1) end))\n"
    "  cls(7) shapelist(A(rec(3, 7, 0, 4, 20, 20, 30, 30)), 1) flag(14, pget(25, 25) == 7 and pget(19, 25) == 0 and pget(18, 25) == 0 and pget(17, 25) == 7 and pget(25, 31) == 0 and pget(25, 32) == 0 and pget(25, 33) == 7)\n"
    "  local ink = function(fl) cls(7) shapelist(A(rec(3, 7, 0x5a5a, fl, 20, 20, 30, 30)), 1) local n = 0 for y = 20, 30 do for x = 20, 30 do n = n + pget(x, y) end end return n // 7 end\n"
    "  flag(15, ink(0) == 121 and ink(2) < 121 and ink(2) > 0)\n"
    "  cls(0) shapelist(A(rec(3, 3, 0, SHAPE_OUTLINE, 20, 20, 30, 30)), 1) flag(16, row(20, 20, 30, function() return true end) and row(30, 20, 30, function() return true end) and pget(20, 25) == 7 and pget(30, 25) == 7)\n"
    "  cls(0) shapelist(A(rec(3, 7, 0x5a5a, 0, 20, 20, 30, 30)), 1) rectfill(40, 20, 50, 30, 7) local m = 0 for y = 20, 30 do for x = 40, 50 do m = m + pget(x, y) end end flag(17, m // 7 == 121)\n"
    "end\n";

static void test_lua(void) {
    run(lua_checks);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    CHECK(tc_run_error() == NULL);
    if (tc_run_error()) printf("  %s\n", tc_run_error());
    for (int i = 0; i < 18; i++) {
        if ((int)slot(i) != 1) printf("test_dlist: Lua check %d failed\n", i);
        CHECK_EQ((int)slot(i), 1);
    }
}

static long call_units(const char *setup, const char *call) {
    char src[1024];
    snprintf(src, sizeof src, "%s\nfunction _update() %s end function _draw() end", setup, call);
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    return (long)tc_chip_frame_counts().pixels;
}

static void test_cost(void) {
    static const int sizes[2] = {50, 200};
    for (int s = 0; s < 2; s++) {
        char setup[600];
        snprintf(setup, sizeof setup,
            "local N = %d local P, R = array(4 * N, 'f32'), array(12 * N, 'f32') P:fill(-500) R:fill(0)\n"
            "for i = 0, N - 1 do R[i * 12] = 1 R[i * 12 + 1] = 7 for j = 4, 11 do R[i * 12 + j] = -500 end end", sizes[s]);
        const long idle = call_units(setup, "");
        const long dl = call_units(setup, "drawlist('rect', P, N, 4, 7)") - idle, sl = call_units(setup, "shapelist(R, N)") - idle;
        CHECK_EQ(dl, TC_ALGO_DLIST_CALL + TC_COST_DRAW_CALL + (long)sizes[s] * (TC_ALGO_DLIST_RECORD + TC_ALGO_DLIST_RECT));
        CHECK_EQ(sl, TC_ALGO_SHAPELIST_CALL + TC_COST_DRAW_CALL + (long)sizes[s] * TC_ALGO_SHAPELIST_RECORD);
        printf("drawlist cost: drawlist %d records %ld units (%.1f us), shapelist %ld units (%.1f us)\n", sizes[s], dl, (double)dl * 0.004, sl, (double)sl * 0.004);
    }
}

void test_dlist(void) {
    test_dash_model();
    test_dash_phase();
    test_lists_equal_single_calls();
    test_shapelist_equal_single_calls();
    test_lua();
    test_cost();
}
