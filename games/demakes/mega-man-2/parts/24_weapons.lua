-- The player weapons are a port of bank0F of Mega Man 2 (disassembly src/bank0F_fixed.asm).
-- API:
local W = {}
E.wpn = W

local PT_TYPE = {0x23,0x30,0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x38,0x39,0x3A,0x2F,0x3E,0x3F,0x74,0x79,0x7C}
local PT_FLAGS = {0x81,0x83,0x83,0x82,0x87,0x83,0x83,0x81,0x82,0x82,0x82,0x86,0x81,0x82,0x80,0x80,0x80,0x80}
local PT_XOFF = {0x10,0x00,0x10,0x00,0x10,0x10,0x10,0x00,0x00,0x20,0x20,0x00,0x00,0x00,0x00,0x00,0x00,0x00}
local PT_XVS = {0x00,0x00,0x00,0x00,0x00,0x71,0x00,0x00,0x0F,0x00,0x00,0x27,0x00,0x00,0x00,0x00,0x00,0x00}
local PT_XV = {0x04,0x00,0x00,0x00,0x01,0x04,0x04,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00}
local PT_YVS = {0x00,0x00,0x40,0x00,0x00,0xAA,0x00,0x00,0x00,0x41,0x00,0x76,0x00,0x00,0x00,0xC0,0x00,0x00}
local PT_YV = {0x00,0x00,0x00,0x00,0x02,0x02,0x00,0x00,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0xFE,0x00,0x00}
local PT_DMG = {0x01,0x01,0x02,0x04,0x02,0x01,0x02,0x02,0x00,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x00,0x00}
local RANGE_OFF = {0x00,0x20,0x40,0x60,0x80}
local MB_YVS = {0x00,0x00,0x00,0x00,0x00,0xD4,0x2C,0x00,0x00,0xD4,0x2C,0x00,0x00,0x00,0x00,0x00}
local MB_YV = {0x00,0x04,0xFC,0x00,0x00,0x02,0xFD,0x00,0x00,0x02,0xFD,0x00,0x00,0x00,0x00,0x00}
local MB_XVS = {0x00,0x00,0x00,0x00,0x00,0xD4,0xD4,0x00,0x00,0xD4,0xD4,0x00,0x00,0x00,0x00,0x00}
local MB_XV = {0x04,0x00,0x00,0x00,0x04,0x02,0x02,0x00,0x04,0x02,0x02,0x00,0x00,0x00,0x00,0x00}
local SC_Y = {0xF8,0xF0,0x08,0x00,0xF8,0xF8,0x08,0x00,0xF0,0x00,0x10,0x10,0xF0,0xF8,0x08,0x08}
local SC_XLO = {0xF8,0x08,0x00,0x10,0xF8,0x10,0xF0,0x08,0x00,0x00,0xF8,0x10,0xF0,0x10,0xF0,0x08}
local SC_XHI = {0xFF,0x00,0x00,0x00,0xFF,0x00,0xFF,0x00,0x00,0x00,0xFF,0x00,0xFF,0x00,0xFF,0x00}
local CRASH_SOLID = {[0] = 0,1,0,0,0,1,1,1,1}
local WALL_SOLID = {[0] = 0,1,0,1,0,1,1,1,1}    -- spikes count as solid
local AT_COST = {[0] = 7,1,6,10}
local AT_SND = {[0] = 0x35,0x35,0x36,0x37}
local AIR_XVS = {0x19,0x99,0x33}
local AIR_XV = {0x01,0x01,0x02}
local BANK = "12101010101111022234111111111101011810000111102011111110101111516700111011011111111111011111111111101111111110000111100000000000"
local G2O = {[0] = 0, 7, 2, 4, 5, 8, 6, 1, 3, 9, 10, 11}
local O2G = {[0] = 0, 7, 2, 8, 3, 4, 6, 1, 5, 9, 10, 11}
local IDX_WPN = {[0] = 0, 7, 2, 8, 3, 4, 5, 1, 6, 9, 10, 11, 5}   -- Projectile table index to game weapon id. Index 12 is the Crash Bomber fragment.
local HNAME = {[0] = "buster", "metal", "air", "bubble", "quick", "crash", nil, "atomic", "leaf"}

