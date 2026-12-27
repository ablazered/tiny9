-- Map as two bit planes of 32-bit words per row: D dirt, R rock (indestructible). Bit 31-(x&31) of word (x>>5)+1 is pixel x.
local M = { D = {}, R = {}, RS = {}, dirty = {}, hw = {} }
local D, R, RS, DIRTY = M.D, M.R, M.RS, M.dirty
local PACK = ">" .. string.rep("i4", NW)
local spack, sunpack, RT = string.pack, table.unpack, {}

function M.clear()
  local edge = (1 << (32 - (LW & 31))) - 1
  for y = 0, LH - 1 do
    local d, r = {}, {}
    for k = 1, NW do d[k] = -1; r[k] = 0 end
    d[NW] = ~edge
    D[y], R[y], DIRTY[y] = d, r, true
  end
end

function M.solid(x, y)
  if x < 0 or x >= LW or y < 0 or y >= LH then return true end
  local k = (x >>> 5) + 1
  return ((D[y][k] | R[y][k]) & (1 << (31 - (x & 31)))) ~= 0
end
function M.rock(x, y)
  if x < 0 or x >= LW or y < 0 or y >= LH then return true end
  return (R[y][(x >>> 5) + 1] & (1 << (31 - (x & 31)))) ~= 0
end
function M.dirt(x, y)
  if x < 0 or x >= LW or y < 0 or y >= LH then return false end
  return (D[y][(x >>> 5) + 1] & (1 << (31 - (x & 31)))) ~= 0
end

local function mask(lo, hi) return (-1 >>> lo) & ~(-1 >>> (hi + 1)) end

local function halfwidths(r)
  local t = M.hw[r]
  if not t then
    t = {}
    for dy = 0, r do t[dy] = math.floor(math.sqrt(r * r - dy * dy) + 0.5) end
    M.hw[r] = t
  end
  return t
end

local function disc(cx, cy, r, op)
  local hw = halfwidths(r)
  for y = math.max(cy - r, 0), math.min(cy + r, LH - 1) do
    local h = hw[iabs(y - cy)]
    local x0, x1 = math.max(cx - h, 0), math.min(cx + h, LW - 1)
    if x0 <= x1 then
      local k0, k1 = x0 >>> 5, x1 >>> 5
      for k = k0, k1 do
        op(y, k + 1, mask(k == k0 and (x0 & 31) or 0, k == k1 and (x1 & 31) or 31))
      end
      DIRTY[y] = true
    end
  end
end

local function op_carve(y, k, m) D[y][k] = D[y][k] & ~m end
local function op_rock(y, k, m) local d = D[y][k] & m; R[y][k] = R[y][k] | d; D[y][k] = D[y][k] & ~m end
local function op_air(y, k, m) D[y][k] = D[y][k] & ~m; R[y][k] = R[y][k] & ~m end
local function op_dirt(y, k, m) D[y][k] = D[y][k] | (m & ~R[y][k]) end
function M.carve(cx, cy, r) disc(cx, cy, r, op_carve) end
function M.to_rock(cx, cy, r) disc(cx, cy, r, op_rock) end
function M.add_dirt(cx, cy, r) disc(cx, cy, r, op_dirt) end

local function op_stone(y, k, m) R[y][k] = R[y][k] | m; D[y][k] = D[y][k] & ~m end
function M.stone(cx, cy, r) disc(cx, cy, r, op_stone) end   -- Rock over dirt and air alike follows OpenLiero blitStone.

-- The dirt effect follows OpenLiero drawDirtEffect.
function M.effect(i, cx, cy)
  local f = TCD.FXRAW[i + 1]
  local x0 = cx - 7
  local k0, sh = x0 // 32, x0 % 32
  for r = 0, 15 do
    local y, bits = cy - 7 + r, f.rows[r + 1]
    if bits ~= 0 and y >= 0 and y < LH - 1 then
      local m = bits << 16
      local lo, hi = m >>> sh, sh > 0 and m << (32 - sh) or 0
      local d, rk = D[y], R[y]
      for j = 0, 1 do
        local k, mm = k0 + j, j == 0 and lo or hi
        if mm ~= 0 and k >= 0 and k < NW then
          if f.add then d[k + 1] = d[k + 1] | (mm & ~rk[k + 1])
          else d[k + 1] = d[k + 1] & ~mm end
        end
      end
      DIRTY[y] = true
    end
  end
end

