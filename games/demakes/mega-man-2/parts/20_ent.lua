-- E.ent[16..31]: enemies. flags $80 active, $40 faces right, $08 shield, $04 gravity, $02 hittable, $01 hurts. x,y = center px. xv = magnitude, yv positive up. E.win = left of the 256 px spawn window. E.AI[type](e, slot) ends with E.apply(e) or E.apply_alt(e).
E = {ent = {}, AI = {}, rec = {}, px = 0, py = 0, win = 0, missing = {}}
local B_FLAGS, B_RX, B_RY, B_CP = nil, nil, nil, nil
local B_XI, B_YI, B_XT, B_YT, B_BEH
local ctx = {}   -- filled by the game: p, bullets(), tile(tx, ty), hurt(dmg, x), pickup(type), diff()

function E.link(c)
  ctx = c
  B_FLAGS, B_RX, B_RY, B_CP = data("ent_flags_init"), data("hb_range_x"), data("hb_range_y"), data("contact_player")
  B_XI, B_YI, B_XT, B_YT, B_BEH = data("ent_xv_idx"), data("ent_yv_idx"), data("ent_xv_tab"), data("ent_yv_tab"), data("ent_behavior")
end

-- Entity placements of a stage. NAME.ent: u16 n, then n x (u16 x, u16 y, u8 type, u8 kind, u8 screen, u8 0)
function E.load(name)
  local b = data(name .. ".ent")
  E.rec, E.ent = {}, {}
  local n = b:byte(1) + b:byte(2) * 256
  for i = 0, n - 1 do
    local o = 3 + i * 8
    E.rec[#E.rec + 1] = {x = b:byte(o) + b:byte(o + 1) * 256, y = b:byte(o + 2) + b:byte(o + 3) * 256,
                         type = b:byte(o + 4), kind = b:byte(o + 5), armed = true, dead = false}
  end
end

function E.reset() E.ent = {}; for _, r in ipairs(E.rec) do r.armed = true end end

function E.snd(id) if ctx.snd then ctx.snd(id) end end
function E.hurt(dmg, e) ctx.hurt(dmg, e.x) end

function E.tile(x, y)
  local t = ctx.tile(flr(x / 16), flr(y / 16))
  return t == 8 and 1 or t
end

-- Types $7C-$7F are beyond the index tables and use index 0.
local function vel(tab, i) i = i or 0 local w = tab:byte(i + 1) return (w >= 128 and w - 256 or w) + tab:byte(i + 2) / 256 end

function E.spawn(t, x, y, parent)
  for i = 16, 31 do
    if not E.ent[i] then
      local pe = parent and E.ent[parent]
      local e = {type = t, flags = B_FLAGS:byte(t + 1) | (pe and pe.flags & 0x40 or 0), x = x, y = y,
                 xv = vel(B_XT, B_XI:byte(t + 1)), yv = vel(B_YT, B_YI:byte(t + 1)), behavior = B_BEH:byte(t + 1),
                 hp = 20, state = 0, anim = 0, frame = 0, parent = 0, hb = B_BEH:byte(t + 1), timer = 20, hit = 0}
      E.ent[i] = e
      return i, e
    end
  end
end

function E.free(slot) E.ent[slot] = nil end

function E.face_player(e)
  e.flags = e.flags & 0xBF
  local d = e.x - E.px
  if d >= 0 then return d end
  e.flags = e.flags | 0x40
  return -d
end

local function free_entity(e)
  for i = 16, 31 do if E.ent[i] == e then E.ent[i] = nil end end
  if e.rec then e.rec.armed = false end
end

function E.physics(e)
  local x0, x1, y0 = World.band()
  e.y = e.y - e.yv
  local ry = e.y - y0
  if ry < 0 or ry >= 240 then free_entity(e) return true end
  if e.flags & 4 ~= 0 then e.yv = e.yv - 0x41 / 256 end   -- Gravity is $41: the 6502 code runs SBC $40 with the carry clear.
  if e.flags & 0x40 == 0 then
    e.x = e.x - e.xv
    if e.x - E.win < 8 or e.x - E.win >= 256 then free_entity(e) return true end
  else
    e.x = e.x + e.xv
    if e.x - E.win >= 248 or e.x - E.win < 0 then free_entity(e) return true end
  end
  return false
end

local function weapon_name(w)
  return ({[0] = "buster", "metal", "air", "bubble", "quick", "crash", nil, "atomic", "leaf"})[w]
end

local function touch_player(e)
  local hb = e.hb
  if abs(E.px - e.x) >= B_RX:byte(hb + 1) or abs(E.py - e.y) >= B_RY:byte(hb + 1) then return end
  if e.type >= 0x76 then ctx.pickup(e.type) free_entity(e) return end
  E.hurt(B_CP:byte(e.type + 1), e)