W.energy = {}
for i = 1, 12 do W.energy[i] = 28 end
W.fire_dir = 0
W.c1, W.c2 = 0, 0

local ctx
local ED = {}
local link0 = E.link
function E.link(c)
  ctx = c
  link0(c)
  for _, n in ipairs({"buster", "metal", "air", "bubble", "quick", "crash", "atomic", "leaf"}) do ED[n] = data("edmg_" .. n) end
end

local S = {}
local WT = {}        -- WT keeps the value of a freed slot because the Crash Bomber fragments read it.
local held = false
local fc = 0
local tile0 = E.tile

local function amm(o) return W.energy[O2G[o] + 1] end
local function set_amm(o, v) W.energy[O2G[o] + 1] = max(0, v) end
local function vel(w, s) return (w >= 128 and w - 256 or w) + s / 256 end
local function s8(v) return v >= 128 and v - 256 or v end
local function locked() return E.boss_lock and E.boss_lock() end
local function bdown() return not locked() and btn(BTN_B) end
local function dpad()
  if locked() then return 0 end
  return (btn(BTN_UP) and 0x10 or 0) | (btn(BTN_DOWN) and 0x20 or 0) | (btn(BTN_LEFT) and 0x40 or 0) | (btn(BTN_RIGHT) and 0x80 or 0)
end
local function wtile(x, y) return E.cached_tile(x, y) or tile0(x, y) end

local function kill(b)
  local l = ctx.bullets()
  for k = #l, 1, -1 do if l[k] == b then table.remove(l, k) break end end
  if b.slot and S[b.slot] == b then S[b.slot] = nil end
  if b.cnt then E.time_stopped = false end
  b.dead = true
end
local function kill_slot(n) if S[n] then kill(S[n]) end end

local function sync(b)
  b.x, b.y = b.ex - 4, b.ey - 3
  b.dir = b.flags & 0x40 ~= 0 and 1 or -1
  if not b.defl then b.vx, b.vy = b.dir * b.xv, -b.yv end
  b.hbo = RANGE_OFF[min(WT[b.slot] or 0, 4) + 1]
  b.charge = b.state
end

local function spawn(slot, idx)
  kill_slot(slot)
  local p = ctx.p
  local right = p.dir > 0
  local off = PT_XOFF[idx + 1]
  local b = {wpn = IDX_WPN[idx] or 0, type = PT_TYPE[idx + 1], flags = (right and 0x40 or 0) | PT_FLAGS[idx + 1],
             ex = p.x + 8 + (right and off or -off), ey = p.y + 9,
             xv = vel(PT_XV[idx + 1], PT_XVS[idx + 1]), yv = vel(PT_YV[idx + 1], PT_YVS[idx + 1]),
             state = 0, hp = 0, anim = 0, frame = 0, slot = slot, life = 999, vx = 0, vy = 0}
  b.is_enemy = b.flags & 1 == 0
  if idx >= 9 and idx <= 11 then b.pl = {x = b.ex, y = b.ey, ox = b.ex, oy = b.ey, plat_y = 0, plat_height = 0} end
  WT[slot] = PT_DMG[idx + 1]
  add(ctx.bullets(), b)
  S[slot] = b
  sync(b)
  return b
end

local PX = {}
local function load(b) PX.x, PX.y, PX.xv, PX.yv, PX.flags = b.ex, b.ey, b.xv, b.yv, b.flags end
local function store(b) b.ex, b.ey, b.xv, b.yv, b.flags = PX.x, PX.y, PX.xv, PX.yv, PX.flags end
local function physics(b)
  load(b)
  local gone = E.physics(PX)
  store(b)
  if gone then kill(b) end
  return gone
