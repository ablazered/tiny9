#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <time.h>
#include "run_host.h"
#include "algo_cost.h"

static uint32_t frame_us_model(const char *setup, const char *update) {
    size_t n = strlen(setup) + strlen(update) + 80;
    char *src = malloc(n);
    snprintf(src, n, "%s\nfunction _update() %s end function _draw() end\n", setup, update);
    run(src);
    free(src);
    CHECK(tc_run_error() == NULL);
    step(0, 3);
    return tc_chip_frame_cost().total_us;
}

static double frame_us(const char *setup, const char *update) {
    size_t n = strlen(setup) + strlen(update) + 80;
    char *src = malloc(n);
    snprintf(src, n, "%s\nfunction _update() %s end function _draw() end\n", setup, update);
    run(src);
    free(src);
    step(0, 3);
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    step(0, 3 + 10);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    return ((double)(t1.tv_sec - t0.tv_sec) * 1e6 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e3) / 10.0;
}

static void row(const char *name, const char *setup, const char *before, const char *after, int want_ratio) {
    const int64_t base = frame_us_model(setup, "");      /* Two runs of the same program may differ by a microsecond (idle GC, memory pricing), so a negative difference counts as 0. */
    const int64_t db = (int64_t)frame_us_model(setup, before) - base, da = (int64_t)frame_us_model(setup, after) - base;
    const uint32_t b = (uint32_t)(db > 0 ? db : 0), a = (uint32_t)(da > 0 ? da : 0);
    double base_us = frame_us(setup, ""), bus = frame_us(setup, before) - base_us, aus = frame_us(setup, after) - base_us;
    printf("algo cost: %-40s before %8u us   after %6u us   %7.1fx   chip %7.2f ms -> %5.2f ms   host %8.0f us -> %6.0f us\n", name, b, a, (double)b / (a ? a : 1), b * 0.001, a * 0.001, bus, aus);
    CHECK(b < 2000000);
    CHECK((double)b / (a ? a : 1) >= want_ratio);
}

static void test_init_work_and_heap_blocks(void) {
    run("function _init() a = array(1048576, 'u8') end function _update() end function _draw() end");
    step(0, 1);
    uint32_t first = tc_chip_frame_counts().pixels;
    step(0, 2);
    CHECK_EQ(first, tc_chip_frame_counts().pixels);
    CHECK(first < 1000);
    run("function _update() for i = 1, 100 do local t = {i, i} end end function _draw() end");
    step(0, 3);
    CHECK(tc_chip_frame_counts().pixels >= 200 * TC_ALGO_HEAP_ALLOC);
}

static uint32_t reads_us(const char *init) {
    char src[640];
    snprintf(src, sizeof src, "local H\nfunction _init() %s end function _update() end function _draw() cls(0) for i = 1, 1000 do local t = H[5] end end", init);
    run(src);
    step(0, 3);
    return tc_chip_frame_cost().total_us;
}

static void test_table_reads_after_target(void) {
    const uint32_t plain = reads_us("H = {1, 2, 3, 4, 5, 6, 7, 8}");
    const uint32_t drawn = reads_us("sheet(0, 128, 128) target(0) cls(0) for i = 1, 400 do rectfill(i % 100, i % 90, i % 100 + 6, i % 90 + 5, 7) end target() H = {1, 2, 3, 4, 5, 6, 7, 8}");
    const uint32_t failed = reads_us("target(0) H = {1, 2, 3, 4, 5, 6, 7, 8}");              /* There is no sheet 0, so _init stops at target(0) and H stays nil. */
    printf("table reads x1000: %u us, after drawing into a sheet in _init %u us, with a failed _init %u us\n", plain, drawn, failed);
    CHECK(drawn <= plain + plain / 20);
    CHECK(failed >= plain + 1000 * TC_LIB_SOFT_NOTE / 250 * 9 / 10);                          /* One unit is 4 ns. */
}

#define GRID_SETUP(W, H, DENS) "local W, H = " #W ", " #H "\nlocal g = array(W * H, 'u8')\nsrand(7)\nfor i = 0, W * H - 1 do g[i] = rnd(1) < " #DENS " and 1 or 0 end g[0] = 0 g[W * H - 1] = 0\n"

