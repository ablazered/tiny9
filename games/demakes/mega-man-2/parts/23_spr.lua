local FR = {S = {}, W = {}}            -- frame id -> {n, sh, dy, dx, tile, flags, dy, dx, ...}  (4 numbers per OAM entry)
local DEF = {S = {}, W = {}}           -- type -> {max anim id, duration, {frame id per anim id (1-based list)}}
local COMMON = nil
local cur_sheet = nil
local MISSING = {}

local function s8(v) return v >= 128 and v - 256 or v end

-- sprd frame key 0 switches the entity off. Keys below 256 are common.sprd frames, higher keys are stage frames. S type 255: boss hit flash.
local function parse(b, slot, frames, defs)
  local p = 2
  local nf = b:byte(p) + b:byte(p + 1) * 256
  p = p + 2
  for _ = 1, nf do
    local tab = b:byte(p) == 0 and frames.S or frames.W
    local id, n = b:byte(p + 1) + b:byte(p + 2) * 256, b:byte(p + 3)
    p = p + 4
    local f = {n = n, sh = slot}
    for k = 0, n - 1 do
      local o = k * 4
      f[o + 1], f[o + 2], f[o + 3], f[o + 4] = s8(b:byte(p)), s8(b:byte(p + 1)), b:byte(p + 2) + b:byte(p + 3) * 256, b:byte(p + 4)
      p = p + 5
    end
    tab[id] = f
  end
  local nt = b:byte(p) + b:byte(p + 1) * 256
  p = p + 2
  for _ = 1, nt do
    local tab = b:byte(p) == 0 and defs.S or defs.W
    local t, mx, sp = b:byte(p + 1), b:byte(p + 2), b:byte(p + 3)
    p = p + 4
    local ids = {}
    for k = 1, mx + 1 do ids[k] = b:byte(p + 2 * k - 2) + b:byte(p + 2 * k - 1) * 256 end
    p = p + 2 * (mx + 1)
    tab[t] = {mx, sp, ids}
  end
end