end
local function horiz(b, t1, t2)
  load(b)
  local px, py = flr(PX.x), flr(PX.y)
  local probe = PX.flags & 0x40 ~= 0 and px + 1 + t1 or px - t1 - 1
  local h = WALL_SOLID[wtile(probe, py)] or 0
  E.tile = wtile
  local v = E.check_horiz_tile_collision(PX, t1, t2)
  E.tile = tile0
  store(b)
  return h, v
end
local function check_wall(b, t1, t2, t3)
  local px, py = flr(b.ex), flr(b.ey)
  local h = WALL_SOLID[wtile(b.flags & 0x40 ~= 0 and px + t1 or px - t1, py - 8)] or 0
  local v = WALL_SOLID[wtile(px, b.yv < 0 and py + t3 or py - t2)] or 0
  return v, h
end
local function offscreen(b)
  local rx = b.ex - E.win
  if rx < 0 or rx >= 256 then kill(b) return true end
  return false
end

local function set_timer(dir) ctx.p.shoot_timer = 15 W.fire_dir = dir end

local function free_slot(from, to)
  for n = from, to, -1 do if not S[n] then return n end end
end
local fire_buster = function(newp)
  if not newp then return false end
  local x = free_slot(4, 2)
  if not x then return false end
  E.snd(0x24) spawn(x, 0) set_timer(1)
  return true
end
local fire_atomic = function(newp)
  if not newp then return false end
  local b = spawn(2, 1)
  b.flags = 0x82
  b.is_enemy = true
  return false
end
local fire_air = function(newp)
  if not newp or S[2] or S[3] or S[4] then return false end
  for n = 4, 2, -1 do spawn(n, 2) end
  E.snd(0x3F)
  set_amm(2, amm(2) - 2)
  set_timer(1)
  return true
end
local fire_leaf = function(newp)
  if not newp or S[2] or amm(3) < 3 then return false end
  for n = 5, 2, -1 do spawn(n, 3) end
  return false
end
local fire_bubble = function(newp)
  if not newp then return false end
  local x = free_slot(3, 2)
  if not x then return false end
  spawn(x, 4) E.snd(0x24)
  W.c2 = W.c2 + 1
  if W.c2 == 2 then W.c2 = 0 set_amm(4, amm(4) - 1) end
  set_timer(1)
  return true
end
local fire_quick = function(newp)
  if not newp then
    if W.c1 ~= 0x0B then W.c1 = W.c1 + 1 return false end
  end
  local x = free_slot(5, 2)
  if not x then return false end
  spawn(x, 5) E.snd(0x24)
  W.c2 = W.c2 + 1
  if W.c2 == 8 then W.c2 = 0 set_amm(5, amm(5) - 1) end
  W.c1 = 0
  set_timer(1)
  return true
end
local fire_crash = function(newp)
  if not newp or S[2] or amm(8) < 4 then return false end
  set_amm(8, amm(8) - 4)
  spawn(2, 6) E.snd(0x24) set_timer(1)
  return true
end
local fire_time = function(newp)
  if not newp or S[2] then return false end
  local b = spawn(2, 8)
  b.cnt = 0x0F
  if E.boss then E.boss.spawn_timer = 1 end
  E.snd(0x21)
  set_timer(3)
  return true
end
local fire_metal = function(newp)
  if not newp then return false end
  local x = free_slot(4, 2)
  if not x then return false end
  local b = spawn(x, 7)
  E.snd(0x23)
  W.c2 = W.c2 + 1
  if W.c2 == 4 then W.c2 = 0 set_amm(7, amm(7) - 1) end
  local i = (dpad() >> 4) + 1
  b.yv, b.xv = vel(MB_YV[i], MB_YVS[i]), vel(MB_XV[i], MB_XVS[i])
  sync(b)
  set_timer(3)
  return true
end
local fire_item1 = function(newp)
  if not newp then return false end
  local x = free_slot(4, 2)
  if not x then return false end
  spawn(x, 9)
  set_amm(9, amm(9) - 2)
  set_timer(3)
  return true
