-- Checksums of float results that match on all hosts and boards, without host C library math. FN: results a program can read. PIC: pictures only.
local seed = 7
local function r32() seed = seed * 1664525 + 1013904223 return seed ~ (seed >> 13) end
local function rf(s) return ((r32() >> 8) & 0xffff) * s - 0x7fff * s end
local function up(s) return ((r32() >> 8) & 0xffff) * s end
local h, count = 0, 0
local pack, unpack4, mtype = string.pack, string.unpack, math.type
local function mix(...)
  for i = 1, select("#", ...) do
    local v = select(i, ...)
    if v == nil then v = -1 elseif v == true then v = 1 elseif v == false then v = 0 end
    if v ~= v then v = 0x7fc00000 elseif mtype(v) == "float" then v = unpack4("<i4", pack("<f", v)) end
    h = (h ~ v) * 16777619 count = count + 1
  end
end
local function mixa(a, n) for i = 0, (n or #a) - 1 do mix(a[i]) end end
local function fill(n, f) local a = array(n, "f32") for i = 0, n - 1 do a[i] = f(i) end return a end
local function fr(n, s) return fill(n, function() return rf(s) end) end
local function pict() grab(1, 0, 0, 0, 0, 240, 128) sheet(1) local s = sheetpack(0, 0, 240, 128) sheet(0) for i = 1, #s - 3, 4 do h = (h ~ unpack4("<i4", s, i)) * 16777619 end end

local G = 24
local cells, mats, pats, ports = array(G * G * 2, "f32"), array(G * G * 6, "u8"), array(8, "u16"), array(18, "f32")
local cam = array(CAM_FIELDS, "f32")
local function scene()
  for z = 0, G - 1 do for x = 0, G - 1 do
    local open = (x >= 2 and x <= 9 and z >= 2 and z <= 9) or (x >= 14 and x <= 21 and z >= 14 and z <= 21)
    if open then cells[(z * G + x) * 2] = ((x * 7 + z * 3) % 4) * 0.07 cells[(z * G + x) * 2 + 1] = 2.6 + (x % 3) * 0.11 end
  end end
  for i = 0, #mats - 1 do mats[i] = 1 + i % 2 end
  for i = 0, 3 do pats[i] = 0x5a5a pats[i + 4] = 0x8421 end
  for i, v in ipairs({5, 10, GRID_S, 13, 17, GRID_E, 0, 18}) do ports[i - 1] = v end
  sheet(1, 240, 128, 8, 8) sheet(0)
end
local function look(i)
  local t = i * 0.037 + 0.011
  cam[CAM_EX], cam[CAM_EZ], cam[CAM_CELL], cam[CAM_H] = 4.3 + i * 0.21, 5.1 + i * 0.13, 1, 1.37
  cam[CAM_YAW_S], cam[CAM_YAW_C], cam[CAM_TILT_S], cam[CAM_TILT_C] = -sin(t), cos(t), -sin(0.013), cos(0.013)
  cam[CAM_FOCAL], cam[CAM_CX], cam[CAM_CY] = 131.7, 120, 64
  cam[CAM_SUN_E], cam[CAM_SUN_N], cam[CAM_SUN_U], cam[CAM_CW], cam[CAM_NIGHT], cam[CAM_RECURSE] = 0.31, 0.22, 0.92, 1, -1, 2
end

local hm, hp = array(48 * 48, "f32"), array(48 * 48, "u8")
local function mount(i)
  for i = 0, 48 * 48 - 1 do hm[i] = noise((i % 48) * 0.13, (i \ 48) * 0.13) * 31.7 hp[i] = 1 + i % 2 end
  cls(0) look(i) cam[CAM_EX], cam[CAM_EZ], cam[CAM_CELL], cam[CAM_H] = 201.7, 33.1, 9.7, 47.3
  cam[CAM_T0], cam[CAM_STEP], cam[CAM_REL], cam[CAM_TMAX] = 2, 1.3, 0.013, 400
  terrain(hm, hp, 48, pats, cam)
end

local FN = {
  {"sin cos", function() for i = 1, 300 do local a = rf(0.0003717) mix(sin(a), cos(a)) end end},
  {"atan2", function() for i = 1, 300 do mix(atan2(rf(0.0137), rf(0.0091))) end end},
  {"sqrt", function() for i = 1, 200 do mix(sqrt(up(0.371))) end end},
  {"dist hypot unit", function() for i = 1, 200 do local a, b, c, d = rf(0.0137), rf(0.0091), rf(0.0113), rf(0.0071) mix(dist(a, b, c, d), dist2(a, b, c, d), hypot(a, b), unit(c, d)) end end},
  {"rot polar", function() for i = 1, 200 do mix(rot(rf(0.0137), rf(0.0091), rf(0.00031))) mix(polar(up(0.0113), rf(0.00031))) end end},
  {"approach round", function() for i = 1, 200 do mix(approach(rf(0.0137), rf(0.0091), up(0.0013)), round(rf(0.0137), 0.3)) end end},
  {"intercept", function() for i = 1, 200 do mix(intercept(rf(0.0037), rf(0.0037), rf(0.00011), rf(0.00011), 1 + up(0.00007))) end end},
  {"lerp noise", function() noise_seed(5) for i = 1, 150 do mix(lerp(rf(0.0137), rf(0.0091), up(0.0000153)), noise(up(0.0037), up(0.0029), up(0.0011))) end end},
  {"xform", function() local a, b = fr(200, 0.0137), array(200, "f32") xform(a, 100, 0.137, 1.31, 3.7, -9.1, b) mixa(b) end},
  {"xform3 project", function() local a, b = fr(300, 0.0037), array(300, "f32") xform3(a, 100, fr(9, 0.0000311), 1.7, 2.3, 131.9, b) mixa(b) project(b, 100, 131.7, 120.3, 64.1, 0.01, b) mixa(b) end},
  {"vec_step", function() local x, y, u, v = fr(80, 0.0137), fr(80, 0.0091), fr(80, 0.00031), fr(80, 0.00027) for i = 1, 8 do vec_step(x, y, u, v, 80, 0.013, 7.3) end mixa(x) mixa(y) mixa(u) mixa(v) end},
  {"segs_circles", function()
    local s, c, o = fr(80, 0.0037), fill(120, function(i) return i % 3 == 2 and 3 + up(0.00013) or rf(0.0037) end), array(3000, "f32")
    local n = segs_circles(s, 20, c, 40, o, 1) mix(n) mixa(o, min(n * 3, 3000)) end},
  {"boxes_move", function()
    local b, o = fill(160, function(i) return i % 4 < 2 and up(0.0031) or 2 + up(0.000131) end), array(80, "f32")
    for i = 0, 39 do local x, y, n = boxes_move(b, 40, i, up(0.0031), up(0.0031), o) mix(x, y, n) mixa(o, min(n * 8, 80)) end end},
  {"box_query", function()
    local b, o = fill(160, function(i) return i % 4 < 2 and up(0.0031) or 2 + up(0.000131) end), array(160, "f32")
    for i = 1, 40 do local n = box_query(b, 40, up(0.0031), up(0.0031), 21.3, 17.9, o) mix(n) mixa(o, min(n * 8, 160)) end end},
  {"segs_boxes", function()
    local s, b, o = fill(80, function() return up(0.0031) end), fill(160, function(i) return i % 4 < 2 and up(0.0031) or 2 + up(0.000131) end), array(4000, "f32")
    local n = segs_boxes(s, 20, b, 40, o, 1) mix(n) mixa(o, min(n * 8, 4000)) end},
  {"vec_collide", function()
    local g = array(256, "u8") for i = 0, 255 do g[i] = (r32() >> 9) % 5 == 0 and 1 or 0 end
    local x, y, u, v = fill(60, function() return up(0.0018) end), fill(60, function() return up(0.0018) end), fr(60, 0.000211), fr(60, 0.000193)
    for i = 1, 6 do mix(vec_collide(x, y, u, v, 60, g, 16, 8, 0.53, 0.79)) end mixa(x) mixa(y) mixa(u) mixa(v) end},
  {"raycast", function()
    local g = array(256, "u8") for i = 0, 255 do g[i] = (r32() >> 9) % 7 == 0 and 1 or 0 end
    for i = 1, 150 do mix(raycast(g, 16, up(0.00024), up(0.00024), rf(0.0000311), rf(0.0000311), 20)) end end},
  {"sample", function()
    local g, x, y, o = fr(256, 0.0137), fr(120, 0.00031), fr(120, 0.00031), array(120, "f32")
    for m = 0, 1 do for w = 0, 3 do sample(g, 16, x, y, o, m, w) mixa(o) end end end},
  {"op", function()
    for _, n in ipairs({"sqrt", "sin", "cos", "div", "atan2"}) do local a, b = fr(100, 0.00137), fr(100, 0.00091) a:op(n, b) mixa(a) end end},
  {"grid_ray", function() for i = 1, 150 do mix(grid_ray(cells, mats, G, ports, 3.1 + up(0.00009), 3.1 + up(0.00009), 1.3, rf(0.0000311), rf(0.0000311), rf(0.0000031), 40)) end end},
  {"portal_transform", function() for i = 1, 60 do mix(portal_transform(cells, mats, G, ports, {i % 2}, i % 3 == 0, i % 2, 3.1 + up(0.00009), 3.1 + up(0.00009), 1.3)) end end},
  {"grid_project", function() for i = 1, 60 do look(i % 9) mix(grid_project(cells, mats, G, ports, cam, i % 2 == 0 and {0} or {}, up(0.00029), up(0.00029), up(0.00003))) end end},
  {"terrain_top terrain_dist", function() mount(2) for x = 0, 239, 3 do mix(terrain_top(x), terrain_dist(x)) end end},
  {"cam_project", function() for i = 1, 100 do look(i % 9) mix(cam_project(cam, up(0.00029), up(0.00029), up(0.00003))) end end},
  {"ease", function()
    for f in ("sine quad cubic quart quint expo circ back elastic bounce"):gmatch("%a+") do for _, d in ipairs({"in", "out", "inOut"}) do for i = 0, 40 do mix(ease(d .. f, i / 40)) end end end end},
}
local PIC = {
  {"gridview", function() for i = 1, 4 do cls(0) look(i * 2) gridview(cells, mats, G, pats, ports, cam) pict() end end},
  {"terrain", function() for i = 1, 4 do mount(i) pict() end end},
  {"shapes", function() cls(0) for i = 1, 40 do line(up(0.0036), up(0.0019), up(0.0036), up(0.0019), 7) circ(up(0.0036), up(0.0019), up(0.0003), 7) trifill(up(0.0036), up(0.0019), up(0.0036), up(0.0019), up(0.0036), up(0.0019), i % 8) end pict() end},
}
local list, total, at = {}, {FN = 0, PIC = 0}, 0
for _, t in ipairs({{"FN", FN}, {"PIC", PIC}}) do for _, f in ipairs(t[2]) do list[#list + 1] = {t[1], f[1], f[2]} end end
function _init() scene() end
function _draw()
  if at > #list then return end
  at = at + 1
  local f = list[at]
  if not f then for _, k in ipairs({"FN", "PIC"}) do printh(string.format("SAME total %s %08x", k, total[k])) end cls(0) print("done", 4, 4) return end
  h, count, seed = 0, 0, at * 7919
  local ok, e = pcall(f[3])
  printh(ok and string.format("SAME %s %s: %08x (%d)", f[1], f[2], h, count) or "SAME ERROR " .. f[2] .. ": " .. tostring(e))
  total[f[1]] = (total[f[1]] ~ h) * 16777619
end