local function install(E)
  E.spr_missing = MISSING
  local draw_enemies

  function E.spr_load(name, slot_c, slot_s)
    slot_c, slot_s = slot_c or 2, slot_s or 3
    if not COMMON then
      COMMON = {frames = {S = {}, W = {}}, defs = {S = {}, W = {}}}
      parse(data("common.sprd"), slot_c, COMMON.frames, COMMON.defs)
    end
    local cs = data("common.spr")
    sheet(slot_c, cs, 128, #cs // 32, 8, 8)
    FR = {S = {}, W = {}}
    for _, t in ipairs({"S", "W"}) do for id, f in pairs(COMMON.frames[t]) do FR[t][id] = f end end
    DEF = {S = {}, W = {}}
    for _, t in ipairs({"S", "W"}) do for k, d in pairs(COMMON.defs[t]) do DEF[t][k] = d end end
    local ss = data(name .. ".spr")
    sheet(slot_s, ss, 128, #ss // 32, 8, 8)
    parse(data(name .. ".sprd"), slot_s, FR, DEF)
    sheet(0)
    cur_sheet = nil
    for k in pairs(MISSING) do MISSING[k] = nil end
    E.boss_anim_basic = false
    E.boss_sprite_tick = E.boss_sprite_tick_real       -- This code replaces E.draw and E.boss_sprite_tick of 20_ent and 21_boss_c.
    E.draw = draw_enemies
  end

  -- Returns the frame id to draw (of the anim id before the step) or nil.
  local function step(e, d, aid, fid)
    e.sa = e[aid]
    local ids = d[3]
    local id = ids[e.sa + 1]
    local fr = e[fid] + 1
    if d[2] < fr then
      fr = 0
      e[aid] = e[aid] + 1
      if d[1] < e[aid] then e[aid] = 0 end
    end
    e[fid] = fr
    return id
  end

  function E.anim_step(e, slot)
    local d = DEF.W[e.type]
    if not d then return end
    local id = step(e, d, "anim", "frame")
    e.sid = id
    if id == 0 then
      if not slot then for i = 16, 31 do if E.ent[i] == e then slot = i end end end
      if e.rec then e.rec.armed = false end
      if slot then E.ent[slot] = nil end
    end
  end

  function E.anim_all()
    for i = 16, 31 do
      local e = E.ent[i]
      if e then E.anim_step(e, i) end
    end
  end

  function E.sprite_step(st, tab, t)
    local d = DEF[tab][t]
    if not d then return true end
    local id = step(st, d, "anim", "frame")
    st.sid = id
    return id ~= 0
  end

  local function draw_frame(f, sx, sy, right)
    if f.sh ~= cur_sheet then sheet(f.sh) cur_sheet = f.sh end
    for o = 0, f.n * 4 - 4, 4 do
      local dx, fl = f[o + 2], f[o + 4]
      local fx = fl & 1
      if right then dx = -(dx + 8) fx = fx ~ 1 end
      spr(f[o + 3], sx + dx, sy + f[o + 1] + 1, 1, 1, fx == 1, fl & 2 ~= 0)   -- +1: a sprite appears one scanline below its OAM y.
    end
  end

  local function draw_one(tab, t, aid, id, x, y, right, cam_x)
    local d = DEF[tab][t]
    if not d then return false end
    id = id or d[3][aid + 1]
    if not id or id == 0 then return true end
    local f = FR[tab][id]
    if not f then return false end
    draw_frame(f, flr(x - cam_x), flr(y), right)
    return true
  end

  function E.sprite_draw(tab, t, anim, x, y, right, cam_x)
    cur_sheet = nil
    local ok = draw_one(tab, t, anim, nil, x, y, right, cam_x or 0)
    sheet(0)
    return ok
  end

  function draw_enemies(cam_x)
    cur_sheet = nil
    for i = 16, 31 do
      local e = E.ent[i]
      if e and e.flags & 0x20 == 0 and not e.beam then   -- flags bit 5 = hidden. E.draw_beams draws the lasers.
        local ok = draw_one("W", e.type, e.sa or e.anim, e.sid, e.x, e.y, e.flags & 0x40 ~= 0, cam_x)
        if not ok then
          MISSING[e.type] = true
          local sx, sy = flr(e.x - cam_x), flr(e.y)
          sheet(0) cur_sheet = nil
          rect(sx - 3, sy - 3, sx + 3, sy + 3, 7)
        end
      end
    end
    sheet(0)
  end
  E.draw = draw_enemies

  function E.boss_sprite_tick_real(b)
    if b.flags & 0x80 == 0 then return end
    local d = DEF.S[b.type]
    local flash = false
    if b.hit_timer > 0 then
      flash = E.boss_fc & 2 == 0
      b.hit_timer = b.hit_timer - 1
    end
    if not d then return end
    local id = step(b, d, "anim_id", "anim_frame")
    local fl = DEF.S[255]
    b.sid = flash and fl and fl[3][1] or id
    if id == 0 then b.flags = b.flags >> 1 end
  end
  E.boss_sprite_tick = E.boss_sprite_tick_real

  function E.boss_draw(cam_x)
    local b = E.boss
    if not b or b.phase == 0 then return end
    cur_sheet = nil
    for i = 13, 14 do                                 -- Boss objects in weapon slots.
      local e = E.ent[i]
      if e and e.flags & 0x80 ~= 0 then draw_one("S", e.type, e.sa or e.anim, e.sid, e.x, e.y, false, cam_x) end
    end
    if b.flags & 0x80 == 0 then sheet(0) return end
    cur_sheet = nil
    local ok = draw_one("S", b.type, b.sa or b.anim_id, b.sid, b.x, b.y, b.flags & 0x40 ~= 0, cam_x)
    if not ok then
      MISSING[0x100 + b.type] = true
      local sx, sy = flr(b.x - cam_x), flr(b.y)
      sheet(0) rect(sx - 8, sy - 8, sx + 8, sy + 8, 7)
    end
    sheet(0)
  end

  function E.spr_tables() return FR, DEF end
  function E.spr_types(tab)
    local out = {}
    for t, d in pairs(DEF[tab]) do
      local id = d[3][1]
      if id == 0 or FR[tab][id] then out[#out + 1] = t end
    end
    table.sort(out)
    return out
  end

  local PST = {[0] = 0x1A, 0x19, 0x18, 0x00, 0x04, 0x08, 0x0C, 0x10, 0x14, 0x1B, 0x1F, 0x26}
  local P = {type = 0, anim = 0, frame = 0}

  function E.player_set_sprite(state, fire_dir)
    local t = PST[state] + (fire_dir or 0)
    if t ~= P.type then P.anim, P.frame = 0, 0 end
    P.type = t
  end

  function E.player_step()
    local d = DEF.S[P.type]
    if d then P.sid = step(P, d, "anim", "frame") end
  end

  function E.player_draw(x, y, right, cam_x, hidden)
    if hidden then return end
    cur_sheet = nil
    if not draw_one("S", P.type, P.sa or P.anim, P.sid, x, y, right, cam_x or 0) then MISSING[0x200 + P.type] = true end
    sheet(0)
  end

  function E.player_anim() return P.anim end
  function E.player_drawn() return P.type, P.sid end

  function E.player_set_anim(n) P.anim, P.frame = n, 0 end

  function E.player_frame(state, fire_dir, x, y, right, cam_x, hidden, hold)
    E.player_set_sprite(state, fire_dir)
    if not hold then E.player_step() end
    E.player_draw(x, y, right, cam_x, hidden)
  end
end

install(E)