end
local fire_item2 = function(newp)
  if not newp or S[2] then return false end
  local b = spawn(2, 10)
  b.state, b.hp = 0x3E, 0x13
  set_timer(3)
  return true
end
local fire_item3 = function(newp)
  if not newp or S[2] then return false end
  local b = spawn(2, 11)
  b.hp = 0x1F
  set_timer(3)
  return true
end

local DISPATCH = {[0] = fire_buster, fire_atomic, fire_air, fire_leaf, fire_bubble, fire_quick, fire_time, fire_metal, fire_crash, fire_item1, fire_item2, fire_item3}
function W.fire()
  local p = ctx.p
  local o = G2O[p.weapon] or 0
  local newp = not held
  held = true
  if o ~= 0 and amm(o) == 0 then return false end
  return DISPATCH[o](newp) and true or false
end
function W.release() held = false W.c1 = 0 end
function W.menu_closed() W.c2 = 0 end

local AI = {}

AI[0x30] = function(b)
  if b.state == 0 then
    b.anim, b.frame = 0, 0
    if W.c2 ~= 0xFF then W.c2 = W.c2 + 1 end
    local c = W.c2
    local t0 = c < 0x7D and 2 or (c < 0xBB and 4 or 6)
    local lvl = t0 >> 1
    if fc & 7 == 0 then E.snd(AT_SND[lvl]) end
    local p = ctx.p
    b.ex, b.ey = p.x + 8, p.y + 9
    if AT_COST[lvl] > amm(1) then W.c2 = 0 kill(b) return end
    if bdown() then return end
    W.c2 = 0
    kill(b)
    local x = free_slot(4, 3)
    if not x then return end
    local s = spawn(x, 1)
    s.state, WT[x], s.anim = lvl, lvl, ({[1] = 1, [2] = 4, [3] = 7})[lvl]
    s.xv = 4
    set_amm(1, amm(1) - AT_COST[lvl])
    E.snd(0x38)
    sync(s)
    set_timer(1)
    return
  end
  local st = b.state
  if st < 2 then if b.anim == 3 then b.anim = 1 end
  elseif st == 2 then if b.anim == 6 then b.anim = 4 end
  elseif b.anim == 9 then b.anim = 7 end
  physics(b)
end
AI[0x2F] = AI[0x30]

AI[0x31] = function(b)
  local i = b.slot - 1
  b.xv = vel(AIR_XV[i], AIR_XVS[i])
  b.yv = b.yv + 0x10 / 256
  physics(b)
end

local function leaf_launch(b)
  if b.anim >= 5 then b.anim = 1 end
  if b.state ~= 1 then physics(b) return end
  if fc & 7 == 0 then E.snd(0x31) end
  local p = ctx.p
  b.ex, b.ey = p.x + 8, p.y + 9
  local d = dpad()
  if d == 0 then return end
  if d & 0xC0 ~= 0 then
    b.flags = (((d & 0xC0) >> 1) & 0x40) | 0x83
    b.xv = 4
  else
    b.yv = d & 0x10 ~= 0 and 4 or -4
  end
  set_amm(3, amm(3) - 3)
  b.state = 2
end
AI[0x32] = function(b)
  if b.state ~= 0 then leaf_launch(b) return end
  b.frame = 0
  local r, i, p = b.hp, b.slot - 2, ctx.p
  b.ex = p.x + 8 + (i & 1 == 0 and -r or r)
  b.ey = p.y + 9 + (i & 2 == 0 and -r or r)
  if r == 0x0C then
    kill_slot(3) kill_slot(4) kill_slot(5)
    local s = S[2]
    if s then s.flags, s.state, s.anim = 0x83, 1, 1 s.is_enemy = false end
    return
  end
  b.hp = r + 2
end

