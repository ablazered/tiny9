DT = 1 / 60
PX = 1 / 3
K = DT * PX
T = 20
DEBUG_HITBOX = 0            -- 1 draws hurtboxes (thin) and active hitboxes (thick) on top of the game

-- The outline is part of the sprite image because sprite_outline draws each sprite five times.
function outlined(rows)
  local w, h, out, N = #rows[1], #rows, {}, {}
  local function row(y) return rows[y] and "." .. rows[y] .. "." or string.rep(".", w + 2) end
  for y = -1, h + 2 do N[y] = {string.byte(row(y):gsub("[^#]#", "\1#"):gsub("#[^#]", "#\1"), 1, -1)} end
  for y = 0, h + 1 do
    local a, n, c, b = N[y - 1], N[y], N[y + 1], {string.byte(row(y), 1, -1)}
    for x = 1, w + 2 do if b[x] == 46 and (n[x] == 1 or a[x] == 35 or a[x] == 1 or c[x] == 35 or c[x] == 1) then b[x] = 111 end end
    out[y + 1] = string.char(table.unpack(b))
  end
  return out
end
function swapped(rows)
  local o = {}
  for r in all(rows) do add(o, (r:gsub("#", "\1"):gsub("o", "#"):gsub("\1", "o"))) end
  return o
end
function mkframe(rows, ax, ay)
  local r = outlined(rows)
  return {img = sprite(r), flash = sprite(swapped(r)), w = #r[1], h = #r, ax = (ax or #rows[1] / 2) + 1, ay = (ay or #rows) + 1}
end
function drawf(f, x, y, flip, flash)
  local img = flash and f.flash or f.img
  if flip then spr(img, flr(x - (f.w - f.ax)), flr(y - f.ay), true) else spr(img, flr(x - f.ax), flr(y - f.ay)) end
end
function overlap(a, b) return rect_hit(a.x, a.y, a.w, a.h, b.x, b.y, b.w, b.h) end
function sgn0(v) return v > 0 and 1 or v < 0 and -1 or 0 end
function vary(f) return f * (0.94 + rnd(0.12)) end
