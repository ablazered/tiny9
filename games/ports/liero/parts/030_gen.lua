-- Random level after OpenLiero Level::generateRandom (level.cpp). The stone shapes are the TC sprites. The shaded dirt pattern and its decorations (generateDirtPattern) are not made.
local Gen = {}

local function no_rock(x, y, size)
  return not M.any_rock(x, y, x + size + 1, y + size + 1)
end

local function build()                                 -- Yielding keeps each frame within the VM budget.
  local n = 0
  for _ = 1, rndi(50) + 5 do
    local cx, cy, dx, dy = rndi(LW) - 8, rndi(LH) - 8, rndi(11) - 5, rndi(5) - 2
    for _ = 1, rndi(12) do
      local k = rndi(5)
      for _ = 1, k do
        cx, cy = cx + dx, cy + dy; M.effect(1, cx + 7, cy + 7)
        n = n + 1
        if n % 60 == 0 then coroutine.yield() end
      end
      cx, cy = cx - (k + 1) * dx + rndi(7) - 3, cy - (k + 1) * dy + rndi(15) - 7
    end
  end
  coroutine.yield()
  for _ = 1, rndi(15) + 5 do
    local cx, cy
    repeat
      cx = rndi(LW) - 16
      cy = rndi(4) == 0 and LH - 1 - rndi(20) or rndi(LH) - 16
    until no_rock(cx, cy, 32)
    local s = TCD.STONETAB[rndi(3) + 1]
    M.stone_sprite(s[1], cx, cy); M.stone_sprite(s[2], cx + 16, cy)
    M.stone_sprite(s[3], cx, cy + 16); M.stone_sprite(s[4], cx + 16, cy + 16)
  end
  coroutine.yield()
  for _ = 1, rndi(25) + 5 do
    local cx, cy
    repeat
      cx = rndi(LW) - 8
      cy = rndi(5) == 0 and LH - 1 - rndi(13) or rndi(LH) - 8
    until no_rock(cx, cy, 15)
    M.stone_sprite(rndi(6) + 3, cx, cy)
  end
end

function Gen.start() M.clear(); Gen.co = coroutine.create(build) end
function Gen.pump()
  if not Gen.co then return true end
  local ok, err = coroutine.resume(Gen.co)
  if not ok then error(err) end
  if coroutine.status(Gen.co) == "dead" then Gen.co = nil; return true end
  return false
end
function Gen.level() Gen.start(); while not Gen.pump() do end end