local function bubble_launch(b) b.yv = vel(0xFF, 0xC0) b.xv = 2 end
AI[0x33] = function(b)
  local hz, vt = horiz(b, 7, 7)
  local st = b.state
  if st == 0 then
    if vt ~= 0 then b.state = 1 b.flags = b.flags & 0xFB bubble_launch(b) end
  elseif st == 1 then
    if hz ~= 0 then kill(b) return end
    if vt == 0 then b.xv = 0 b.yv = -2 b.state = 2 end
  elseif vt ~= 0 then
    b.state = st - 1 bubble_launch(b)
  end
  physics(b)
end

AI[0x34] = function(b)
  local st = b.state
  if st < 0x12 then b.yv = b.yv - 0x4B / 256
  else
    if st == 0x12 then b.flags = b.flags ~ 0x40 end
    if st == 0x23 then kill(b) return end
    b.yv = b.yv + 0x4B / 256
  end
  b.state = st + 1
  physics(b)
end

AI[0x35] = function(b)
  local st = b.state
  if st == 0 then
    b.anim, b.frame = 0, 0
    local x = flr(b.ex) + (b.flags & 0x40 ~= 0 and 6 or -6)
    local y = flr(b.ey) - 8
    if CRASH_SOLID[wtile(x, y)] ~= 0 or CRASH_SOLID[wtile(x, y + 16)] ~= 0 then
      E.snd(0x2E)
      b.flags = b.flags & 0xFE
      b.anim, b.state, b.hp = b.anim + 1, 1, 0x7E
      offscreen(b)
    else
      physics(b)
    end
  elseif st == 1 then
    if b.anim == 4 then b.anim = 2 end
    b.hp = b.hp - 1
    if b.hp == 0 then b.anim, b.frame, b.hp, b.state = 5, 0, 0x38, 2 end
    offscreen(b)
  else
    b.frame = 0
    if b.hp & 7 == 0 then
      E.snd(0x2B)
      local g, k = (b.hp >> 1) & 0x0C, 6
      while k ~= 2 do
        kill_slot(k)
        local dx = SC_XHI[g + 1] << 8 | SC_XLO[g + 1]
        if dx >= 0x8000 then dx = dx - 0x10000 end
        local f = {wpn = 5, type = 0x2F, flags = 0x81, ex = b.ex + dx, ey = b.ey + s8(SC_Y[g + 1]), xv = 0, yv = 0, state = 0, hp = 0, anim = 0, frame = 0, slot = k, life = 999, vx = 0, vy = 0, is_enemy = false}
        add(ctx.bullets(), f) S[k] = f sync(f)
        g, k = g + 1, k - 1
      end
    end
    b.hp = b.hp - 1
    if b.hp < 0 then kill(b) return end
    offscreen(b)
  end
end

AI[0x37] = function(b)
  b.cnt = b.cnt - 1
  if b.cnt == 0 then
    b.cnt = 0x0F
    set_amm(6, amm(6) - 1)
    if amm(6) == 0 then
      kill(b)
      E.time_stopped = false
      E.scroll_lock_hi = 1
      return
    end
  end
  E.time_stopped = true
  E.scroll_lock_hi, E.scroll_lock_lo = 0, 0
  local _, _, y0 = World.band()
  b.ey, b.ex = y0 + 0x80, E.win + 0x80
end
AI[0x36] = AI[0x37]

local function plat_gone(b) b.plat_h = 0 end
local function item1_end(b)
  b.state, b.anim, b.frame, b.plat_h = 2, 8, 0, 0
  if physics(b) then plat_gone(b) end
end
AI[0x38] = function(b)
  local st = b.state
  if st == 0 then
    b.hp = b.hp + 1
    if b.hp == 0xBB then b.hp, b.state = 0x3E, 1
    elseif b.anim == 2 then b.anim = 0 end
  elseif st == 1 then
    if b.anim == 7 then b.anim = 3 end
    b.hp = b.hp - 1
    if b.hp == 0 then return item1_end(b) end
  else
    if physics(b) then plat_gone(b) end
    return
  end
  b.plat_y, b.plat_h = b.ey - 4, 0x14
  local vt = check_wall(b, 0x0B, 0x1D, 4)
  if vt ~= 0 then b.yv = flr(b.yv) return item1_end(b) end
  if physics(b) then plat_gone(b) end
