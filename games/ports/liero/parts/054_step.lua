do
-- The tick order of sobjects, wobjects and nobjects follows OpenLiero Game::processFrame.
Ob.rwl, Ob.rnl = {}, {}                                -- Shots and particles in flight that blasts push. Ob.explode visits only these.

local function compact(l, field)
  local n, r = 0, {}
  for i = 1, #l do
    local o = l[i]
    if not o.dead then
      n = n + 1; l[n] = o
      if field and (o.d or o.t)[field] then r[#r + 1] = o end
    end
  end
  for i = #l, n + 1, -1 do l[i] = nil end
  return r
end

Ob.steps = 0
function Ob.step()
  Ob.steps = Ob.steps + 1
  local wo, no, so = Gm.wo, Gm.no, Gm.so
  for i = 1, #so do Ob.so_process(so[i]) end
  for i = 1, #wo do if not wo[i].dead then Ob.wo_process(wo[i]) end end
  for i = 1, #no do if not no[i].dead then Ob.no_process(no[i]) end end
  Ob.rwl, Ob.rnl = compact(wo, "affectByExplosions"), compact(no, "affectByExplosions")
  compact(so)
end

function Ob.clear()
  Ob.rwl, Ob.rnl = {}, {}
  for _, l in ipairs({ Gm.wo, Gm.no, Gm.so }) do for i = #l, 1, -1 do l[i] = nil end end
end
end
