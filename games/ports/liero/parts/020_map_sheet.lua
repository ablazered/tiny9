-- Level sheets. 0: dirt, rock (at x+512) and solid (at x+1024). 1: drawn level. 2: masks. 3: scratch. Code outside M keeps sheet 0 selected.
local M = { hw = {} }
local RX, SX, ONES, MASKS = 512, 1024, 352, 368
local FX, STONE_SLOT = TCD.FXRAW, {}
local sheet, sget, scount, sheetop, sspr = sheet, sget, scount, sheetop, sspr

local function build_constants()
  local stones = {}
  for i, rows in pairs(TCD.G.STONE) do stones[#stones + 1] = rows; STONE_SLOT[i] = #stones - 1 end
  local n, rows = math.max(#FX, #stones), {}
  for k = 0, n - 1 do
    local fx, st = FX[k + 1], stones[k + 1]
    for r = 1, 16 do rows[#rows + 1] = string.pack(">I2I2", fx and fx.rows[r] or 0, st and st[r] or 0) .. string.rep("\0", 60) end
  end
  local pad = string.rep("\0", 64 * (MASKS - ONES - 1))
  sheet(2, string.rep(string.rep("\xAA", 64) .. string.rep("\x55", 64), 176) .. string.rep("\xFF", 64) .. pad .. table.concat(rows), 512, MASKS + 16 * n)
end

function M.clear()                                     -- The area outside the level counts as solid. Columns 504..511 are not part of the level.
  local dirt = string.rep("\xFF", 63) .. "\0"
  sheet(0, string.rep(dirt .. string.rep("\0", 64) .. dirt, LH), 1536, LH)
  sheet(1, string.rep(string.rep("\xAA", 63) .. "\0" .. string.rep("\x55", 63) .. "\0", LH // 2), 512, LH)
  sheet(3, 512, LH)
  sheet(0)
end
build_constants()
M.clear()

function M.solid(x, y)
  if x < 0 or x >= LW or y < 0 or y >= LH then return true end
  return sget(x + SX, y) ~= 0
end
function M.rock(x, y)
  if x < 0 or x >= LW or y < 0 or y >= LH then return true end
  return sget(x + RX, y) ~= 0
end
function M.dirt(x, y)
  if x < 0 or x >= LW or y < 0 or y >= LH then return false end
  return sget(x, y) ~= 0
end

local function halfwidths(r)
  local t = M.hw[r]
  if not t then
    t = {}
    for dy = 0, r do t[dy] = math.floor(math.sqrt(r * r - dy * dy) + 0.5) end
    M.hw[r] = t
  end
  return t
end

local function repaint(x, y, w, h)
  sheetop("copy", x, y, w, h, x + SX, y); sheetop("or", x + RX, y, w, h, x + SX, y)
  sheet(1); sheetop("copy", x + RX, y, w, h, x, y, 0)
  sheet(3); sheetop("copy", x, y, w, h, x, y, 0); sheetop("and", x & 1, y & 1, w, h, x, y, 2)
  sheet(1); sheetop("or", x, y, w, h, x, y, 3)
  sheet(0)
end

local function disc(cx, cy, r, op)
  local hw = halfwidths(r)
  local ya, yb, xmin, xmax = math.max(cy - r, 0), math.min(cy + r, LH - 1), LW, -1
  for y = ya, yb do
    local h = hw[iabs(y - cy)]
    local x0, x1 = math.max(cx - h, 0), math.min(cx + h, LW - 1)
    if x0 <= x1 then op(x0, y, x1 - x0 + 1); xmin = math.min(xmin, x0); xmax = math.max(xmax, x1) end
  end
  if xmax >= xmin then repaint(xmin, ya, xmax - xmin + 1, yb - ya + 1) end
end

local function op_carve(x, y, w) sheetop("andnot", 0, ONES, w, 1, x, y, 2) end
local function op_rock(x, y, w) sheetop("or", x, y, w, 1, x + RX, y); sheetop("andnot", 0, ONES, w, 1, x, y, 2) end
local function op_stone(x, y, w) sheetop("or", 0, ONES, w, 1, x + RX, y, 2); sheetop("andnot", 0, ONES, w, 1, x, y, 2) end
local function op_dirt(x, y, w)
  sheet(3); sheetop("copy", 0, ONES, w, 1, x, y, 2); sheetop("andnot", x + RX, y, w, 1, x, y, 0)
  sheet(0); sheetop("or", x, y, w, 1, x, y, 3)
end
function M.carve(cx, cy, r) disc(cx, cy, r, op_carve) end
function M.to_rock(cx, cy, r) disc(cx, cy, r, op_rock) end
function M.add_dirt(cx, cy, r) disc(cx, cy, r, op_dirt) end
function M.stone(cx, cy, r) disc(cx, cy, r, op_stone) end

-- Applies a 16 x 16 mask at (cx-7, cy-7). Removing effects remove dirt and keep rock. Adding effects put dirt only on air.
function M.effect(i, cx, cy)
  local x0, y0 = cx - 7, cy - 7
  local xa, ya, xb, yb = math.max(x0, 0), math.max(y0, 0), math.min(x0 + 15, LW - 1), math.min(y0 + 15, LH - 2)
  if xa > xb or ya > yb then return end
  local w, h, sx, sy = xb - xa + 1, yb - ya + 1, xa - x0, MASKS + 16 * i + ya - y0
  if FX[i + 1].add then
    sheet(3); sheetop("copy", sx, sy, w, h, xa, ya, 2); sheetop("andnot", xa + RX, ya, w, h, xa, ya, 0)
    sheet(0); sheetop("or", xa, ya, w, h, xa, ya, 3)
  else
    sheetop("andnot", sx, sy, w, h, xa, ya, 2)
  end
  repaint(xa, ya, w, h)
end

function M.air_rect(x0, y0, x1, y1)
  x0, x1 = clamp(x0, 0, LW - 1), clamp(x1, 0, LW - 1)
  y0, y1 = clamp(y0, 0, LH - 1), clamp(y1, 0, LH - 1)
  if x0 > x1 or y0 > y1 then return end
  for y = y0, y1 do op_carve(x0, y, x1 - x0 + 1); sheetop("andnot", 0, ONES, x1 - x0 + 1, 1, x0 + RX, y, 2) end
  repaint(x0, y0, x1 - x0 + 1, y1 - y0 + 1)
end

function M.count(x0, y0, x1, y1, f)
  local n = 0
  for y = y0, y1 do for x = x0, x1 do if f(x, y) then n = n + 1 end end end
  return n
end

local function clipped(x0, y0, x1, y1)
  x0, y0, x1, y1 = math.max(x0, 0), math.max(y0, 0), math.min(x1, LW), math.min(y1, LH)
  if x0 < x1 and y0 < y1 then return x0, y0, x1 - x0, y1 - y0 end
end
function M.any_solid(x0, y0, x1, y1)
  local x, y, w, h = clipped(x0, y0, x1, y1)
  return x ~= nil and scount(x + SX, y, w, h) > 0
end
function M.any_rock(x0, y0, x1, y1)
  local x, y, w, h = clipped(x0, y0, x1, y1)
  return x ~= nil and scount(x + RX, y, w, h) > 0
end

function M.stone_sprite(i, x, y)
  local xa, ya, xb, yb = math.max(x, 0), math.max(y, 0), math.min(x + 15, LW - 1), math.min(y + 15, LH - 1)
  if xa > xb or ya > yb then return end
  local w, h, sx, sy = xb - xa + 1, yb - ya + 1, 16 + xa - x, MASKS + 16 * STONE_SLOT[i] + ya - y
  sheetop("or", sx, sy, w, h, xa + RX, ya, 2)
  sheetop("andnot", sx, sy, w, h, xa, ya, 2)
  repaint(xa, ya, w, h)
end

function M.solid_points(nx, ny, pts)                   -- The linear index x + y * width wraps. An index outside the array is solid.
  local n = 0
  for j = 1, #pts do
    local p = pts[j]
    local i = nx + p[1] + (ny + p[2]) * LW
    if i < 0 or i >= LW * LH then n = n + 1
    else
      local y = i // LW
      if sget(i - y * LW + SX, y) ~= 0 then n = n + 1 end
    end
  end
  return n
end

function M.dirt_list(x0, y0, x1, y1, out)
  local n = 0
  for y = y0, y1 do
    if scount(x0, y, x1 - x0 + 1, 1) > 0 then
      for x = x0, x1 do
        if sget(x, y) ~= 0 then out[n + 1] = x; out[n + 2] = y; n = n + 2 end
      end
    end
  end
  return n
end

function M.rock_row(y, out)
  out:fill(0)
  if scount(RX, y, LW, 1) > 0 then
    for x = 0, LW - 1 do if sget(x + RX, y) ~= 0 then out[x] = 1 end end
  end
end

function M.draw(ox, oy)
  sheet(1)
  if ox >= 0 and oy >= 0 then sspr(0, oy, 512, VH, -ox, 0)
  else
    color(3); rectfill_wh(0, 0, VW, VH); color(7)
    local sx, sy = math.max(0, ox), math.max(0, oy)
    sspr(sx, sy, math.min(LW, ox + VW) - sx, math.min(LH, oy + VH) - sy, sx - ox, sy - oy)
  end
  sheet(0)
end
