local MAX_HP = E.boss_tab.MAX_HP
local W2O = {[0] = 0, 7, 2, 4, 5, 8, 6, 1, 3}
local DMGTYPE = {[0] = 1, 1, 2, 4, 2, 1, 2, 2, 0}

local function ctx() return E.boss_c end
local function dmg_of(widx, id) return E.boss_tab.w[widx]:byte(id + 1) end

function E.boss_contact_damage_check(b)
  b.contact = 0
  local c, T = ctx(), E.boss_tab
  if E.boss_state_flag ~= 0 or not c.p then return end
  if (c.p.hp or 1) <= 0 then return end
  if abs(flr(E.px) - flr(b.x)) >= T.rx:byte(b.hb + 1) then return end
  if abs(flr(E.py) - flr(b.y)) >= T.ry:byte(b.hb + 1) then return end
  if (c.p.iframes or 0) > 0 then return end
  E.hurt(T.contact:byte(b.id + 1), b)
  b.contact = 1
end

local function drop(bl, w)
  for k = 1, #bl do if bl[k] == w then table.remove(bl, k) return end end
end

local function damage(b, dmg)
  if ctx().diff() == 0 then dmg = (dmg << 1) & 0xFF end
  E.snd(0x2B)
  b.hit_result = 1
  b.hit_flag = (b.hit_flag + 1) & 0xFF
  b.hp = b.hp - dmg
  if b.hp <= 0 then b.hp = 0 return true end
  return false
end

local function deflected(b)
  E.snd(0x2D)
  b.hit_result = 2
end

local function restore_full_hp(b, w, bl)
  b.hp = MAX_HP
  b.hit_result = 0
  drop(bl, w)
  return false
end

local function hit_and_clear(b, w, bl, dmg)
  if damage(b, dmg) then return true end
  drop(bl, w)
  return false
end


local function h_buster(b, w, bl)
  local dmg = dmg_of(0, b.id)
  if b.flags & 8 ~= 0 or dmg == 0 then
    w.vx, w.vy, w.is_enemy = -w.vx, -2, true
    deflected(b)
    return false
  end
  drop(bl, w)
  if dmg >= 0x80 then return restore_full_hp(b, w, bl) end
  return damage(b, dmg)
end

local function h_atomic(b, w, bl)
  local id = b.id
  if id == 0 then return restore_full_hp(b, w, bl) end
  local full = dmg_of(1, id)
  local dmg
  if b.flags & 8 == 0 and full ~= 0 then
    local ch, base = w.charge or 0, dmg_of(0, id)
    if ch < 2 then dmg = base elseif ch == 2 then dmg = (base * 3) & 0xFF else dmg = full end
  end
  if not dmg or dmg == 0 then
    deflected(b)
    drop(bl, w)
    return false
  end
  if dmg >= 0x80 then return restore_full_hp(b, w, bl) end
  return hit_and_clear(b, w, bl, dmg)
end

local function h_air(b, w, bl)
  local dmg = dmg_of(2, b.id)
  if b.flags & 8 ~= 0 or dmg == 0 then
    deflected(b)
    w.is_enemy, w.deflect = true, 0x3D
    return false
  end
  if dmg >= 0x80 then return restore_full_hp(b, w, bl) end
  return hit_and_clear(b, w, bl, dmg)
end

local function h_leaf(b, w, bl)
  local dmg = dmg_of(3, b.id)
  if b.flags & 8 ~= 0 or dmg == 0 then
    deflected(b)
    w.is_enemy, w.deflect, w.hp, w.state = true, 0x3B, 0, 0
    return false
  end
  if dmg >= 0x80 then return restore_full_hp(b, w, bl) end
  return hit_and_clear(b, w, bl, dmg)
end

local function h_bubble(b, w, bl)
  local dmg = dmg_of(4, b.id)
  if b.flags & 8 ~= 0 or dmg == 0 then
    w.vx, w.vy, w.is_enemy = 0, -4, true
    deflected(b)
    return false
  end
  if dmg >= 0x80 then return restore_full_hp(b, w, bl) end
  return hit_and_clear(b, w, bl, dmg)
end

local function h_quick(b, w, bl)
  local dmg = dmg_of(5, b.id)
  if b.flags & 8 ~= 0 or dmg == 0 then
    w.vx, w.vy, w.is_enemy, w.deflect = -sgn(w.vx) * 0xC0 / 256, -4, true, 0x3C
    deflected(b)
    return false
  end
  if dmg >= 0x80 then return restore_full_hp(b, w, bl) end
  return hit_and_clear(b, w, bl, dmg)
end

local function h_crash(b, w, bl)
  local dmg = dmg_of(8, b.id)
  if b.flags & 8 ~= 0 or dmg == 0 then
    if (w.state or 0) == 2 then return false end
    w.anim, w.frame, w.hp, w.state = 5, 0, 0x38, (w.state or 0) + 1
    E.snd(0x2D)
    b.hit_result = 1
    return false
  end
  if dmg >= 0x80 then return restore_full_hp(b, w, bl) end
  return hit_and_clear(b, w, bl, dmg)
end

local function h_metal(b, w, bl)
  local dmg = dmg_of(7, b.id)
  if b.flags & 8 ~= 0 or dmg == 0 then
    w.vy, w.vx, w.is_enemy = -(3 + 0xB2 / 256), sgn(w.vx) * (1 + 0x87 / 256), true
    deflected(b)
    return false
  end
  if dmg >= 0x80 then return restore_full_hp(b, w, bl) end
  return hit_and_clear(b, w, bl, dmg)
end

local HANDLER = {[0] = h_buster, h_atomic, h_air, h_leaf, h_bubble, h_quick, restore_full_hp, h_metal, h_crash}

function E.weapon_boss_collision_check(b)
  local c, T = ctx(), E.boss_tab
  local bl = c.bullets()
  for k = 1, #bl do
    local w = bl[k]
    if not w.is_enemy then
      local orig = W2O[w.wpn or 0]
      local wt = orig == 1 and (w.charge or 0) or DMGTYPE[orig]
      local row = T.range_off:byte(min(wt, 4) + 1) + b.hb
      if abs(flr(b.x) - flr(w.x + 4)) < T.rx:byte(row + 1) and abs(flr(b.y) - flr(w.y + 3)) < T.ry:byte(row + 1) then
        if b.hit_flag ~= 0 then return false end
        local cur = W2O[c.p and c.p.weapon or w.wpn]
        return HANDLER[cur](b, w, bl)
      end
    end
  end
  b.hit_flag, b.hit_result = 0, 0
  return false
end

function E.boss_spawn_check(b)
  b.anim_frame = 0
  E.boss_contact_damage_check(b)
  local c = ctx()
  if not (c.p and c.p.weapon == 6) or b.phase < 2 then return end
  local id = b.id
  if id == 5 or id == 13 then b.hp = MAX_HP return end
  b.spawn_timer = (b.spawn_timer + 1) & 0xFF
  if b.spawn_timer ~= E.boss_tab.SPAWN_TIMER[id + 1] then return end
  b.spawn_timer = 0
  local en = E.boss_tab.SPAWN_ENABLE[id + 1]
  if en == 0 then return end
  local hp = b.hp - en
  if hp <= 0 then
    hp = 0
    E.time_stopped = false
    E.scroll_lock_hi = 1
    b.hit_count = (b.hit_count + 1) & 0xFF
    E.boss_event.on_time_stop_end()
  end
  b.hp = hp
end