end

local function weapon_hit(e)
  local bl = ctx.bullets()
  for k = #bl, 1, -1 do
    local b = bl[k]
    if not b.is_enemy and weapon_name(b.wpn) then
      local row = e.hb + (b.hbo or 0) + 1
      if abs(b.x + 4 - e.x) < B_RX:byte(row) and abs(b.y + 3 - e.y) < B_RY:byte(row) then
        return E.wpn.hit(e, b)
      end
    end
  end
  e.hitc = 0
  return false
end

function E.collide(e)
  local f = e.flags & 3
  if f & 1 ~= 0 then touch_player(e) end
  if f & 2 ~= 0 and weapon_hit(e) then
    ctx.drop(e.x, e.y)
    e.type, e.flags, e.anim, e.frame, e.timer = 6, 0x80, 0, 0, 0
    if e.rec and e.rec.kind == 1 then e.rec.dead = true end
    return true
  end
  return false
end

function E.apply(e) return E.collide(e) or E.physics(e) end

function E.apply_alt(e)
  if E.collide(e) then return true end
  local rx = e.x - E.win
  if rx < 0 or rx >= 256 then free_entity(e) return true end
  return false
end

E.AI[6] = function(e)
  e.timer = e.timer + 1
  if e.timer == 1 then emit("explosion", e.x, e.y, 6) end
  if e.timer > 16 then free_entity(e) end
end

local function scan()
  local x0, x1, y0, y1 = World.band()
  for _, r in ipairs(E.rec) do
    local inwin = r.x >= E.win and r.x < E.win + 256 and r.x >= x0 and r.x < x1 and r.y >= y0 and r.y < y1
    if not inwin then
      if r.x < E.win - 32 or r.x >= E.win + 288 then r.armed = true end
    elseif r.armed and not r.dead and (E.AI[r.type] or r.type >= 0x76) then
      r.armed = false
      local i, e = E.spawn(r.type, r.x, r.y)
      if e then e.rec = r else r.armed = true end
    elseif r.armed and not E.AI[r.type] then
      E.missing[r.type] = (E.missing[r.type] or 0) + 1
      r.armed = false
    end
  end
end

function E.sync_win()
  local x0, x1 = World.band()
  local cx, vw = World.cx, width()
  if x1 - x0 <= vw then E.win = mid(x0, flr(cx + (vw - 256) / 2), max(x0, x1 - 256)) return end
  -- The 256 px window is centered in the 400 px view and slides to the room ends. The first and last 72 px of a room are also inside the window.
  local m = (vw - 256) / 2
  local L = mid(0, (cx - x0) / (2 * m), 1)
  local R = mid(0, (cx - (x1 - vw - 2 * m)) / (2 * m), 1)
  E.win = mid(x0, flr(cx + m * L + m * R), x1 - 256)
end

function E.update()
  local p = ctx.p
  E.px, E.py = p.x + 8, p.y + 9
  E.sync_win()
  scan()
  for i = 16, 31 do
    local e = E.ent[i]
    if e then
      e.ox, e.oy = e.x, e.y
      local ai = E.AI[e.type]
      if E.time_stopped and E.frozen_ai(e) then
      elseif ai then ai(e, i) elseif e.type >= 0x76 then e.hb = 4 E.apply_alt(e) end
    end
  end
  if E.anim_all and not E.time_stopped then E.anim_all() end
end

function E.draw(cam_x)
  for i = 16, 31 do
    local e = E.ent[i]
    if e then
      local hw, hh = B_RX:byte(e.hb + 1) / 2, B_RY:byte(e.hb + 1) / 2
      local sx, sy = flr(e.x - cam_x), flr(e.y)
      if e.type == 6 then circ(sx, sy, e.timer, 7)
      else
        rect(sx - hw, sy - hh, sx + hw, sy + hh, 7)
        pset(sx + (e.flags & 0x40 ~= 0 and hw or -hw), sy, 7)
        print(string.format("%02X", e.type), sx - 6, sy - 3, 7)
      end
    end
  end
end

-- plat_height is the half width of a platform and plat_y is its surface.
function E.platform(x, feet)
  for i = 16, 31 do
    local e = E.ent[i]
    if e and (e.plat_height or 0) > 0 and e.plat_y and abs(x - e.x) < e.plat_height and feet >= e.plat_y and feet <= e.plat_y + 8 then
      return e
    end
  end
end

function E.hb_size(hb) return B_RX:byte(hb + 1) / 2, B_RY:byte(hb + 1) / 2 end