end

local function item2_off(b)
  b.anim, b.plat_h, b.xv, b.frame, b.flags = 5, 0, 0, 0, 0x80
  if physics(b) then plat_gone(b) end
end
AI[0x39] = function(b)
  local st = b.state
  local run = true
  if st ~= 0 then
    b.state = st - 1
    run = b.state == 0
  end
  if run then
    b.hp = b.hp - 1
    if b.hp == 0 then
      b.hp = 0x13
      set_amm(10, amm(10) - 1)
      if amm(10) == 0 then return item2_off(b) end
    end
    if flr(b.xv) ~= 2 then
      b.xv = b.xv + 8 / 256
      if flr(b.xv) == 2 then b.xv = 2 end
    end
  end
  local hz = horiz(b, 0x0F, 8)
  if hz ~= 0 then return item2_off(b) end
  local x, y = flr(b.ex), flr(b.ey) - 0x20
  if CRASH_SOLID[wtile(x - 0x10, y)] ~= 0 or CRASH_SOLID[wtile(x + 0x10, y)] ~= 0 then return item2_off(b) end
  b.plat_y, b.plat_h = b.ey - 4, 0x18
  if b.anim == 4 then b.anim = 0 end
  if physics(b) then plat_gone(b) end
end

local function item3_finish(b)
  b.anim, b.yv, b.frame, b.plat_h, b.flags = 0x0A, 0, 0, 0, 0x80
end
local function item3_dec(b)
  b.hp = b.hp - 1
  if b.hp == 0 then
    b.hp = 0x1F
    set_amm(11, amm(11) - 1)
    if amm(11) == 0 then return item3_finish(b) end
  end
  if physics(b) then plat_gone(b) end
end
local function item3_step(b)
  WT[b.slot] = 0
  if b.anim == 4 then b.anim = 0 end
  return item3_dec(b)
end
AI[0x3A] = function(b)
  local st = b.state
  if st == 0 then
    local t4 = b.yv
    local hz, vt = horiz(b, 0x0A, 8)
    if hz ~= 0 then
      b.yv, b.xv, b.flags, b.state = vel(0, 0x62), 0, b.flags & 0xFB, 1
    elseif t4 < 0 and vt ~= 0 then
      b.yv = vel(3, 0x76)
    end
    return item3_step(b)
  end
  b.plat_y, b.plat_h = b.ey - 8, 0x14
  local vt, hz = check_wall(b, 0x0C, 0x21, 8)
  if st & 0x0F >= 2 then
    if st & 0x80 ~= 0 then
      b.state = st & 0x0F
      b.yv = vel(0, 0x62)
    else
      if b.yv < 0 and vt ~= 0 then return item3_finish(b) end
      b.yv = vel(0xFF, 0x9E)
    end
  elseif st & 0x80 ~= 0 then
    b.state = st + 1
  end
  if vt ~= 0 then return item3_finish(b) end
  if hz ~= 0 then return item3_step(b) end
  b.yv = 0
  if b.anim == 9 then b.anim = 5 end
  WT[b.slot] = (WT[b.slot] or 0) + 1
  if WT[b.slot] >= 0x3E then return item3_finish(b) end
  return item3_dec(b)
end

AI[0x3B] = function(b)
  b.frame = 0
  local st = b.state
  if st == 0 then
    if b.hp == 0 then
      b.flags = b.flags ~ 0x40
      b.anim = b.anim + 1
      if b.flags & 0x40 ~= 0 then b.anim = b.anim + 1 end
      b.yv, b.xv, b.hp, b.state = -2, 1, 0x10, 1
    end
  else
    b.xv = b.xv + 0x40 / 256
    if b.hp == 0 then b.anim, b.xv, b.yv, b.hp, b.state = 0, 0, 0, 2, st - 1 end
  end
  b.hp = b.hp - 1
  physics(b)
end
AI[0x3C] = function(b) offscreen(b) end
AI[0x3D] = AI[0x3C]