void test_algo_cost(void) {
    test_init_work_and_heap_blocks();
    test_table_reads_after_target();
    row("life 40x24 (960 cells)",
        "local W, H = 40, 24 local a, b = array(W * H, 'u8'), array(W * H, 'u8') srand(3) for i = 0, W * H - 1 do a[i] = rnd(1) < 0.3 and 1 or 0 end\n",
        "for y = 0, H - 1 do for x = 0, W - 1 do local n = 0\n"
        " for dy = -1, 1 do for dx = -1, 1 do if dx ~= 0 or dy ~= 0 then local xx, yy = x + dx, y + dy\n"
        "  if xx >= 0 and xx < W and yy >= 0 and yy < H then n += a[yy * W + xx] end end end end\n"
        " local alive = a[y * W + x] == 1\n b[y * W + x] = ((alive and (n == 2 or n == 3)) or (not alive and n == 3)) and 1 or 0 end end",
        "life(a, b, W)", 50);
    row("life 80x60 (4800 cells), after only", "local a, b = array(4800, 'u8'), array(4800, 'u8') srand(3) for i = 0, 4799 do a[i] = rnd(1) < 0.3 and 1 or 0 end\n",
        "", "life(a, b, 80)", 0);
    row("noise, 100 samples (2D, 1 octave)",
        "local P = {} local perm = {} for i = 0, 255 do perm[i] = i end srand(5) for i = 255, 1, -1 do local j = flr(rnd(i + 1)) perm[i], perm[j] = perm[j], perm[i] end\n"
        "for i = 0, 511 do P[i] = perm[i % 256] end\n"
        "local function fade(t) return t * t * t * (t * (t * 6 - 15) + 10) end\n"
        "local function lerp(t, a, b) return a + t * (b - a) end\n"
        "local function grad(h, x, y) h = h & 7 local u = h < 4 and x or y local v = h < 4 and y or x return ((h & 1) == 0 and u or -u) + ((h & 2) == 0 and v or -v) end\n"
        "local function pn(x, y) local X, Y = flr(x) & 255, flr(y) & 255 x -= flr(x) y -= flr(y) local u, v = fade(x), fade(y)\n"
        " local A, B = P[X] + Y, P[X + 1] + Y\n"
        " return lerp(v, lerp(u, grad(P[A], x, y), grad(P[B], x - 1, y)), lerp(u, grad(P[A + 1], x, y - 1), grad(P[B + 1], x - 1, y - 1))) end\n",
        "local s = 0 for i = 1, 100 do s += pn(i * 0.13, i * 0.07) end", "local s = 0 for i = 1, 100 do s += noise(i * 0.13, i * 0.07) end", 3);
    row("noise, 25 samples of 4 octaves", "", "", "local s = 0 for i = 1, 25 do s += noise(i * 0.13, i * 0.07) end", 0);
    row("flood 64x48 (3072 cells)",
        "local W, H = 64, 48 local a = array(W * H, 'u8') local DX, DY = {0, 1, 0, -1}, {-1, 0, 1, 0}\n",
        "a:fill(0) local st = {0} a[0] = 2 while #st > 0 do local c = st[#st] st[#st] = nil local cx, cy = c % W, c // W\n"
        " for k = 1, 4 do local nx, ny = cx + DX[k], cy + DY[k]\n  if nx >= 0 and nx < W and ny >= 0 and ny < H and a[ny * W + nx] == 0 then a[ny * W + nx] = 2 st[#st + 1] = ny * W + nx end end end",
        "a:fill(0) a:flood(W, 0, 0, 2)", 10);
    row("distance map 40x24, 25% walls",
        GRID_SETUP(40, 24, 0.25) "local d = array(W * H, 'i16') local DX, DY = {0, 1, 0, -1}, {-1, 0, 1, 0}\n",
        "d:fill(-1) local q, head, tail = {0}, 1, 1 d[0] = 0\n"
        "while head <= tail do local c = q[head] head += 1 local cx, cy = c % W, c // W\n"
        " for k = 1, 4 do local nx, ny = cx + DX[k], cy + DY[k]\n"
        "  if nx >= 0 and nx < W and ny >= 0 and ny < H and g[ny * W + nx] == 0 and d[ny * W + nx] == -1 then d[ny * W + nx] = d[c] + 1 tail += 1 q[tail] = ny * W + nx end end end",
        "d:distmap(g, W, 0, 0)", 10);
    row("A* 40x24 corner to corner, 20% walls",
        GRID_SETUP(40, 24, 0.2) "local DX, DY = {0, 1, 0, -1}, {-1, 0, 1, 0}\n"
        "local function astar_lua(sx, sy, gx, gy)\n local gs, from, hp, hn = {}, {}, {}, 0 local function f(c) return gs[c] + abs(c % W - gx) + abs(c // W - gy) end\n"
        " local function push(c) hn += 1 hp[hn] = c local i = hn while i > 1 and f(hp[i]) < f(hp[i // 2]) do hp[i], hp[i // 2] = hp[i // 2], hp[i] i = i // 2 end end\n"
        " local function pop() local top = hp[1] hp[1] = hp[hn] hp[hn] = nil hn -= 1 local i = 1\n"
        "  while true do local l, r, m = 2 * i, 2 * i + 1, i if l <= hn and f(hp[l]) < f(hp[m]) then m = l end if r <= hn and f(hp[r]) < f(hp[m]) then m = r end\n"
        "   if m == i then break end hp[i], hp[m] = hp[m], hp[i] i = m end return top end\n"
        " local s = sy * W + sx gs[s] = 0 push(s)\n"
        " while hn > 0 do local c = pop() if c == gy * W + gx then local p = {} while c do add(p, c) c = from[c] end return p end\n"
        "  for k = 1, 4 do local nx, ny = c % W + DX[k], c // W + DY[k] local nb = ny * W + nx\n"
        "   if nx >= 0 and nx < W and ny >= 0 and ny < H and g[nb] == 0 and (gs[nb] == nil or gs[c] + 1 < gs[nb]) then gs[nb] = gs[c] + 1 from[nb] = c push(nb) end end end end\n",
        "local p = astar_lua(0, 0, W - 1, H - 1)", "local p = astar(g, W, 0, 0, W - 1, H - 1)", 15);
    row("raycast, 100 rays on a 24x24 map",
        GRID_SETUP(24, 24, 0.15) "g[12 * W + 12] = 0\n",
        "for r = 1, 100 do local a = r / 100 local dx, dy = cos(a), sin(a) local mx, my = 12, 12\n"
        " local ddx, ddy = abs(1 / (dx == 0 and 1e-9 or dx)), abs(1 / (dy == 0 and 1e-9 or dy)) local sx, sy = dx < 0 and -1 or 1, dy < 0 and -1 or 1\n"
        " local nx, ny = (dx < 0 and 0.5 or 0.5) * ddx, 0.5 * ddy local side\n"
        " while mx >= 0 and mx < W and my >= 0 and my < H and g[my * W + mx] == 0 do if nx < ny then nx += ddx mx += sx side = 0 else ny += ddy my += sy side = 1 end end end",
        "for r = 1, 100 do local a = r / 100 local d, cx, cy, side = raycast(g, W, 12.5, 12.5, cos(a), sin(a)) end", 1);
    row("fov radius 8 (rays by Bresenham steps)",
        GRID_SETUP(40, 24, 0.15) "g[12 * W + 20] = 0 local o = array(W * H, 'u8')\n",
        "o:fill(0) for r = 0, 63 do local a = r / 64 local dx, dy = cos(a), sin(a)\n"
        " for i = 0, 8 do local x, y = flr(20.5 + dx * i), flr(12.5 + dy * i) if x < 0 or x >= W or y < 0 or y >= H then break end o[y * W + x] = 1 if g[y * W + x] == 1 then break end end end",
        "fov(g, W, 20, 12, 8, o)", 15);
    row("array sum + count, 1024 elements", "local a = array(1024, 'u8') for i = 0, 1023 do a[i] = i % 7 end\n",
        "local s, c = 0, 0 for i = 0, 1023 do s += a[i] if a[i] == 3 then c += 1 end end", "local s, c = a:sum(), a:count(3)", 3);
    row("array equal, 1024 elements", "local a, b = array(1024, 'u8'), array(1024, 'u8')\n",
        "local same = true for i = 0, 1023 do if a[i] ~= b[i] then same = false break end end", "local same = a:equal(b)", 50);
    row("shuffle 100 items", "local t = {} for i = 1, 100 do t[i] = i end\n",
        "for i = #t, 2, -1 do local j = 1 + flr(rnd(i)) t[i], t[j] = t[j], t[i] end", "shuffle(t)", 4);
    row("wrap 200 characters to 40 columns", "local s = string.rep('lorem ipsum dolor sit amet ', 8)\n",
        "local lines, cur = {}, '' for w in s:gmatch('%S+') do if #cur + #w + 1 > 40 and #cur > 0 then add(lines, cur) cur = w else cur = #cur > 0 and cur .. ' ' .. w or w end end add(lines, cur)",
        "local lines = wrap(s, 40)", 3);
    row("serialize 200 records {id, hp, name}", "local t = {} for i = 1, 200 do t[i] = {id = i, hp = i * 0.5, name = 'unit' .. i} end\n"
        "local function ser(v) local k = type(v) if k == 'table' then local o = '{' for key, x in pairs(v) do o ..= '[' .. ser(key) .. ']=' .. ser(x) .. ',' end return o .. '}' elseif k == 'string' then return '\"' .. v .. '\"' else return tostr(v) end end\n",
        "local s = ser(t)", "local s = serialize(t)", 2);
    static const char *const SIZES[] = {"50", "100", "200", "400"};
    for (int i = 0; i < 4; i++) {
        char setup[600], name[80], after[160];
        snprintf(setup, sizeof setup, "local N = %s local L = {} srand(9) for i = 1, N do L[i] = {x = rnd(380), y = rnd(220), w = 10 + rnd(10), h = 10 + rnd(10)} end\n"
                 "local xs, ys, ws, hs = array(N, 'f32'), array(N, 'f32'), array(N, 'f32'), array(N, 'f32') for i = 1, N do local b = L[i] xs[i - 1], ys[i - 1], ws[i - 1], hs[i - 1] = b.x, b.y, b.w, b.h end\n", SIZES[i]);
        snprintf(name, sizeof name, "overlaps, %s boxes in a list", SIZES[i]);
        row(name, setup, "local out = {} for i = 1, N - 1 do local a = L[i] for j = i + 1, N do local b = L[j]\n"
            " if a.x < b.x + b.w and b.x < a.x + a.w and a.y < b.y + b.h and b.y < a.y + a.h then out[#out + 1] = {i, j} end end end", "local out = overlaps(L)", i ? 5 : 3);
        snprintf(name, sizeof name, "overlaps, %s boxes in arrays", SIZES[i]);
        snprintf(after, sizeof after, "local out = overlaps(xs, ys, ws, hs)");
        row(name, setup, "local out = {} for i = 1, N - 1 do local a = L[i] for j = i + 1, N do local b = L[j]\n"
            " if a.x < b.x + b.w and b.x < a.x + a.w and a.y < b.y + b.h and b.y < a.y + a.h then out[#out + 1] = {i, j} end end end", after, i ? 5 : 3);
    }
    row("overlaps, 20 bullets x 30 enemies", "local A, B = {}, {} srand(4) for i = 1, 20 do A[i] = {x = rnd(380), y = rnd(220), w = 4, h = 4} end for i = 1, 30 do B[i] = {x = rnd(380), y = rnd(220), w = 14, h = 14} end\n",
        "local out = {} for i = 1, 20 do local a = A[i] for j = 1, 30 do local b = B[j]\n if a.x < b.x + b.w and b.x < a.x + a.w and a.y < b.y + b.h and b.y < a.y + a.h then out[#out + 1] = {i, j} end end end",
        "local out = overlaps(A, B)", 3);
    row("a:add, 200 f32 elements", "local a, b = array(200, 'f32'), array(200, 'f32') for i = 0, 199 do a[i], b[i] = i, 2 end\n",
        "for i = 0, 199 do a[i] = a[i] + 0.5 * b[i] end", "a:add(b, 0.5)", 10);
    row("a:add, x += vx of 200 records", "local r = array(800, 'f32') for i = 0, 799 do r[i] = i end\n",
        "for i = 0, 799, 4 do r[i] = r[i] + r[i + 2] end", "r:add(r, 1, 0, 200, 4, 2, 4)", 10);
    row("vec_step, 200 bodies with drag and a speed cap", "local px, py, vx, vy = array(200, 'f32'), array(200, 'f32'), array(200, 'f32'), array(200, 'f32') for i = 0, 199 do vx[i], vy[i] = 1 + i % 5, 2 end\n",
        "for i = 0, 199 do local ux, uy = vx[i] * 0.9, vy[i] * 0.9 local s = ux * ux + uy * uy if s > 9 then local k = 3 / sqrt(s) ux, uy = ux * k, uy * k end vx[i], vy[i] = ux, uy px[i] = px[i] + ux py[i] = py[i] + uy end",
        "vec_step(px, py, vx, vy, 200, 0.1, 3)", 10);
    row("segs_circles, 200 shots x 100 ships", "local ns, nc = 200, 100 local S, C, out = array(ns * 4, 'f32'), array(nc * 3, 'f32'), array(ns * 3, 'f32') srand(5)\n"
        "for i = 0, ns - 1 do S[4 * i], S[4 * i + 1], S[4 * i + 2], S[4 * i + 3] = rnd(400), rnd(240), rnd(30) - 15, rnd(30) - 15 end for i = 0, nc - 1 do C[3 * i], C[3 * i + 1], C[3 * i + 2] = rnd(400), rnd(240), 8 end\n",
        "local hits = 0 for s = 0, ns - 1 do local px, py, dx, dy = S[4 * s], S[4 * s + 1], S[4 * s + 2], S[4 * s + 3] local best = 2 for c = 0, nc - 1 do local fx, fy = px - C[3 * c], py - C[3 * c + 1]\n"
        " local a, b, cc = dx * dx + dy * dy, 2 * (fx * dx + fy * dy), fx * fx + fy * fy - 64 local t = nil if cc <= 0 then t = 0 elseif a > 0 then local d = b * b - 4 * a * cc if d >= 0 then local u = (-b - sqrt(d)) / (2 * a) if u >= 0 and u <= 1 then t = u end end end\n"
        " if t and t < best then best = t end end if best <= 1 then out[hits] = best hits += 1 end end",
        "local hits = segs_circles(S, ns, C, nc, out, 2)", 20);
}
