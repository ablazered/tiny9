do
-- Explosions (sobjects) are from OpenLiero sobject.cpp.
local MAX_WO, MAX_NO, MAX_SO = 600, 600, 700
Ob.MAX = { wo = MAX_WO, no = MAX_NO, so = MAX_SO }
local function rn(n) return n > 0 and rndi(n) or 0 end  -- The engine's rnd(0) is not defined.

function Ob.slot(list, max, o)
  if #list >= max then list[max].dead = true; list[max] = o else list[#list + 1] = o end
  return o
end

function Ob.worm_hit(x, y, dist, w)
  if not w.vis then return false end
  local dx, dy = x - ftoi(w.x) + 7, y - ftoi(w.y) + 5
  local x0, x1, y0, y1 = math.max(dx - dist, 0), math.min(dx + dist + 1, 16), math.max(dy - dist, 0), math.min(dy + dist + 1, 16)
  if x0 >= x1 or y0 >= y1 then return false end
  local rows, m = TCD.G.HIT[w.dir * 21 + w.frame + 1], ((1 << (16 - x0)) - 1) - ((1 << (16 - x1)) - 1)
  for y = y0 + 1, y1 do if rows[y] & m ~= 0 then return true end end
  return false
end

function Ob.blood(x, y, vx, vy, n, owner)
  for _ = 1, n do Ob.particle(NO_BLOOD, rndi(128), td(vx, 3), td(vy, 3), x, y, owner) end
end

local function push(o, objblow, x, y, range)
  local ix, iy = ftoi(o.x), ftoi(o.y)
  if ix < x + range and ix > x - range and iy < y + range and iy > y - range then
    local dx, dy = ix - x, iy - y
    local px, py = range - iabs(dx), range - iabs(dy)
    if px > 0 then if dx > 0 then o.vx = o.vx + objblow * px elseif dx < 0 then o.vx = o.vx - objblow * px end end
    if py > 0 then if dy > 0 then o.vy = o.vy + objblow * py elseif dy < 0 then o.vy = o.vy - objblow * py end end
    return true
  end
end

local function hurt_worms(s, x, y, owner)
  for _, w in ipairs(Gm.worms) do
    local wx, wy = ftoi(w.x), ftoi(w.y)
    if wx < x + s.detectRange and wx > x - s.detectRange and wy < y + s.detectRange and wy > y - s.detectRange then
      local delta = wx - x
      local power = s.detectRange - iabs(delta)
      local sum = power
      if iabs(w.vx) < itof(2) then w.vx = w.vx + (delta > 0 and s.blowAway * power or -s.blowAway * power) end
      delta = wy - y
      power = s.detectRange - iabs(delta)
      sum = (sum + power) // 2
      if iabs(w.vy) < itof(2) then w.vy = w.vy + (delta > 0 and s.blowAway * power or -s.blowAway * power) end
      if w.hp > 0 then
        Wm.damage(w, td(s.damage * sum, s.detectRange), owner)
        Ob.blood(w.x, w.y, w.vx, w.vy, Opt.blood * sum // 100, w.id)
        if rndi(3) == 0 then Snd.hurt() end
      end
    end
  end
end

local DIRT = {}
local function debris(s, x, y, owner)
  local r = s.detectRange // 2
  local n = M.dirt_list(math.max(x - r, 0), math.max(y - r, 0), math.min(x + r, LW - 1), math.min(y + r, LH - 1), DIRT)
  for k = 1, n, 2 do
    if rndi(8) == 0 then Ob.particle(NO_DEBRIS, rndi(128), 0, 0, itof(DIRT[k]), itof(DIRT[k + 1]), owner) end
  end
end

function Ob.explode(s, x, y, owner)                    -- s is a sobject type. x and y are in pixels.
  if s.startSound >= 0 then Snd.play(TCD.SNDNAMES[s.startSound + 1 + rn(s.numSounds)]) end
  if s.shake > Gm.shake and Cam.sees(x, y) then Gm.shake = s.shake end
  Ob.slot(Gm.so, MAX_SO, { s = s, x = x, y = y, ad = s.animDelay, f = 0 })
  if s.damage > 0 then
    hurt_worms(s, x, y, owner)
    local ob, range = s.blowAway // 3, s.detectRange
    for _, o in ipairs(Ob.rwl) do
      if not o.dead and push(o, ob, x, y, range) and o.d.chainExplosion then Ob.blow_up(o, owner) end
    end
    for _, o in ipairs(Ob.rnl) do
      if not o.dead then push(o, ob, x, y, range) end
    end
    debris(s, x, y, owner)
  end
  if s.dirtEffect >= 0 then M.effect(s.dirtEffect, x, y) end
  for i = #Bn.list, 1, -1 do
    local b = Bn.list[i]
    local bx, by = ftoi(b.x), ftoi(b.y)
    if bx > x - s.detectRange and bx < x + s.detectRange and by > y - s.detectRange and by < y + s.detectRange then
      table.remove(Bn.list, i)
      Ob.explode(SO.large_explosion, bx, by, owner)
    end
  end
end

function Ob.so_process(s)
  s.ad = s.ad - 1
  if s.ad <= 0 then
    s.ad = s.s.animDelay
    s.f = s.f + 1
    if s.f > s.s.numFrames then s.dead = true end
  end
end
end
