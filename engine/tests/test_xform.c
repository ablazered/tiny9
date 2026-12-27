#include <math.h>
#include <stdlib.h>
#include "run_host.h"
#include "algo.h"
#include "algo_cost.h"

#define TAU 6.283185307179586

static float rnd_f(void) { return (float)(rand() % 2001 - 1000) / 10.0f; }
static int close_to(float a, double b) { return fabs((double)a - b) <= 2e-4 * (1.0 + fabs(b)); }

/* The engine's sin is inverted, so a quarter turn moves (1, 0) to (0, -1). */
static void ref_xform(double x, double y, double turns, double scale, double tx, double ty, double *ox, double *oy) {
    const double s = -sin(TAU * turns), c = cos(TAU * turns);
    *ox = (x * c - y * s) * scale + tx;
    *oy = (x * s + y * c) * scale + ty;
}

static void test_xform_core(void) {
    enum { N = 40 };
    for (uint32_t stride = 2; stride <= 5; stride++) {
        float src[N * 5], in_place[N * 5], out[N * 5];
        srand(7 + (unsigned)stride);
        for (uint32_t i = 0; i < N * stride; i++) in_place[i] = src[i] = rnd_f();
        memset(out, 0, sizeof out);
        const tc_xform_args a = {0.37f, 1.25f, 12.5f, -8.0f};
        CHECK_EQ(tc_xform((tc_xform_pts){src, out, N * stride, N * stride}, N, stride, &a), N);
        CHECK_EQ(tc_xform((tc_xform_pts){in_place, in_place, N * stride, N * stride}, N, stride, &a), N);
        CHECK(memcmp(out, in_place, N * stride * sizeof(float)) == 0);
        for (uint32_t i = 0; i < N; i++) {
            double ex, ey;
            ref_xform(src[i * stride], src[i * stride + 1], a.turns, a.scale, a.tx, a.ty, &ex, &ey);
            CHECK(close_to(out[i * stride], ex));
            CHECK(close_to(out[i * stride + 1], ey));
            for (uint32_t k = 2; k < stride; k++) CHECK(out[i * stride + k] == src[i * stride + k]);
        }
    }
    {
        float p[2] = {1, 0}, q[2] = {1, 0};
        tc_xform((tc_xform_pts){p, p, 2, 2}, 1, 2, &(tc_xform_args){0.25f, 1, 0, 0});
        CHECK(fabsf(p[0]) < 1e-6f && fabsf(p[1] + 1.0f) < 1e-6f);
        tc_xform((tc_xform_pts){q, q, 2, 2}, 1, 2, &(tc_xform_args){0.5f, 2, 1, 1});
        CHECK(fabsf(q[0] - -1.0f) < 1e-6f && fabsf(q[1] - 1.0f) < 1e-6f);
    }
    {
        float src[8] = {1, 2, 3, 4, 5, 6, 7, 8}, out[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
        const tc_xform_args id = {0, 1, 0, 0};
        CHECK_EQ(tc_xform((tc_xform_pts){src, out, 8, 5}, 100, 2, &id), 2);
        CHECK(out[4] == -1 && out[5] == -1);
        CHECK_EQ(tc_xform((tc_xform_pts){src, out, 7, 8}, 100, 3, &id), 2);
        CHECK_EQ(tc_xform((tc_xform_pts){src, out, 8, 8}, 0, 2, &id), 0);
        CHECK_EQ(tc_xform((tc_xform_pts){src, out, 8, 8}, 4, 1, &id), 0);
        CHECK_EQ(tc_xform((tc_xform_pts){src, out, 0, 0}, 4, 2, &id), 0);
    }
    {
        float p[6] = {1, 0, NAN, 0, 0, 1}, o[6];
        tc_xform((tc_xform_pts){p, o, 6, 6}, 3, 2, &(tc_xform_args){0, 1, 5, 5});
        CHECK(o[0] == 6 && o[1] == 5 && o[2] != o[2] && o[4] == 5 && o[5] == 6);
        tc_xform((tc_xform_pts){p, o, 6, 6}, 3, 2, &(tc_xform_args){0, 0, 5, 5});
        CHECK(o[0] == 5 && o[1] == 5 && o[4] == 5);
    }
}

static void test_xform3_project_core(void) {
    {
        float p[6] = {1, 2, 3, -4, 5, -6}, o[6];
        const float id[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 10, 20, 30};
        CHECK_EQ(tc_xform3((tc_xform_pts){p, o, 6, 6}, 2, id), 2);
        CHECK(o[0] == 11 && o[1] == 22 && o[2] == 33 && o[3] == 6 && o[4] == 25 && o[5] == 24);
    }
    {
        float p[3] = {1, 2, 3}, q[3] = {1, 2, 3}, o[3];
        const float m[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 0.5f, 0, -0.5f};
        tc_xform3((tc_xform_pts){p, o, 3, 3}, 1, m);
        tc_xform3((tc_xform_pts){q, q, 3, 3}, 1, m);
        CHECK(o[0] == 14.5f && o[1] == 32 && o[2] == 49.5f);
        CHECK(memcmp(o, q, sizeof o) == 0);
        CHECK_EQ(tc_xform3((tc_xform_pts){p, o, 3, 2}, 5, m), 0);
    }
    {
        float p[18] = {2, 4, 2,   2, 4, 0.01f,   2, 4, 0.0099f,   2, 4, -3,   1, 1, NAN,   0, 0, 0}, o[18];
        const tc_xform_project_args c = {100, 200, 120, 0.01f};
        CHECK_EQ(tc_xform_project((tc_xform_pts){p, o, 18, 18}, 6, &c), 6);
        CHECK(o[0] == 300 && o[1] == 320 && o[2] == 2);
        CHECK(close_to(o[3], 200 + 100.0 * 2 / 0.01f) && o[5] == 0.01f);
        for (int k = 2; k < 6; k++) CHECK(o[3 * k] == 0 && o[3 * k + 1] == 0 && o[3 * k + 2] == -1);
        const tc_xform_project_args zero = {100, 200, 120, 0};
        tc_xform_project((tc_xform_pts){p + 15, o, 3, 3}, 1, &zero);
        CHECK(o[2] == -1);
    }
}

static long call_units(const char *setup, const char *call) {
    char src[800];
    snprintf(src, sizeof src, "%s\nfunction _update() %s end function _draw() end", setup, call);
    run(src);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    return (long)tc_chip_frame_counts().pixels;
}

static void test_cost(void) {
    static const int sizes[2] = {50, 200};
    static const struct { const char *name, *call; long per; } fn[3] = {
        {"xform", "xform(P, N, 0, 2, 1, 1)", TC_ALGO_XFORM_UNITS},
        {"xform3", "xform3(P3, N, M)", TC_ALGO_XFORM3_UNITS},
        {"project", "project(P3, N, 100, 200, 120)", TC_ALGO_XFORM_PROJECT_UNITS}};
    for (int f = 0; f < 3; f++) {
        long got[2];
        for (int s = 0; s < 2; s++) {
            char setup[200];
            snprintf(setup, sizeof setup, "local N = %d local P, P3, M = array(2 * N, 'f32'), array(3 * N, 'f32'), array(9, 'f32')", sizes[s]);
            got[s] = call_units(setup, fn[f].call) - call_units(setup, "");
            CHECK_EQ(got[s], TC_ALGO_XFORM_CALL + (f == 0 ? TC_LIB_SIN : 0) + (long)sizes[s] * fn[f].per);
        }
        printf("xform cost: %-8s %d points %ld units (%.1f us), %d points %ld units (%.1f us)\n", fn[f].name, sizes[0], got[0], (double)got[0] * 0.004, sizes[1], got[1], (double)got[1] * 0.004);
    }
}

static const char lua_checks[] =
    "local function near(a, b) return abs(a - b) <= 1e-4 * (1 + abs(b)) end\n"
    "local function flag(i, ok) dset(i, ok and 1 or 0) end\n"
    "-- 0: xform is the rot formula (engine sin and cos), returns out; 1: in place returns the source; 2: extra fields of stride 3 are copied\n"
    "local P, O = array(10, 'f32'), array(10, 'f32')\n"
    "for i = 0, 9 do P[i] = (i * 7 % 11) - 5 end\n"
    "local t, s, tx, ty = 0.125, 1.5, 3, -2\n"
    "local ok = xform(P, 5, t, s, tx, ty, O) == O\n"
    "for i = 0, 4 do local x, y = P[2 * i], P[2 * i + 1]\n"
    "  ok = ok and near(O[2 * i], (x * cos(t) - y * sin(t)) * s + tx) and near(O[2 * i + 1], (x * sin(t) + y * cos(t)) * s + ty) end\n"
    "flag(0, ok)\n"
    "local Q = array(10, 'f32') Q:copy(P)\n"
    "flag(1, xform(Q, 5, t, s, tx, ty) == Q and O:equal(Q))\n"
    "local R, S = array(9, 'f32'), array(9, 'f32') for i = 0, 8 do R[i] = i + 1 end\n"
    "xform(R, 3, 0.25, 1, 0, 0, S, 3)\n"
    "flag(2, S[2] == 3 and S[5] == 6 and S[8] == 9 and near(S[0], 2) and near(S[1], -1))\n"
    "-- 3: errors: a stride below 2, a table, an integer array\n"
    "flag(3, not pcall(xform, P, 5, 0, 1, 0, 0, nil, 1) and not pcall(xform, {1, 2}, 1, 0, 1, 0, 0) and not pcall(xform, array(4, 'i16'), 2, 0, 1, 0, 0) and not pcall(xform, P, 5, 0, 1, 0, 0, array(10, 'u8')))\n"
    "-- 4: n beyond the arrays and a short out are cut, the rest of out stays\n"
    "local short = array(4, 'f32') short:fill(-7)\n"
    "xform(P, 99, 0, 1, 0, 0, short) flag(4, short[0] == P[0] and short[3] == P[3])\n"
    "local lo = array(10, 'f32') lo:fill(-7) xform(P, 2, 0, 1, 0, 0, lo) flag(5, lo[3] == P[3] and lo[4] == -7)\n"
    "-- 6: xform3 with a table and with an array for m, translation, out; 7: project\n"
    "local V, W = array(6, 'f32'), array(6, 'f32') for i = 0, 5 do V[i] = i + 1 end\n"
    "xform3(V, 2, {1, 2, 3, 4, 5, 6, 7, 8, 9}, 0.5, 0, -0.5, W)\n"
    "local M = array(9, 'f32') for i = 0, 8 do M[i] = i + 1 end local W2 = array(6, 'f32') xform3(V, 2, M, 0.5, 0, -0.5, W2)\n"
    "flag(6, W[0] == 14.5 and W[1] == 32 and W[2] == 49.5 and W[3] == 32.5 and W[4] == 77 and W[5] == 121.5 and W:equal(W2) and xform3(V, 2, M) == V and V[0] == 14 and V[2] == 50)\n"
    "flag(7, not pcall(xform3, V, 2, array(4, 'f32')) and not pcall(xform3, V, 2, {1, 2, 3}))\n"
    "local Z = array(9, 'f32') Z[0], Z[1], Z[2], Z[3], Z[4], Z[5], Z[6], Z[7], Z[8] = 2, 4, 2,  1, 1, 0.005,  0, 0, -1\n"
    "local D = array(9, 'f32') local r = project(Z, 3, 100, 200, 120, nil, D)\n"
    "flag(8, r == D and D[0] == 300 and D[1] == 320 and D[2] == 2 and D[3] == 0 and D[4] == 0 and D[5] == -1 and D[6] == 0 and D[8] == -1)\n"
    "project(Z, 3, 100, 200, 120, 0.001) flag(9, near(Z[3], 200 + 100 / 0.005) and Z[5] == 0.005 and Z[8] == -1)\n"
    "-- the pixels of poly and polyfill\n"
    "local function sig() local h = 0 for y = 0, 31 do for x = 0, 47 do h = (h * 31 + pget(x, y)) & 0x7fffffff end end return h end\n"
    "local function same(a, b) cls(0) a() local h1 = sig() cls(0) b() return h1 == sig(), h1 end\n"
    "local T = {4, 3, 40, 6, 30, 28, 8, 24.7, 2.5, 14}\n"
    "local A = array(10, 'f32') for i = 1, 10 do A[i - 1] = T[i] end\n"
    "function _draw()\n"
    "  if frame() ~= 1 then return end\n"
    "  local ok, blank = same(function() end, function() end)\n"
    "  local e, h = same(function() poly(T, 7) end, function() poly(A, 7) end) flag(10, e and h ~= blank)\n"
    "  e, h = same(function() poly(T, false, 7) end, function() poly(A, false, 7) end) flag(11, e and h ~= blank)\n"
    "  e, h = same(function() polyfill(T, 7) end, function() polyfill(A, 7) end) flag(12, e and h ~= blank)\n"
    "  local T3 = {4, 3, 40, 6, 30, 28}\n"
    "  e = same(function() poly(T3, 7) end, function() poly(A, 7, 3) end) flag(13, e)\n"
    "  e = same(function() poly(T3, false, 7) end, function() poly(A, false, 7, 3) end) flag(14, e)\n"
    "  e = same(function() polyfill(T3, 7) end, function() polyfill(A, 7, 3) end) flag(15, e)\n"
    "  e = same(function() poly(T, 7) end, function() poly(A, 7, 99) end) flag(16, e)\n"
    "  e = same(function() poly(T3, 7) end, function() poly(T, 7, 3) end) flag(17, e)\n"
    "  e, h = same(function() end, function() poly(A, 7, 0) polyfill(A, 7, 0) end) flag(18, e)\n"
    "  e = same(function() polyfill(T3, 7) end, function() polyfill(T, 7, 3) end) flag(19, e)\n"
    "  local function shape(t) local a = array(#t, 'f32') for i = 1, #t do a[i - 1] = t[i] end return a end\n"
    "  local vbuf = array(64, 'f32')\n"
    "  local function vpoly_new(x, y, a, s, pts, c) local n = #pts // 2 xform(pts, n, a, s, x, y, vbuf) poly(vbuf, c or 7, n) end\n"
    "  local function vpoly_old(x, y, a, s, pts, c) local o = {} for i = 1, #pts, 2 do add(o, x + (pts[i] * cos(a) - pts[i + 1] * sin(a)) * s) add(o, y + (pts[i] * sin(a) + pts[i + 1] * cos(a)) * s) end poly(o, c or 7) end\n"
    "  local ship, rock = {14, 0, -9, -8, -5, 0, -9, 8}, {0, -12, 10, -4, 6, 10, -4, 11, -11, 2}\n"
    "  e, h = same(function() vpoly_old(20, 14, 0.1, 1.3, ship) vpoly_old(30, 16, 0.3, 0.9, rock) vpoly_old(10, 20, 0, 0.5, {-7, -3, -9, 0, -7, 3}) end,\n"
    "              function() vpoly_new(20, 14, 0.1, 1.3, shape(ship)) vpoly_new(30, 16, 0.3, 0.9, shape(rock)) vpoly_new(10, 20, 0, 0.5, shape{-7, -3, -9, 0, -7, 3}) end) flag(20, e and h ~= blank)\n"
    "end\n";

static void test_lua(void) {
    run(lua_checks);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    CHECK(tc_run_error() == NULL);
    for (int i = 0; i < 21; i++) {
        if ((int)slot(i) != 1) printf("test_xform: Lua check %d failed\n", i);
        CHECK_EQ((int)slot(i), 1);
    }
}

void test_xform(void) {
    test_xform_core();
    test_xform3_project_core();
    test_cost();
    test_lua();
}
