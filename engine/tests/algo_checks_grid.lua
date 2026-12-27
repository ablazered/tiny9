local function nbrs(diag) local t = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}} if diag then for _, p in ipairs({{1, -1}, {1, 1}, {-1, 1}, {-1, -1}}) do t[#t + 1] = p end end return t end

section(function()
  for _, c in ipairs(V.flood) do
    local w, h, cells, x, y, v, diag, want, count = c[1], c[2], c[3], c[4], c[5], c[6], c[7] == 1, c[8], c[9]
    local a = arr(cells) local got = a:flood(w, x, y, v, diag)
    ok(lst(a) == table.concat(want, ",") and got == count, "flood vector " .. w .. "x" .. h .. " " .. x .. "," .. y .. " -> " .. v .. ": " .. got .. " ~= " .. count)
    eq(a:flood(w, x, y, v, diag), 0, "flood twice changes nothing")
  end
  local a = arr({1, 1, 0, 1, 0, 0}, "i16") eq(a:flood(3, 0, 0, 5), 3, "flood on i16") eq(lst(a), "5,5,0,5,0,0", "flood result")
  local f = arr({0.5, 0.5, 0.25, 0.5}, "f32") eq(f:flood(2, 0, 0, 1.5), 3, "f32 cells with equal values") eq(f[0], 1.5, "f32 keeps the fraction") eq(f[2], 0.25, "f32 other value stays")
  local u = arr({0, 0, 0, 0}) eq(u:flood(2, 0, 0, 256), 0, "a value that wraps to the old one changes nothing")
  eq(u:flood(2, 5, 5, 1), 0, "a seed outside") eq(u:flood(2, -1, 0, 1), 0, "a seed outside (negative)") eq(array(0):flood(1, 0, 0, 1), 0, "an empty array") eq(u:flood(2, 0, 0, 1), 4, "flood the whole array")
  ok(fails(u.flood, u, 0, 0, 0, 1), "width 0") eq(u:flood(9, 0, 0, 1), 0, "a width over the length leaves no cells")
  local d = arr({1, 0, 0, 1}) eq(d:flood(2, 0, 0, 7, false), 1, "4 neighbors do not cross a corner") d = arr({1, 0, 0, 1}) eq(d:flood(2, 0, 0, 7, true), 2, "8 neighbors do")
  local big = array(65536, "u8") eq(big:flood(256, 3, 3, 1), 65536, "flood a 256 x 256 grid")
end)

local function free(w, h, wall, x, y) return x >= 0 and x < w and y >= 0 and y < h and wall[y * w + x + 1] == 0 end

section(function()
  for _, c in ipairs(V.paths) do
    local w, h, wall, cost, diag, sx, sy, gx, gy, dist = c[1], c[2], c[3], c[4], c[5] == 1, c[6], c[7], c[8], c[9], c[10]
    local grid, out = arr(wall), array(w * h, "i16")
    local reached = out:distmap(grid, w, sx, sy, diag, cost and arr(cost) or nil) local cnt = 0 for i = 1, w * h do if dist[i] >= 0 then cnt += 1 end end
    ok(lst(out) == table.concat(dist, ","), "distmap vector " .. w .. "x" .. h .. " from " .. sx .. "," .. sy) eq(reached, cnt, "distmap returns the cells reached")
    local path = astar(grid, w, sx, sy, gx, gy, diag, cost and arr(cost) or nil)
    local want = dist[gy * w + gx + 1]
    if want < 0 then ok(path == nil, "astar finds no path where there is none")
    else
      ok(path != nil, "astar finds the path") ok(path[1][1] == sx and path[1][2] == sy and path[#path][1] == gx and path[#path][2] == gy, "the path runs from start to goal")
      local total = 0
      for i = 2, #path do
        local px, py, qx, qy = path[i - 1][1], path[i - 1][2], path[i][1], path[i][2] local dx, dy = qx - px, qy - py
        ok(abs(dx) <= 1 and abs(dy) <= 1 and (dx != 0 or dy != 0) and (diag or dx == 0 or dy == 0), "every step goes to a neighbor")
        ok(free(w, h, wall, qx, qy), "every step is on a free cell")
        if dx != 0 and dy != 0 then ok(free(w, h, wall, px + dx, py) and free(w, h, wall, px, py + dy), "no corner cutting") end
        total += cost and max(1, cost[qy * w + qx + 1]) or 1
      end
      eq(total, want, "the path costs what the distance field says")
    end
  end
  local g = array(9, "u8") local p = astar(g, 3, 1, 1, 1, 1) eq(#p, 1, "start is goal") eq(p[1][1], 1, "start is goal x")
  g[4] = 1 ok(astar(g, 3, 1, 1, 0, 0) == nil and astar(g, 3, 0, 0, 1, 1) == nil and astar(g, 3, 0, 1, 2, 2) != nil, "a start or goal in a wall has no path")
  ok(astar(g, 3, 0, 0, 7, 7) == nil and astar(g, 3, -1, 0, 1, 1) == nil, "outside the grid has no path")
  local line = array(25, "u8") for y = 0, 4 do line[y * 5 + 2] = 1 end ok(astar(line, 5, 0, 0, 4, 4, true) == nil, "a wall across the grid blocks it")
  local pf = astar(array(30, "u8"), 10, 0, 0, 9, 2, true) eq(#pf, 10, "8 neighbors: the shortest of 10") eq(#astar(array(30, "u8"), 10, 0, 0, 9, 2), 12, "4 neighbors: 12")
  local d1 = array(30, "i16") local d2 = array(30, "i16") d1:distmap(array(30, "u8"), 10, 0, 0) d2:distmap(array(30, "u8"), 10, 0, 0, false, array(30, "u8")) ok(d1:equal(d2), "a cost array of zeros counts as 1")
  local uu = array(4, "u8") uu:distmap(array(4, "u8"), 2, 0, 0) eq(lst(uu), "0,1,1,2", "distmap into u8")
  local wl = arr({1, 0}) local o = array(2, "i16") eq(o:distmap(wl, 2, 0, 0), 0, "a target in a wall") eq(lst(o), "-1,-1", "everything unreachable")
  local big = array(100 * 100, "u8") local b2 = array(100 * 100, "i16") eq(b2:distmap(big, 100, 0, 0, true), 10000, "distmap on 10 000 cells") eq(b2[9999], 99, "king distance")
  ok(fails(o.distmap, o, wl, 2, 0, 0, false, array(1, "u8")), "a cost array smaller than the grid") ok(fails(array(1, "i16").distmap, array(1, "i16"), wl, 2, 0, 0), "an output smaller than the grid")
  ok(fails(astar, 5, 3), "astar needs an array")
end)

section(function()
  local function cell(g, w, x, y) return g[y * w + x] end
  for _, c in ipairs(V.rays) do
    local w, h, solid, x, y, dx, dy, maxd, want = c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9]
    local d, cx, cy, side, u = raycast(arr(solid), w, x, y, dx, dy, maxd < 1e29 and maxd or nil)
    if not want then ok(d == nil, "raycast misses")
    else ok(d != nil and cx == want[2] and cy == want[3] and side == want[4] and abs(d - want[1]) < 1e-3 and abs(u - want[5]) < 2e-3, "raycast vector " .. x .. "," .. y .. " d " .. dx .. "," .. dy) end
  end
  local g = array(25, "u8") for i = 0, 4 do g[i] = 1 g[20 + i] = 1 g[i * 5] = 1 g[i * 5 + 4] = 1 end
  local d, cx, cy, side, u = raycast(g, 5, 2.5, 2.5, 1, 0) eq(d, 1.5, "a ray along x to the wall") eq(cx, 4, "wall x") eq(cy, 2, "wall y") eq(side, 0, "vertical face") eq(u, 0.5, "u along the face")
  d, cx, cy, side, u = raycast(g, 5, 2.5, 2.5, 0, -3) eq(d, 1.5, "up") eq(cy, 0, "wall above") eq(side, 1, "horizontal face") d = raycast(g, 5, 2.5, 2.5, -1, 0) eq(d, 1.5, "left")
  eq(raycast(g, 5, 2.5, 2.5, 1, 0, 1), nil, "the wall is farther than maxd") eq(raycast(g, 5, 2.5, 2.5, 1, 0, 1.5) != nil, true, "the wall is at maxd")
  d, cx, cy = raycast(g, 5, 1.5, 1.5, 0, 0) eq(d, nil, "a zero direction") eq(raycast(array(25, "u8"), 5, 2.5, 2.5, 1, 1), nil, "an empty map has no hit") eq(raycast(g, 5, 9, 9, 1, 0), nil, "a start outside")
  d, cx, cy, side, u = raycast(g, 5, 0.5, 2.5, 1, 0) eq(d, 0, "a start in a wall hits at once") eq(cx, 0, "that wall")
  d = raycast(g, 5, 1.5, 1.5, 1, 1) ok(abs(d - 3.5355) < 0.01, "a diagonal ray: " .. tostr(d))
  local hits, cells, worst, total, real = 0, 0, 0, 0, 0
  for t = 1, 220 do
    local m = array(64, "u8") for i = 0, 63 do m[i] = rnd(1) < 0.15 and 1 or 0 end
    local x, y, a = 0.5 + rnd(7), 0.5 + rnd(7), rnd(1) local dx, dy = cos(a), sin(a) m[flr(y) * 8 + flr(x)] = 0
    local rd, rcx, rcy = raycast(m, 8, x, y, dx, dy)
    local sd, scx, scy = nil, nil, nil
    for s = 1, 64 * 12 do local px, py = x + dx * s / 64, y + dy * s / 64
      if px < 0 or py < 0 or px >= 8 or py >= 8 then break end
      if m[flr(py) * 8 + flr(px)] == 1 then sd, scx, scy = s / 64, flr(px), flr(py) break end end
    total += 1
    if (rd == nil) == (sd == nil) then
      hits += 1
      if rd then
        real += 1
        if rcx == scx and rcy == scy then cells += 1 end
        worst = max(worst, abs(rd - sd))
      end
    end
  end
  ok(hits >= total - 4, "raycast and the walk agree on hit or miss: " .. hits .. "/" .. total) ok(worst <= 1 / 64 + 0.001, "distance within a step: " .. worst) ok(real > 60 and cells >= real - 3, "same cell: " .. cells .. "/" .. real)
end)

section(function()
  for _, c in ipairs(V.fov) do
    local w, h, opaque, ox, oy, radius, want = c[1], c[2], c[3], c[4], c[5], c[6], c[7]
    local out = array(w * h, "u8") out:fill(3) local n = fov(arr(opaque), w, ox, oy, radius, out)
    local mark = {} for i = 1, w * h do mark[i] = 0 end for _, i in ipairs(want) do mark[i + 1] = 1 end
    ok(lst(out) == table.concat(mark, ",") and n == #want, "fov vector " .. w .. "x" .. h .. " at " .. ox .. "," .. oy .. " r " .. radius .. ": " .. n .. " ~= " .. #want)
  end
  local open = array(81, "u8") local out = array(81, "u8") local n = fov(open, 9, 4, 4, 2, out) eq(n, 13, "an open field, radius 2: a disc of 13") eq(out[40], 1, "the origin is seen")
  eq(fov(open, 9, 4, 4, 0, out), 1, "radius 0 sees the origin only") eq(fov(open, 9, 9, 9, 3, out), 0, "an origin outside sees nothing") eq(out:sum(), 0, "out is cleared")
  eq(fov(open, 9, 4, 4, 100, out), 81, "a big radius is limited, a small map is all seen") 
  for t = 1, 40 do
    local w, h = 6 + flr(rnd(8)), 5 + flr(rnd(6)) local m = array(w * h, "u8") for i = 0, w * h - 1 do m[i] = rnd(1) < 0.2 and 1 or 0 end
    local o1, o2 = array(w * h, "u8"), array(w * h, "u8")
    for k = 1, 8 do
      local a, b = flr(rnd(w * h)), flr(rnd(w * h)) m[a] = 0 m[b] = 0
      fov(m, w, a % w, a \ w, 20, o1) fov(m, w, b % w, b \ w, 20, o2)
      ok(o1[b] == o2[a], "fov is symmetric on open cells")
    end
  end
  local wall = array(25, "u8") wall[12] = 1 local o = array(25, "u8") fov(wall, 5, 2, 2, 5, o) eq(o[12], 1, "an opaque cell next to the viewer is seen") fov(wall, 5, 0, 2, 5, o) eq(o[14], 0, "a wall hides the cell behind it")
end)

section(function()
  local function named(list) local t = {} for i, b in ipairs(list) do t[i] = {x = b[1], y = b[2], w = b[3], h = b[4]} end return t end
  local function show(p, d) d = d or 0 local t = {} for i, pr in ipairs(p) do t[i] = (pr[1] + d) .. "-" .. (pr[2] + d) end return table.concat(t, " ") end
  local function cols(list) local x, y, w, h = array(#list, "f32"), array(#list, "f32"), array(#list, "f32"), array(#list, "f32") for i, b in ipairs(list) do x[i - 1], y[i - 1], w[i - 1], h[i - 1] = b[1], b[2], b[3], b[4] end return x, y, w, h end
  for _, c in ipairs(V.overlaps) do
    local A, B, want = c[1], c[2], c[3]
    local got = B and overlaps(named(A), named(B)) or overlaps(named(A))
    ok(show(got) == show(want), "overlaps vector " .. #A .. " boxes") ok(show(overlaps(A, B)) == show(want), "positional boxes")
    local ax, ay, aw, ah = cols(A)
    if B then local bx, by, bw, bh = cols(B) ok(show(overlaps(ax, ay, aw, ah, bx, by, bw, bh), 1) == show(want), "overlaps with arrays (two sets), 0-based") else ok(show(overlaps(ax, ay, aw, ah), 1) == show(want), "overlaps with arrays, 0-based") end
  end
  ok(#overlaps({{x = 0, y = 0, w = 10, h = 10}, {x = 10, y = 0, w = 5, h = 5}}) == 0, "touching edges do not overlap") ok(#overlaps({{x = 0, y = 0, w = 10, h = 10}, {x = 9.5, y = 9.5, w = 5, h = 5}}) == 1, "overlapping corners")
  eq(#overlaps({{0, 0, 0, 5}, {0, 0, 5, 5}}), 0, "an empty box overlaps nothing") eq(#overlaps({}), 0, "no boxes") eq(#overlaps({}, {}), 0, "no boxes in two lists") eq(#overlaps({{0, 0, 5, 5}}, {}), 0, "one list against none")
  eq(#overlaps({{x = 0, y = 0, width = 4, height = 4}, {x = 2, y = 2, width = 4, height = 4}}), 1, "width and height are accepted") eq(#overlaps({5, "a", {x = 0, y = 0, w = 3, h = 3}}), 0, "entries that are not boxes are empty")
  local pairs2 = overlaps({{0, 0, 10, 10}, {5, 5, 10, 10}, {20, 20, 5, 5}}, {{8, 8, 2, 2}, {21, 21, 1, 1}}) eq(show(pairs2), "1-1 2-1 3-2", "two lists: a index, b index")
  for t = 1, 40 do
    local n = 20 + flr(rnd(120)) local list, want = {}, {}
    for i = 1, n do list[i] = {x = rnd(300), y = rnd(200), w = 1 + rnd(30), h = 1 + rnd(30)} end
    for i = 1, n do local a = list[i] for j = i + 1, n do local b = list[j] if a.x < b.x + b.w and b.x < a.x + a.w and a.y < b.y + b.h and b.y < a.y + a.h then want[#want + 1] = {i, j} end end end
    ok(show(overlaps(list)) == show(want), "overlaps equals brute force " .. n)
  end
  local crowd = {} for i = 1, 150 do crowd[i] = {0, 0, 5, 5} end eq(#overlaps(crowd), 11175 > 4096 and 4096 or 11175, "150 stacked boxes make 11175 pairs, cut at 4096")
  local x4, y4, w4, h4 = array(2, "f32"), array(2, "f32"), array(2, "f32"), array(2, "f32") x4[1], w4[0], h4[0], w4[1], h4[1] = 3, 5, 5, 5, 5
  local pa = overlaps(x4, y4, w4, h4) eq(pa[1][1], 0, "the array form gives 0-based indices") eq(pa[1][2], 1, "the second box is index 1") eq(x4[pa[1][2]], 3, "an index reads the box from the array")
  local pc = overlaps(crowd) eq(pc[1][1], 1, "the pairs come in order") eq(pc[1][2], 2, "from (1, 2)") eq(overlaps({{0, 0, 5, 5}, {1, 1, 5, 5}, {2, 2, 5, 5}})[3][2], 3, "pairs sorted by the first index, then the second")
end)

section(function()
  local function deep(a, b, seen)
    if type(a) != type(b) then return false end
    if type(a) != "table" then return a == b and (math.type(a) == math.type(b)) end
    if seen[a] then return seen[a] == b end seen[a] = b
    for k, v in pairs(a) do if type(k) == "table" then return true end if not deep(v, b[k], seen) then return false end end
    for k in pairs(b) do if a[k] == nil then return false end end return true
  end
  for _, c in ipairs(V.ser) do
    local s = serialize(c[1]) ok(s == c[2], "serialize bytes of " .. tostr(c[1])) local back = deserialize(s) ok(deep(c[1], back, {}), "round trip of " .. tostr(c[1]))
  end
  local t = {name = "x", list = {1, 2, 3}, flag = true, nested = {a = {b = {c = 0.25}}}, [10] = "ten", [-2] = "neg", [1.5] = "frac", [true] = "yes"} t.self = t t.again = t.list t.list[4] = t.nested
  local r = deserialize(serialize(t))
  ok(r.self == r and r.again == r.list and r.list[4] == r.nested and r.nested.a.b.c == 0.25 and r[10] == "ten" and r[-2] == "neg" and r[1.5] == "frac" and r[true] == "yes", "shared tables and cycles survive")
  local key = {} local tk = {[key] = 1, other = key} local rk = deserialize(serialize(tk)) local k2 for k, v in pairs(rk) do if type(k) == "table" then k2 = k end end ok(k2 != nil and rk.other == k2, "a table as a key")
  eq(math.type(deserialize(serialize(3))), "integer", "a whole number stays whole") eq(math.type(deserialize(serialize(3.5))), "float", "a fraction stays a fraction") eq(deserialize(serialize(2147483647)), 2147483647, "int32 max")
  local s = "" for i = 0, 255 do s ..= chr(i) end eq(deserialize(serialize(s)), s, "every byte in a string") eq(deserialize(serialize({s, s}))[2], s, "strings in a table")
  local blob = serialize({1, "two", {3, 4.5, {true, false}}, k = {v = 1}})
  for i = 1, #blob - 1 do local v, msg = deserialize(blob:sub(1, i)) ok(v == nil and type(msg) == "string", "a truncated string is refused at " .. i) end
  local v, msg = deserialize("") ok(v == nil and msg != nil, "an empty string") v, msg = deserialize("garbage") ok(v == nil and msg != nil, "garbage") v, msg = deserialize(blob .. "x") ok(v == nil, "extra bytes") v, msg = deserialize(7) ok(v == nil, "not a string")
  for i = 1, 300 do local g = "\1" for j = 1, 1 + flr(rnd(12)) do g ..= chr(flr(rnd(9))) end local r1 = deserialize(g) end
  local deepl = {} local cur = deepl for i = 1, 100 do cur[1] = {} cur = cur[1] end ok(type(serialize(deepl)) == "string", "a deep table serializes (cut at 64)") ok(deserialize(serialize(deepl)) != nil, "and loads")
  local withfn = deserialize(serialize({a = 1, f = function() end, b = {c = print}})) eq(withfn.a, 1, "a function inside is left out, the rest stays") eq(withfn.f, nil, "the function is gone") eq(deserialize(serialize(print)), nil, "a function alone is nil")
  local save = {} for i = 1, 200 do save[i] = {id = i, hp = i * 0.5, name = "unit" .. i} end ok(#serialize(save) < 7000 and #serialize(save) > 5000, "a 200-entry save is " .. #serialize(save) .. " bytes")
  local ref = deserialize(serialize(save)) eq(ref[200].name, "unit200", "a big table")
  for t = 1, 40 do
    local nodes = {} for i = 1, 12 do nodes[i] = {} end
    for i = 1, 12 do for k = 1, 3 do local key = rnd({"a", "b", "c", 1.5, 7}) local val = rnd(3) local pick = flr(rnd(4))
      nodes[i][key] = pick == 0 and nodes[1 + flr(rnd(12))] or pick == 1 and flr(rnd(1000)) or pick == 2 and "s" .. flr(rnd(9)) or val end end
    local back = deserialize(serialize(nodes)) ok(deep(nodes, back, {}), "a random graph round trip " .. t)
  end
end)

local cur = 1
function _update()
  if cur > #sections then return end
  local f = sections[cur] printh("section " .. cur) cur += 1
  f()
  if cur > #sections then dset(0, n) dset(1, 1) end
end
function _draw() end
