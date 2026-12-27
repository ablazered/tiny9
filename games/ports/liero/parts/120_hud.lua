do
local TX = TCD.TEXTS
local NAMES = { "PLAYER", "CPU" }
Gm.banner_y = { -8, -8 }

local function bar(x, y, w, v, vmax)
  rect_wh(x, y, w, 7)
  rectfill_wh(x + 1, y + 1, clamp((w - 2) * v // vmax, 0, w - 2), 5)
end
Hud.bar = bar

function Hud.clock(t) return (t // 60) .. ":" .. (t % 60 < 10 and "0" or "") .. t % 60 end

function Hud.banner_tick()
  for i, w in ipairs(Gm.worms) do
    if w.hp <= 0 and w.killed == K.DEAD_TICKS then Gm.banner_y[i] = -8 end
  end
  if Gm.tick_n & 1 == 0 then
    for i, w in ipairs(Gm.worms) do
      local y = Gm.banner_y[i]
      if w.killed > 16 then if y < 2 then y = y + 1 end elseif y > -8 then y = y - 1 end
      Gm.banner_y[i] = y
    end
  end
end

local function panel(w, x0)
  local s, d = w.wp[w.cur], Wm.cur(w)
  local y = VH + 2
  color(7)
  bar(x0, y, 52, w.vis and w.hp or 0, K.HEALTH)
  if s.loading == 0 then
    if s.ammo > 0 then bar(x0 + 56, y, 52, s.ammo * 100 // d.ammo, 100) end
  else
    bar(x0 + 56, y, 52, 100 - s.loading * 100 // reload_ticks(d), 100)
    if Gm.tick_n % 20 > 10 and w.vis then Gx.text(TX.Reloading, x0, y + 16) end
  end
  Gx.text4(d.name, x0 + 112, y + 1)
  if Opt.mode == 2 or Opt.mode == 3 then
    local mine = (Opt.mode == 2 and Gm.it == w.id) or (Opt.mode == 3 and Gm.zone.holder == w.id)
    Gx.text(Hud.clock(w.timer) .. (mine and " *" or ""), x0, y + 8)
  else Gx.text(TX.Lives .. w.lives, x0, y + 8) end
  Gx.text(TX.Kills .. w.kills, x0 + 100, y + 8)
end

function Hud.strip()
  color(0); rectfill_wh(0, VH, SW, SH - VH)
  color(7); rectfill(0, VH, SW - 1, VH); rectfill_wh(SW // 2, VH, 1, SH - VH)
  panel(Gm.worms[1], 3)
  panel(Gm.worms[2], SW // 2 + 4)
end

local function banner(msg, y)
  Gx.text(msg, 3, y)
end

function Hud.banners()
  local p, e = Gm.worms[1], Gm.worms[2]
  if not p.vis and p.killed <= 0 and not p.ready then Gx.text_c(TX.PressFire, VW // 2, 40) end
  if Gm.banner_y[2] > -8 and e.hp <= 0 then
    banner(e.killer == 1 and TX.KilledMsg .. NAMES[2] or NAMES[2] .. TX.CommittedSuicideMsg, Gm.banner_y[2])
  elseif Gm.banner_y[1] > -8 and p.hp <= 0 then
    if Opt.mode == 2 and Gm.changed then banner(TX.YoureIt, Gm.banner_y[1])
    else banner(p.killer == 2 and TX.KilledMsg .. NAMES[1] or NAMES[1] .. TX.CommittedSuicideMsg, Gm.banner_y[1]) end
  end
end
end