function M.air_rect(x0, y0, x1, y1)
  x0, x1 = clamp(x0, 0, LW - 1), clamp(x1, 0, LW - 1)
  for y = clamp(y0, 0, LH - 1), clamp(y1, 0, LH - 1) do
    local k0, k1 = x0 >>> 5, x1 >>> 5
    for k = k0, k1 do op_air(y, k + 1, mask(k == k0 and (x0 & 31) or 0, k == k1 and (x1 & 31) or 31)) end
    DIRTY[y] = true
  end
end

function M.row(y)
  local d, r = D[y], R[y]
  local dm = (y & 1) == 0 and 0xAAAAAAAA or 0x55555555
  for k = 1, NW do RT[k] = r[k] | (d[k] & dm) end
  return spack(PACK, sunpack(RT, 1, NW))
end

function M.strip(y0, y1)
  for y = y0, y1 do
    if DIRTY[y] then RS[y + 1] = M.row(y); DIRTY[y] = nil end
  end
  return table.concat(RS, "", y0 + 1, y1 + 1)
end

function M.solid_points(nx, ny, pts)                   -- The index is x + y * width, so an x outside the row reads a neighboring row. An index outside the array is solid.
  local n = 0
  for j = 1, #pts do
    local p = pts[j]
    local i = nx + p[1] + (ny + p[2]) * LW
    if i < 0 or i >= LW * LH then n = n + 1
    else
      local y = i // LW
      local x = i - y * LW
      local k = (x >>> 5) + 1
      if ((D[y][k] | R[y][k]) >>> (31 - (x & 31))) & 1 ~= 0 then n = n + 1 end
    end
  end
  return n
end

function M.dirt_list(x0, y0, x1, y1, out)
  local n = 0
  for y = y0, y1 do
    local drow = D[y]
    for x = x0, x1 do
      if (drow[(x >>> 5) + 1] >>> (31 - (x & 31))) & 1 ~= 0 then out[n + 1] = x; out[n + 2] = y; n = n + 2 end
    end
  end
  return n
end

function M.rock_row(y, out)
  local r = R[y]
  for x = 0, LW - 1 do out[x] = (r[(x >>> 5) + 1] >>> (31 - (x & 31))) & 1 end
end

function M.draw(ox, oy)
  if oy >= 0 and ox >= 0 then blit(M.strip(oy, oy + VH - 1), NW * 32, VH, -ox, 0, 0) return end
  color(3); rectfill_wh(0, 0, VW, VH); color(7)
  local sy = math.max(0, oy)
  local h = math.min(LH, oy + VH) - sy
  color(0); rectfill_wh(math.max(0, -ox), sy - oy, math.min(LW, ox + VW) - math.max(0, ox), h); color(7)
  blit(M.strip(sy, sy + h - 1), NW * 32, h, -ox, sy - oy, 0)
end

function M.count(x0, y0, x1, y1, f)
  local n = 0
  for y = y0, y1 do for x = x0, x1 do if f(x, y) then n = n + 1 end end end
  return n
end

local function any_bits(p, x0, y0, x1, y1)
  x0, y0, x1, y1 = math.max(x0, 0), math.max(y0, 0), math.min(x1, LW), math.min(y1, LH)
  if x0 >= x1 then return false end
  local k0, k1 = x0 >>> 5, (x1 - 1) >>> 5
  for y = y0, y1 - 1 do
    for k = k0, k1 do
      local m = mask(k == k0 and (x0 & 31) or 0, k == k1 and ((x1 - 1) & 31) or 31)
      if (p == 1 and (D[y][k + 1] | R[y][k + 1]) or R[y][k + 1]) & m ~= 0 then return true end
    end
  end
  return false
end
function M.any_solid(x0, y0, x1, y1) return any_bits(1, x0, y0, x1, y1) end
function M.any_rock(x0, y0, x1, y1) return any_bits(2, x0, y0, x1, y1) end

function M.stone_sprite(i, x, y)
  local rows = TCD.G.STONE[i]
  for r = 0, 15 do
    local yy, bits = y + r, rows[r + 1]
    if bits ~= 0 and yy >= 0 and yy < LH then
      local m = bits << 16
      local sh = x % 32
      local k0 = x // 32
      for j = 0, 1 do
        local mm = j == 0 and m >>> sh or (sh > 0 and (m << (32 - sh)) & 0xFFFFFFFF or 0)
        local k = k0 + j
        if mm ~= 0 and k >= 0 and k < NW then
          D[yy][k + 1] = D[yy][k + 1] & ~mm
          R[yy][k + 1] = R[yy][k + 1] | mm
        end
      end
      DIRTY[yy] = true
    end
  end
end
