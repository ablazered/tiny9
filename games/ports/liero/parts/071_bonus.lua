do
-- Bonus crates (OpenLiero bonus.cpp, Game::createBonus, Worm::process): frame 0 is a weapon, frame 1 is health.
Bn.list = {}

function Bn.clear() for i = #Bn.list, 1, -1 do Bn.list[i] = nil end; Bn.tries = nil end

local TRIES_PER_TICK, MAX_TRIES = 100, 50000

function Bn.create()                                   -- Continues the search for a free place. Returns true when the search is over.
  for _ = 1, TRIES_PER_TICK do
    Bn.tries = Bn.tries + 1
    local x, y = rndi(TCK.BonusSpawnRectW), rndi(TCK.BonusSpawnRectH)
    if not M.any_solid(x - 2, y - 2, x + 3, y + 3) then
      local frame = rndi(2)
      local b = { x = itof(x), y = itof(y), vy = 0, frame = frame, timer = rndi(TCD.BONUS[frame + 1].timerV) + TCD.BONUS[frame + 1].timer }
      if frame == 0 then
        repeat b.weapon = WPTC[rndi(#WP) + 1] until Opt.wtab[b.weapon] ~= 2
      end
      Bn.list[#Bn.list + 1] = b
      Ob.explode(SO.teleport_flash, x, y, 0)
      return true
    end
    if Bn.tries >= MAX_TRIES then return true end
  end
end

function Bn.process()
  for i = #Bn.list, 1, -1 do
    local b = Bn.list[i]
    b.y = b.y + b.vy
    local ix = ftoi(b.x)
    if not M.solid(ix, ftoi(b.y) + 1) then b.vy = b.vy + TCK.BonusGravity end
    local ny = ftoi(b.y + b.vy)
    if ny < 0 or ny >= LH - 1 or M.solid(ix, ny) then
      b.vy = td(-(b.vy * TCK.BonusBounceMul), TCK.BonusBounceDiv)
      if iabs(b.vy) < 100 then b.vy = 0 end
    end
    b.timer = b.timer - 1
    if b.timer <= 0 then
      table.remove(Bn.list, i)
      Ob.explode(SO[TCD.BONUS[b.frame + 1].sobj], ix, ftoi(b.y), 1)
    end
  end
end

function Bn.step()
  if Bn.tries then
    if Bn.create() then Bn.tries = nil end
  elseif Opt.bonuses > 0 and rndi(TCK.BonusDropChance) == 0 and #Bn.list < Opt.bonuses then
    Bn.tries = 0
    if Bn.create() then Bn.tries = nil end
  end
end

function Bn.pickup(w)
  local wx, wy = ftoi(w.x), ftoi(w.y)
  for i = #Bn.list, 1, -1 do
    local b = Bn.list[i]
    local bx, by = ftoi(b.x), ftoi(b.y)
    if wx + 5 > bx and wx - 5 < bx and wy + 5 > by and wy - 5 < by then
      if b.frame == 1 then
        if w.hp < K.HEALTH then
          table.remove(Bn.list, i)
          Wm.heal(w, (rndi(TCK.BonusHealthVar) + TCK.BonusMinHealth) * K.HEALTH // 100)
        end
      elseif rndi(TCK.BonusExplodeRisk) > 1 then
        local s = w.wp[w.cur]
        w.cone = 0
        s.id, s.ammo, s.loading = b.weapon, WP[b.weapon].ammo, 0
        Snd.play("reloaded")
        table.remove(Bn.list, i)
      else
        table.remove(Bn.list, i)
        Ob.explode(SO.large_explosion, bx, by, w.id)
      end
    end
  end
end
end
