do
-- The weapon selection screen follows OpenLiero weapsel.cpp.
local TX = TCD.TEXTS
Mn.opt = 1
Mn.sel = 1                                             -- selected row of the weapon menu: 1 = Randomize, 2..6 = slots, 7 = Done
Mn.avail = 1
Mn.picks = { WI.BAZOOKA, WI.SHOTGUN, WI.GRENADE, WI.MINIGUN, WI.LASER }
local LIVES = { 1, 2, 3, 5, 10, 15, 25, 50, 99 }
local TAGS = { 15, 30, 60, 120, 300, 600 }
local ZONES = { 10, 20, 30, 60, 120 }
local RELOAD = { 25, 50, 75, 100, 150, 200 }
local BLOOD = { 0, 25, 50, 100, 150, 200 }
local MODES = { "Kill'em all", "Game of Tag", "Hold a Zone", "Scales of Justice" }
local STATES = { [0] = "Menu", "Bonus", "Banned" }

local function step(list, v, d) for i, x in ipairs(list) do if x == v then return list[(i - 1 + d) % #list + 1] end end return list[1] end

local ROWS = {
  { "PLAY", function() return "" end, function() end },
  { "GAME MODE", function() return MODES[Opt.mode] end, function(d) Opt.mode = (Opt.mode - 1 + d) % 4 + 1 end },
  { "LIVES", function() return "" .. K.LIVES end, function(d) K.LIVES = step(LIVES, K.LIVES, d) end, function() return Opt.mode == 1 or Opt.mode == 4 end },
  { "TIME TO LOSE", function() return Opt.tag .. " S" end, function(d) Opt.tag = step(TAGS, Opt.tag, d) end, function() return Opt.mode == 2 or Opt.mode == 3 end },
  { "ZONE TIMEOUT", function() return Opt.zone .. " S" end, function(d) Opt.zone = step(ZONES, Opt.zone, d) end, function() return Opt.mode == 3 end },
  { "LOADING TIME", function() return Opt.reload .. " %" end, function(d) Opt.reload = step(RELOAD, Opt.reload, d) end },
  { "BLOOD", function() return Opt.blood .. " %" end, function(d) Opt.blood = step(BLOOD, Opt.blood, d) end },
  { "MAX BONUSES", function() return "" .. Opt.bonuses end, function(d) Opt.bonuses = (Opt.bonuses + d) % 100 end },
  { "LEVEL", function() return Opt.level == 0 and TX.Random2 or "FIXED " .. Opt.level end, function(d) Opt.level = (Opt.level + d) % 100 end },
  { "WEAPON OPTIONS", function() return "" end, function() end },
}
local function shown() local t = {}; for _, r in ipairs(ROWS) do if not r[4] or r[4]() then t[#t + 1] = r end end; return t end

Mn.shown = shown

-- The menu layout is made for 400x240. Screens with fewer than 240 rows use tighter spacing.
local CX, MY, SHORT = SW // 2, math.max(0, (SH - 240) // 2), SH < 240
local function box(x, y, w, h) color(0); rectfill_wh(x, y, w, h); color(7); rect_wh(x, y, w, h); rect_wh(x + 2, y + 2, w - 4, h - 4) end

local function row(x, y, label, value, on, wd)
  wd = wd or 288
  if on then color(7); rectfill_wh(x - 4, y - 2, wd, 11) end
  Gx.text(label, x, y, on and 0 or 1)
  if value ~= "" then Gx.text(value, x + wd - 12 - Gx.text_w(value), y, on and 0 or 1) end
  color(7)
end

function Mn.title_input()
  local rows = shown()
  Mn.opt = math.min(Mn.opt, #rows)
  if btnp(UP, -1) then Mn.opt = (Mn.opt - 2) % #rows + 1; Snd.play("moveup") end
  if btnp(DOWN, -1) then Mn.opt = Mn.opt % #rows + 1; Snd.play("movedown") end
  local d = (btnp(RIGHT, -1) and 1 or 0) - (btnp(LEFT, -1) and 1 or 0)
  local r = rows[Mn.opt]
  if d ~= 0 and Mn.opt > 1 then r[3](d); Snd.play("select") end
  if r[1] == "WEAPON OPTIONS" and (btnp(A, -1) or btnp(START, -1)) then Gm.state = "weapons"; Snd.play("select"); return false end
  return btnp(START, -1) or (btnp(A, -1) and Mn.opt == 1)
end

function Hud.title(ready)
  local lines = { "LEFT/RIGHT walk  UP/DOWN aim  A fire  B jump", "SELECT dig   START tap: next weapon",
    "START hold + LEFT/RIGHT: weapon, + B: rope", "Recreation of Liero (1998), practice" }
  local msg = ready and "PRESS START" or "MAKING THE LEVEL..."
  if SHORT then
    box(CX - 160, 2, 320, SH - 4)
    text_scaled("LIERO", CX - text_width("LIERO") * 3 // 2, 7, 3)
    for i, r in ipairs(shown()) do row(CX - 144, 38 + (i - 1) * 11, r[1], r[2](), i == Mn.opt) end
    Gx.text_c("LEFT/RIGHT walk  UP/DOWN aim  A fire  B jump", CX, SH - 32)
    Gx.text_c("SELECT dig  START tap/hold+L/R: weapon  +B: rope", CX, SH - 23)
    if (Gm.frame // 15) % 2 == 0 or not ready then Gx.text_c(msg, CX, SH - 13) end
    return
  end
  box(CX - 160, MY + 8, 320, 224)
  text_scaled("LIERO", CX - text_width("LIERO") * 5 // 2, MY + 18, 5)
  for i, r in ipairs(shown()) do row(CX - 144, MY + 66 + (i - 1) * 12, r[1], r[2](), i == Mn.opt) end
  for i, l in ipairs(lines) do Gx.text_c(l, CX, MY + 180 + (i - 1) * 9) end
  if (Gm.frame // 15) % 2 == 0 or not ready then Gx.text_c(msg, CX, MY + 222) end
end

function Mn.weapons_input()
  if btnp(UP, -1) then Mn.avail = (Mn.avail - 2) % #WP + 1; Snd.play("moveup") end
  if btnp(DOWN, -1) then Mn.avail = Mn.avail % #WP + 1; Snd.play("movedown") end
  local d = (btnp(RIGHT, -1) and 1 or 0) - (btnp(LEFT, -1) and 1 or 0)
  if d ~= 0 then Opt.wtab[Mn.avail] = (Opt.wtab[Mn.avail] + d) % 3; Snd.play("select") end
  if btnp(B, -1) or btnp(START, -1) or btnp(A, -1) then
    local n = 0
    for i = 1, #WP do if Opt.wtab[i] == 0 then n = n + 1 end end
    if n > 0 then Gm.state = "title"; Snd.play("select") else Mn.nowarn = Gm.frame end
  end
end

function Hud.weapons()
  local y0, h = SHORT and 2 or MY + 8, SHORT and SH - 4 or 224
  local n = SHORT and (h - 40) // 12 or 16
  box(CX - 140, y0, 280, h)
  Gx.text_c(TX.Weapon .. " / " .. TX.Availability, CX, y0 + 6)
  local first = clamp(Mn.avail - n // 2, 1, #WP - n + 1)
  for i = first, first + n - 1 do
    row(CX - 124, y0 + 18 + (i - first) * 12, WP[i].name, STATES[Opt.wtab[i]], i == Mn.avail, 248)
  end
  Gx.text_c("LEFT/RIGHT: Menu, Bonus, Banned   B: back", CX, y0 + h - 16)
  if Mn.nowarn and Gm.frame - Mn.nowarn < 90 then
    box(CX - 120, y0 + h // 2 - 20, 240, 40)
    Gx.text_c((TX.NoWeaps:gsub("%z", " ")), CX, y0 + h // 2 - 4)
  end
end

local function allowed() local t = {}; for i = 1, #WP do if Opt.wtab[i] == 0 then t[#t + 1] = i end end; return t end

function Mn.random_picks()
  local list, p, used = allowed(), {}, {}
  local enough = #list >= 5
  while #p < 5 do
    local i = list[rndi(#list) + 1]
    if not enough or not used[i] then used[i] = true; p[#p + 1] = i end
  end
  return p
end

local function shift_pick(slot, d)
  local i = Mn.picks[slot]
  repeat i = (i - 1 + d) % #WP + 1 until Opt.wtab[i] == 0
  Mn.picks[slot] = i
end

function Mn.select_input()
  if btnp(UP, -1) then Mn.sel = (Mn.sel - 2) % 7 + 1; Snd.play("moveup") end
  if btnp(DOWN, -1) then Mn.sel = Mn.sel % 7 + 1; Snd.play("movedown") end
  local s = Mn.sel
  if s >= 2 and s <= 6 then
    local d = (btnp(RIGHT, -1) and 1 or 0) - (btnp(LEFT, -1) and 1 or 0)
    if d ~= 0 then shift_pick(s - 1, d); Snd.play(d > 0 and "movedown" or "moveup") end
  end
  if btnp(A, -1) and s == 1 then Mn.picks = Mn.random_picks(); Snd.play("select") end
  if btnp(START, -1) or (btnp(A, -1) and s == 7) then Snd.play("select"); return true end
end

function Hud.select()
  local y0, dy = SHORT and 2 or MY + 18, SHORT and 12 or 14
  box(CX - 100, y0, 200, SHORT and VH - 4 or 150)
  Gx.text_c(TX.SelWeap, CX, y0 + (SHORT and 6 or 8))
  local r0 = y0 + (SHORT and 20 or 26)
  row(CX - 88, r0, TX.Randomize, "", Mn.sel == 1, 176)
  for i = 1, 5 do row(CX - 88, r0 + i * dy, WP[Mn.picks[i]].name, "", Mn.sel == i + 1, 176) end
  row(CX - 88, r0 + 6 * dy, TX.Done, "", Mn.sel == 7, 176)
  local d = Mn.sel >= 2 and Mn.sel <= 6 and WP[Mn.picks[Mn.sel - 1]]
  if d then
    local t1 = "AMMO " .. d.ammo .. "   LOAD " .. reload_ticks(d)
    local t2 = "HIT " .. d.hitDamage .. "   BLAST " .. (d.expl and d.expl.damage or 0)
    Gx.text_c(t1, CX, r0 + 7 * dy); Gx.text_c(t2, CX, r0 + 7 * dy + 11)
  end
  Gx.text(Opt.level == 0 and TX.LevelRandom or "Level: " .. Opt.level, 2, VH + 3)
  Gx.text(MODES[Opt.mode], SW // 2 + 50, VH + 3)
end

function Hud.over()
  local p, e = Gm.worms[1], Gm.worms[2]
  local y0 = SHORT and (VH - 90) // 2 or MY + 70
  box(CX - 100, y0, 200, 90)
  local msg = Gm.winner == 1 and "YOU WIN" or (Gm.winner == 2 and "YOU LOSE" or "DRAW")
  Gx.text_c(msg, CX, y0 + 12)
  Gx.text_c(TX.Kills .. "you " .. p.kills .. "  cpu " .. e.kills, CX, y0 + 30)
  if Opt.mode == 2 or Opt.mode == 3 then Gx.text_c(Hud.clock(p.timer) .. " : " .. Hud.clock(e.timer), CX, y0 + 44)
  else Gx.text_c(TX.Lives .. p.lives .. " : " .. e.lives, CX, y0 + 44) end
  if (Gm.frame // 15) % 2 == 0 then Gx.text_c("PRESS START", CX, y0 + 68) end
end
end
