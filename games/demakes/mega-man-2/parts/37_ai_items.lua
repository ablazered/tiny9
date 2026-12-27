-- Ports of Mega Man 2 bank0E (disassembly src/bank0E_game_engine.asm), with helpers that are literal ports of bank0F.
E.items = {}
E.pal = E.pal or {ram = {}, anim = {}}     -- Mirror of palette RAM, indexed by offset. Sprite palettes start at +$10.
E.frame_counter = E.frame_counter or function() return (E.frame or 0) end

local SOLID = {[1] = true, [3] = true, [5] = true, [6] = true, [7] = true}

local function vert(e, t1, t2)
  local up = e.yv >= 0
  local py = flr(up and e.y - t2 or e.y + t2)
  if not (SOLID[E.tile(e.x + t1, py)] or SOLID[E.tile(e.x - t1, py)]) then return 0 end
  if up then e.y = flr(e.y) + ((py & 15) ~ 15) + 1 else e.y = flr(e.y) - (py & 15) end
  if e.flags & 4 ~= 0 then e.yv = -0.25 end
  return 1
end

local function horiz(e, t1, t2)
  local right = e.flags & 0x40 ~= 0
  local px = flr(e.x) + (right and t1 + 1 or -t1 - 1)
  if SOLID[E.tile(px, flr(e.y))] then
    if right then e.x = e.x - (px & 15) else e.x = e.x + ((px & 15) ~ 15) + 1 end
  end
  return vert(e, t1, t2)
end
E.items.vert, E.items.horiz = vert, horiz

E.AI[0x72] = function(e, slot)
  if e.state == 0x3E then
    if not (e.anim == 5 and e.frame == 0) then E.apply_alt(e) return end
    local _, c = E.spawn(0x74, e.x, e.y, slot)
    if c then
      c.state = e.type
      c.y = c.y + 4
      c.yv = -1 + 255 / 256
    end
    e.state = 0
  end
  e.state = (e.state + 1) & 255
  if e.anim == 2 then e.anim = 0 end
  E.apply_alt(e)
end
E.AI[0x73] = E.AI[0x72]

local RED_SND = {[0] = 0xD0, [0x72] = 0x3D, [0x73] = 0x3E}
E.AI[0x74] = function(e)
  if e.anim ~= 0 then E.apply_alt(e) return end
  e.frame = 0
  if vert(e, 3, 4) ~= 0 then
    E.snd(RED_SND[e.state] or 0)
    e.anim = e.anim + 1
    return
  end
  E.apply(e)
end

local function pickup_check_state(e, slot, t1, t2)
  if e.flags & 0x80 == 0 then return end
  if e.flags == 0x81 then
    if e.state == 0 then E.apply_alt(e) return end
    e.parent = (e.parent - 1) & 255
    if e.parent ~= 0 then E.apply_alt(e) return end
    e.flags = e.flags >> 1
    E.free(slot)
    return
  end
  E.apply(e)
  if E.ent[slot] ~= e or e.flags & 0x80 == 0 then return end
  local down = e.yv < 0
  local hit = horiz(e, t1, t2)
  if not down or hit == 0 then return end
  e.parent = 0xFA
  e.yv = 0
  e.flags = 0x81
end
E.AI[0x75] = function(e, slot) pickup_check_state(e, slot, 7, 8) end
E.AI[0x76] = E.AI[0x75]
E.AI[0x78] = E.AI[0x75]
E.AI[0x7A] = E.AI[0x75]
E.AI[0x7B] = E.AI[0x75]
E.AI[0x77] = function(e, slot) pickup_check_state(e, slot, 3, 4) end
E.AI[0x79] = E.AI[0x77]

E.wily_stage_index = E.wily_stage_index or 0
E.AI[0x7C] = function(e, slot)
  E.pal.ram[0x10 + 0x0B] = (E.frame_counter() & 8) ~= 0 and 0x25 or 0x0F
  local touched = abs(E.px - e.x) < data("hb_range_x"):byte(e.hb + 1) and abs(E.py - e.y) < data("hb_range_y"):byte(e.hb + 1)
  E.apply_alt(e)
  if touched then E.wily_stage_index = ((slot & 0x0F) + 1) & 255 end
end
E.AI[0x7D] = E.AI[0x7C]
E.AI[0x7E] = E.AI[0x7C]

E.AI[0x7F] = function() end

-- E.game is provided by the game: hp, weapon_energy 0..28 (nil for the Buster), a clamping hp_add, max 4 E-Tanks, life_add (true if added, max 99).
E.game = E.game or {}
E.pickup_handlers = {}
local MAX_HP = 0x1C
E.refill = nil

local function start_refill(kind, n)
  local g = E.game
  if kind == "hp" then
    if g.hp() >= MAX_HP then return end
  else
    local w = g.weapon_energy()
    if w == nil or w == MAX_HP then return end
  end
  E.refill = {kind = kind, n = n}
  if g.refill_begin then g.refill_begin() end
end

-- Call once per frame while E.refill is set. The game is frozen during the refill.
function E.refill_step()
  local r, g = E.refill, E.game
  if not r then return false end
  local cur = r.kind == "hp" and g.hp() or g.weapon_energy()
  local done = cur >= MAX_HP
  if not done and E.frame_counter() & 7 == 0 then
    r.n = (r.n - 1) & 255
    if r.n >= 0x80 then done = true
    else
      if r.kind == "hp" then g.hp_add(1) else g.weapon_energy_add(1) end
      E.snd(0x28)
    end
  end
  if done then
    E.refill = nil
    if g.refill_end then g.refill_end() end
    return false
  end
  return true
end

E.pickup_handlers[0x76] = function() start_refill("hp", 10) end
E.pickup_handlers[0x77] = function() start_refill("hp", 2) end
E.pickup_handlers[0x78] = function() start_refill("weapon", 10) end
E.pickup_handlers[0x79] = function() start_refill("weapon", 2) end
E.pickup_handlers[0x7A] = function()                                   -- The sound plays even with 4 E-Tanks.
  E.game.etank_add()
  E.snd(0x42)
end
E.pickup_handlers[0x7B] = function()
  if E.game.life_add() then E.snd(0x42) end
end
function E.pickup(t) local h = E.pickup_handlers[t] if h then h() end end