local function deflected_step(b)
  if b.deflect and b.type ~= b.deflect then b.type, b.anim, b.frame = b.deflect, 0, 0 end
  if b.deflect == 0x3B then return AI[0x3B](b) end
  if b.deflect == 0x3D then return offscreen(b) end
  b.ex, b.ey = b.ex + b.vx, b.ey + b.vy
  if b.deflect == 0x3C then b.vy = b.vy + 0x41 / 256 end
  local _, _, y0, y1 = World.band()
  if b.ey < y0 or b.ey >= y1 or offscreen(b) then kill(b) end
end

local function legacy(b, l, k)
  b.x, b.y = b.x + b.vx, b.y + b.vy
  b.life = b.life - 1
  local t = wtile(b.x + 2, b.y + 1)
  if t == 1 or t == 5 or t == 6 or t == 7 or t == 8 or b.life <= 0 then
    emit("sparks", b.x, b.y, 3)
    table.remove(l, k)
  end
end

local function step(b)
  local pl = b.pl
  if pl then pl.ox, pl.oy = b.ex, b.ey end
  if b.is_enemy and not b.defl and b.flags & 1 ~= 0 then b.defl = true end
  if b.defl then
    deflected_step(b)
  elseif b.flags & 2 ~= 0 then
    local ai = AI[b.type]
    if ai then ai(b) end
  else
    physics(b)
  end
  if b.dead then return end
  if pl then pl.x, pl.y, pl.plat_y, pl.plat_height = b.ex, b.ey, b.plat_y, b.plat_h end
  b.is_enemy = b.defl or b.flags & 1 == 0 or (b.wpn < 9 and ctx.p.weapon >= 9)
  sync(b)
end

function W.update()
  local l = ctx.bullets()
  if World.busy() then
    for k = #l, 1, -1 do
      local b = l[k]
      if b.type == 0x30 and b.state == 0 then b.ex, b.ey = ctx.p.x + 8, ctx.p.y + 9
      elseif b.ex and not b.cnt then kill(b) end
    end
    return
  end
  fc = fc + 1
  E.sync_win()
  for k = #l, 1, -1 do if l[k] and not l[k].ex then legacy(l[k], l, k) end end
  for n = 14, 2, -1 do
    local b = S[n]
    if b then step(b) end
  end
  for n = 14, 2, -1 do
    local b = S[n]
    if b and not E.sprite_step(b, "S", b.type) then kill(b) end
  end
end

function W.draw(cam_x)
  for _, b in ipairs(ctx.bullets()) do
    if b.ex then
      E.sprite_draw("S", b.type, b.sa or b.anim, flr(b.ex), flr(b.ey), b.flags & 0x40 ~= 0, cam_x)
    else
      E.sprite_draw("S", 0x23, 0, flr(b.x + 4), flr(b.y + 3), b.vx > 0, cam_x)
    end
  end
end

function W.reset()
  if not ctx then return end
  local l = ctx.bullets()
  for k = #l, 1, -1 do l[k] = nil end
  S, WT = {}, {}
  W.c1, W.c2, W.fire_dir, held = 0, 0, 0, false
  E.time_stopped = false
end

function W.splash()
  E.snd(0x3B)
  if S[14] then return end
  local b = spawn(14, 14)
  b.ey = flr((b.ey - 4) / 16) * 16
  sync(b)
end

local function copy1(t) local c = {} for k, v in pairs(t) do c[k] = v end return c end
function W.snapshot()
  local l, sn = ctx.bullets(), {list = {}, slot = {}, wt = copy1(WT), en = copy1(W.energy), c1 = W.c1, c2 = W.c2, fd = W.fire_dir, held = held, fc = fc, ts = E.time_stopped}
  for k, b in ipairs(l) do
    local c = copy1(b)
    if b.pl then c.pl = copy1(b.pl) end
    sn.list[k] = c
    if b.slot and S[b.slot] == b then sn.slot[b.slot] = k end
  end
  return sn
