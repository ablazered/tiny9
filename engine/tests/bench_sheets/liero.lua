local LW, LH, NW, VH = 504, 350, 16, 214
local seed = 3
local function rnd(n) seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF return (seed >> 8) % n end
local function mask(lo, hi) return (-1 >> lo) & ~(-1 >> (hi + 1)) end
local D, R, RS, DIRTY = {}, {}, {}, {}
local PACK, spack, sunpack, RT = ">" .. string.rep("i4", NW), string.pack, table.unpack, {}
local edge = (1 << (32 - (LW & 31))) - 1
for y = 0, LH - 1 do
  local d, r = {}, {}
  for k = 1, NW do d[k] = rnd(0x7FFFFFFF) ~ (rnd(2) << 31) r[k] = (y >= 300 or rnd(40) == 0) and -1 or 0 end
  d[NW] = d[NW] & ~edge r[NW] = r[NW] & ~edge
  D[y], R[y], DIRTY[y] = d, r, true
end
local CRATER = {}
for r = 0, 15 do local v = 0 for x = 0, 15 do if (x - 7.5) ^ 2 + (r - 7.5) ^ 2 < 50 then v = v | (1 << (15 - x)) end end CRATER[r + 1] = v end

local function row(y)
  local d, r = D[y], R[y]
  local dm = (y & 1) == 0 and 0xAAAAAAAA or 0x55555555
  for k = 1, NW do RT[k] = r[k] | (d[k] & dm) end
  return spack(PACK, sunpack(RT, 1, NW))
end

local solid, any_rock, effect, strip
if MODE == "lua" then
  function solid(x, y)
    if x < 0 or x >= LW or y < 0 or y >= LH then return true end
    local k = (x >> 5) + 1
    return ((D[y][k] | R[y][k]) & (1 << (31 - (x & 31)))) ~= 0
  end
  function any_rock(x0, y0, x1, y1)
    x0, y0, x1, y1 = math.max(x0, 0), math.max(y0, 0), math.min(x1, LW), math.min(y1, LH)
    if x0 >= x1 then return false end
    local k0, k1 = x0 >> 5, (x1 - 1) >> 5
    for y = y0, y1 - 1 do
      for k = k0, k1 do
        local m = mask(k == k0 and (x0 & 31) or 0, k == k1 and ((x1 - 1) & 31) or 31)
        if R[y][k + 1] & m ~= 0 then return true end
      end
    end
    return false
  end
  function effect(cx, cy)
    local x0 = cx - 7
    local k0, sh = x0 // 32, x0 % 32
    for r = 0, 15 do
      local y, bits = cy - 7 + r, CRATER[r + 1]
      if bits ~= 0 and y >= 0 and y < LH - 1 then
        local m = bits << 16
        local lo, hi = m >> sh, sh > 0 and m << (32 - sh) or 0
        local d = D[y]
        for j = 0, 1 do
          local k, mm = k0 + j, j == 0 and lo or hi
          if mm ~= 0 and k >= 0 and k < NW then d[k + 1] = d[k + 1] & ~mm end
        end
        DIRTY[y] = true
      end
    end
  end
  function strip(y0, y1)
    for y = y0, y1 do if DIRTY[y] then RS[y + 1] = row(y) DIRTY[y] = nil end end
    return table.concat(RS, "", y0 + 1, y1 + 1)
  end
else
  local ds, rs, vs = {}, {}, {}
  for y = 0, LH - 1 do ds[#ds + 1] = spack(PACK, sunpack(D[y], 1, NW)) .. spack(PACK, sunpack(R[y], 1, NW)) vs[#vs + 1] = row(y) end
  sheet(0, table.concat(ds), 1024, LH)              -- Sheet 0 (bit plane only): dirt at x, rock at x + 512.
  sheet(1, table.concat(vs), 512, LH)
  local w = {}
  for y = 0, 127 do
    local r = ""
    if y < 32 then r = string.rep(y % 2 == 0 and "\xAA" or "\x55", 64)
    elseif y >= 64 and y < 80 then r = string.char(CRATER[y - 63] >> 8, CRATER[y - 63] & 255) .. string.rep("\0", 62)
    else r = string.rep("\0", 64) end
    w[#w + 1] = r
  end
  sheet(2, table.concat(w), 512, 128)
  sheet(0)
  function solid(x, y)
    if x < 0 or x >= LW or y < 0 or y >= LH then return true end
    return sget(x, y) ~= 0 or sget(x + 512, y) ~= 0
  end
  function any_rock(x0, y0, x1, y1)
    x0, y0, x1, y1 = math.max(x0, 0), math.max(y0, 0), math.min(x1, LW), math.min(y1, LH)
    return scount(x0 + 512, y0, x1 - x0, y1 - y0) > 0
  end
  function effect(cx, cy)
    local x0, y0 = cx - 7, cy - 7
    sheet(0) sheetop("andnot", 0, 64, 16, 16, x0, y0, 2)
    sheet(2) sheetop("copy", x0, y0, 16, 16, 0, 96, 0)
    sheetop("and", x0 & 1, y0 & 1, 16, 16, 0, 96)
    sheet(1) sheetop("copy", x0 + 512, y0, 16, 16, x0, y0, 0)
    sheetop("or", 0, 96, 16, 16, x0, y0, 2)
    sheet(0)
  end
end

local f, acc = 0, 0
function init() end
local PX, PY = {}, {}
for k = 1, 100 do PX[k], PY[k] = 20 + rnd(440), 20 + rnd(300) end
function update()
  f = f + 1
  if OPS == "solid" then for k = 1, 100 do if solid(PX[k], PY[k]) then acc = acc + 1 end end
  elseif OPS == "any_rock" then for k = 1, 100 do local x, y = PX[k], PY[k] if any_rock(x, y, x + 33, y + 33) then acc = acc + 7 end end
  elseif OPS == "effect" then for k = 1, 100 do effect(PX[k], PY[k]) end
  elseif OPS == "none" then for k = 1, 100 do local x, y = PX[k], PY[k] if x then acc = acc + 1 end end
  elseif OPS == nil then
    for k = 1, 100 do if solid(10 + rnd(480), 10 + rnd(330)) then acc = acc + 1 end end
    local ax, ay = 10 + rnd(440), 10 + rnd(300)
    if any_rock(ax, ay, ax + 33, ay + 33) then acc = acc + 7 end
    if f % 5 == 0 then effect(20 + rnd(460), 20 + rnd(310)) end
  end
  if FULL and MODE == "lua" then for y = 0, LH - 1 do DIRTY[y] = true end end
end
function draw()
  local ox, oy = (f * 3 + acc) % 100, (f * 2 + acc) % 100
  cls(0)
  if OPS ~= nil and OPS ~= "strip" then return end
  if MODE == "lua" then blit(strip(oy, oy + VH - 1), NW * 32, VH, -ox, 0, 0)
  else sheet(1) sspr(0, oy, 512, VH, -ox, 0) sheet(0) end
end
