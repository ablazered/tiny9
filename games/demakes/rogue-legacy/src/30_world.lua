solid = array(MAP_W * MAP_H, "u8")
function build_world()
  for ty = 0, MAP_H - 1 do
    local row = MAP[ty + 1]
    for tx = 0, MAP_W - 1 do solid[ty * MAP_W + tx] = sub(row, tx + 1, tx + 1) == "#" and 1 or 0 end
  end
  -- tiles: 1 brick face (touches open space), 2 deep stone (inside the walls)
  sheet(1, 60, 20, 20, 20)       -- map() does not draw tile 0. Sheet 0 holds the sprites.
  target(1) cls(0)
  local x0 = 20
  rectfill(x0, 0, x0 + 19, 19, 7)
  for y = 0, 19, 5 do line(x0, y, x0 + 19, y, 0) end
  for r = 0, 3 do
    local o = (r % 2) * 5 + 2
    for x = o, 19, 10 do line(x0 + x, r * 5 + 1, x0 + x, r * 5 + 4, 0) end
  end
  rectfill(40, 0, 59, 19, 7)
  target()
  sheet(0)
  map_size(MAP_W, MAP_H)
  for ty = 0, MAP_H - 1 do
    for tx = 0, MAP_W - 1 do
      if solid[ty * MAP_W + tx] ~= 0 then
        local face = false
        for d = -1, 1, 2 do
          if not is_solid(tx + d, ty) or not is_solid(tx, ty + d) then face = true end
        end
        mset(tx, ty, face and 1 or 2)
      end
    end
  end
end
function is_solid(tx, ty)
  if tx < 0 or ty < 0 or tx >= MAP_W or ty >= MAP_H then return true end
  return solid[ty * MAP_W + tx] ~= 0
end
-- gridbox is not used here because it rounds the box down to whole pixels.
function box_hits(x, y, w, h)
  for ty = flr(y / T), flr((y + h - 0.001) / T) do
    for tx = flr(x / T), flr((x + w - 0.001) / T) do
      if is_solid(tx, ty) then return true end
    end
  end
  return false
end
function move_body(b, dx, dy)
  local x, y, hx, hy = gridmove(solid, MAP_W, b.x, b.y, b.w, b.h, dx, dy, T, -1, nil, true)
  -- A free move adds dx and dy directly. gridmove truncates positions to 1/65536 px, and that error adds up over a long walk.
  b.x = hx == 0 and b.x + dx or x
  b.y = hy == 0 and b.y + dy or y
  return hx ~= 0, hy ~= 0
end
function floor_below(b, reach)
  local feet = b.y + b.h
  local ty = flr((feet + reach) / T)
  if ty * T < feet - 0.001 then return nil end
  for tx = flr(b.x / T), flr((b.x + b.w - 0.001) / T) do
    if is_solid(tx, ty) and not is_solid(tx, ty - 1) then return ty * T end
  end
  return nil
end

function room_at(x, y)
  for i, r in ipairs(ROOMS) do
    if x >= r[1] * T and x < (r[1] + r[3]) * T and y >= r[2] * T and y < (r[2] + r[4]) * T then return i end
  end
  return nil
end

cam = {x = 0, y = 0}
function update_camera(px, py, room)
  local sw, sh = width(), height()
  local cx, cy = px, py - 22 * PX
  local r = ROOMS[room]
  local rx, ry, rw, rh = r[1] * T, r[2] * T, r[3] * T, r[4] * T
  if sw < rw then cx = mid(rx + sw / 2, cx, rx + rw - sw / 2) else cx = rx + rw / 2 end
  if sh < rh then cy = mid(ry + sh / 2, cy, ry + rh - sh / 2) else cy = ry + rh / 2 end
  cam.x, cam.y = flr(cx - sw / 2), flr(cy - sh / 2)
end
TORCHES = {}
function place_torches()
  for tx = 3, MAP_W - 3, 9 do
    for ty = 2, MAP_H - 2 do
      if not is_solid(tx, ty) and not is_solid(tx, ty + 1) and is_solid(tx, ty + 2) and not is_solid(tx, ty - 1) then
        add(TORCHES, {tx * T + T / 2, ty * T + 12})
      end
    end
  end
end
DECOR = {}
local function open_box(tx, ty, w, h)
  for y = ty, ty + h - 1 do for x = tx, tx + w - 1 do if is_solid(x, y) then return false end end end
  return true
end
function place_decor()
  local k = 0
  for tx = 2, MAP_W - 4, 6 do
    for ty = 3, MAP_H - 1 do
      if is_solid(tx, ty) and not is_solid(tx, ty - 1) then
        k += 1
        local kind = k % 3
        if kind == 0 and open_box(tx - 1, ty - 4, 3, 4) then add(DECOR, {PILLAR, tx * T + T / 2, ty * T})
        elseif kind == 1 and open_box(tx - 1, ty - 5, 3, 4) then add(DECOR, {WINDOW, tx * T + T / 2, ty * T - 22})
        elseif kind == 2 and open_box(tx, ty - 7, 1, 7) then add(DECOR, {BANNER, tx * T + T / 2, ty * T - 100}) end
      end
    end
  end
end