end
function W.restore(sn)
  local l = ctx.bullets()
  for k = #l, 1, -1 do l[k] = nil end
  S, WT = {}, copy1(sn.wt)
  for k, b in ipairs(sn.list) do
    local c = copy1(b)
    if b.pl then c.pl = copy1(b.pl) end
    l[k] = c
  end
  for slot, k in pairs(sn.slot) do S[slot] = l[k] end
  for i, v in pairs(sn.en) do W.energy[i] = v end
  W.c1, W.c2, W.fire_dir, held, fc, E.time_stopped = sn.c1, sn.c2, sn.fd, sn.held, sn.fc, sn.ts
end

function W.platform(x, feet)
  if ctx.p.weapon < 9 then return nil end
  for n = 2, 4 do
    local b = S[n]
    if b and (b.plat_h or 0) > 0 and abs(x - b.ex) < b.plat_h and feet >= b.plat_y and feet <= b.plat_y + 8 then
      if b.type == 0x3A then b.state = b.state | 0x80 end
      return b.pl
    end
  end
end
local platform0 = E.platform
function E.platform(x, feet) return platform0(x, feet) or W.platform(x, feet) end

local function deflect(b, cw)
  local dir = b.dir or 1
  if cw == 0 then
    b.vx, b.vy, b.is_enemy, b.defl = -dir * 5, -5, true, true
  elseif cw == 7 then E.snd(0x2D) kill(b) return
  elseif cw == 2 then b.vx, b.vy, b.is_enemy, b.defl, b.deflect, b.flags = 0, 0, true, true, 0x3D, (b.flags or 0) & 0xFE
  elseif cw == 8 then
    b.is_enemy, b.defl, b.deflect, b.flags, b.state, b.hp = true, true, 0x3B, (b.flags or 0) & 0xF2, 0, 0
    b.xv, b.yv = 0, 0
  elseif cw == 3 then b.vx, b.vy, b.is_enemy, b.defl = 0, -4, true, true
  elseif cw == 4 then
    b.vx, b.vy, b.is_enemy, b.defl, b.deflect = -dir * 0xC0 / 256, -4, true, true, 0x3C
  elseif cw == 1 then
    b.vx, b.vy, b.is_enemy, b.defl = dir * (1 + 0x87 / 256), -(3 + 0xB2 / 256), true, true
  elseif cw == 5 then
    if b.type == 0x2F or b.state == 2 then return end
    b.anim, b.frame, b.hp, b.state = 5, 0, 0x38, (b.state or 0) + 1
  end
  E.snd(0x2D)
end

function W.hit(e, b)
  local cw = ctx.p.weapon
  local name = HNAME[cw]
  if not name then return false end
  local dmg = ED[name]:byte(e.type + 1) or 0
  if cw == 7 then
    local base, st = ED.buster:byte(e.type + 1) or 0, b.state or 0
    dmg = st < 2 and base or (st == 2 and (base * 3) & 0xFF or dmg)
  end
  if e.flags & 8 ~= 0 or dmg == 0 then deflect(b, cw) return false end
  if ctx.diff() == 0 then dmg = (dmg * 2) & 0xFF end
  E.snd(0x2B)
  if cw == 0 then kill(b) end
  if (e.hitc or 0) ~= 0 then return false end
  e.hitc = 1
  e.hp = e.hp - dmg
  if e.hp <= 0 then e.hp = 0 return true end
  if cw ~= 0 then kill(b) end
  return false
end

function E.frozen_ai(e)
  local bk = (BANK:byte(e.type + 1) or 48) - 48
  if bk == 0 then return false end
  if bk == 3 then
    e.plat_height = 0x14
    if E.apply_alt(e) then e.plat_height = 0 end
    e.plat_y = e.y - 4
  elseif bk == 4 or bk == 5 then
    e.plat_height = 0x18
    if E.apply_alt(e) then e.plat_height = 0 end
    e.plat_y = e.y - 8
  else
    E.apply_alt(e)
  end
  return true
end
