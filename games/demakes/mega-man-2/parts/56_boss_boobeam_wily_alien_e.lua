-- The boss has no body. The fight is against five turrets, and only Crash Bomber hurts them.
local B = E.bwa

local TURRET = 0x6D
local TUR_X = {0x14, 0x44, 0xAC, 0xEC, 0xEC}
local TUR_Y = {0x60, 0x30, 0x40, 0x70, 0xB0}
local TUR_F = {0xC3, 0xC3, 0x83, 0x83, 0x83}

local function boobeam_phase1(b)
  E.boss_health_bar_tick(b)
  if b.hp ~= E.boss_tab.MAX_HP then return end
  local page, top = B.page(b.x), B.y0()
  for x = 4, 0, -1 do
    B.spawn_at(TURRET, page + TUR_X[x + 1], top + TUR_Y[x + 1], TUR_F[x + 1])
  end
  b.phase = b.phase + 1
end

E.picopico_phase3_ai = E.picopico_phase3_ai or function(b)
  if b.hp ~= 0 then return end
  b.action_timer = 0xBB
  b.hit_count = (b.hit_count + 1) & 0xFF
  E.snd(0xFF)
end

E.BOSS_AI[11] = function(b)
  if b.phase == 1 then boobeam_phase1(b) elseif b.phase == 2 then E.picopico_phase3_ai(b) end
end

E.fortress_fallback_picopico_ai = E.fortress_fallback_picopico_ai or function(b)
  if b.action_timer ~= 0 then
    b.action_timer = b.action_timer - 1
    if b.action_timer ~= 0 then E.picopico_palette_flash() return end
    b.work1 = 0x80
  end
  E.pal.ram[0x10] = 0x0F
  E.fortress_post_defeat(b)
end
E.BOSS_DEATH[11] = E.fortress_fallback_picopico_ai

E.AI[TURRET] = function(e, slot)
  local v = (flr(e.xv * 256 + 0.5) - 1) & 0xFFFF
  e.xv = v / 256
  local hi, lo = v >> 8, v & 0xFF
  local check_state = true
  if hi == 0 then
    if lo == 0 then
      e.xv = 0x0177 / 256
      local _, c = E.spawn(0x6E, e.x, e.y, slot)
      if c then E.calc_velocity_toward_player(c, 0x0800) end
    elseif lo < 0x3E then
      if e.anim == 6 then e.anim = 4 end
      check_state = false
    end
  end
  if check_state and e.anim == 4 then e.anim = 0 end
  if E.apply_alt(e) then
    local b = E.boss
    if b then b.hp = math.max(b.hp - 6, 0) end
  end
end
