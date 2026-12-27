RNGS = {s = 0x2B42F}
function grnd(n)
  RNGS.s = (RNGS.s * 1103515245 + 12345) & 0x7FFFFFFF
  return ((RNGS.s >> 8) & 0xFFFFF) / 1048576 * (n or 1)
end

World = {rooms = {}, cur = 1, cx = 0, cy = 0, tr = nil, on_arrive = nil}

function World.load(name)
  local b = data(name .. ".rooms")
  local n = b:byte(1)
  local rs = {}
  for i = 0, n - 1 do
    local o = 2 + i * 8
    local first, last, f = b:byte(o + 1), b:byte(o + 2), b:byte(o + 3)
    local gx, gy = b:byte(o + 4) + b:byte(o + 5) * 256, b:byte(o + 6) + b:byte(o + 7) * 256
    local x0 = gx * 256
    rs[i + 1] = {x0 = x0, x1 = x0 + (last - first + 1) * 256, y0 = gy * 240, y1 = gy * 240 + 240, f = f, first = first}
  end
  World.rooms, World.tr = rs, nil
end

function World.room_at(x, y)
  for i, r in ipairs(World.rooms) do
    if x >= r.x0 and x < r.x1 and y >= r.y0 and y < r.y1 then return i end
  end
  return 1
end

function World.screen_at(x, y)
  local r = World.rooms[World.room_at(x, y)]
  return (r.first or 0) + flr((x - r.x0) / 256)
end

function World.cam_x(r, pcx)
  local vw = width()
  local w = r.x1 - r.x0
  if w <= vw then return r.x0 - (vw - w) / 2 end
  return mid(r.x0, flr(pcx - vw / 2), r.x1 - vw)
end

function World.cam_y(r, pcy, cur)
  local vh = height()
  if vh >= 240 then return r.y0 - (vh - 240) // 2 end
  local cy = cur or (pcy - vh / 2)
  local m = vh // 3
  if pcy - cy < m then cy = pcy - m elseif pcy - cy > vh - m then cy = pcy - (vh - m) end
  return mid(r.y0, flr(cy), r.y1 - vh)
end

function World.set(i, p)
  World.cur, World.tr = i, nil
  local r = World.rooms[i]
  World.cx, World.cy = World.cam_x(r, p.x + p.w / 2), World.cam_y(r, p.y + p.h / 2)
end

function World.busy() return World.tr ~= nil end

local function begin(kind, to, p)
  if World.on_leave then World.on_leave() end
  local r, t = World.rooms[World.cur], World.rooms[to]
  local n = kind == "h" and 63 or 60
  local px = kind == "h" and t.x0 + 20 or p.x + p.w / 2
  World.tr = {kind = kind, to = to, t = 0, n = n, cx0 = World.cx, cy0 = World.cy,
              cx1 = World.cam_x(t, px), cy1 = World.cam_y(t, p.y + p.h / 2 + (kind == "d" and 15 or kind == "u" and -15 or 0)), dir = kind == "d" and 1 or -1, open = kind == "h" and World.door and 0 or nil}
end

function World.update(p, climbing)
  local r = World.rooms[World.cur]
  local tr = World.tr
  if tr then
    if tr.open then
      if World.door(r, tr.open) then tr.open = tr.open + 1 return end
      tr.open = nil
    elseif tr.close then
      if World.close_door(World.rooms[World.cur - 1], r, tr.close) then tr.close = tr.close + 1 return end
      World.tr = nil
      if World.on_arrive then World.on_arrive(World.cur) end
      return
    end
    tr.t = tr.t + 1
    local k = tr.t / tr.n
    World.cx = tr.cx0 + (tr.cx1 - tr.cx0) * k
    if tr.kind == "h" then
      World.cy = tr.cy0 + (tr.cy1 - tr.cy0) * k
      p.x = p.x + 0.75
    else
      World.cy = tr.cy0 + (tr.cy1 - tr.cy0) * k
      p.y = p.y + 0.25 * tr.dir
    end
    if tr.t >= tr.n then
      World.cur = tr.to
      World.cx, World.cy = tr.cx1, tr.cy1
      if tr.kind == "h" and World.door then tr.close = 0 return World.update(p, climbing) end
      World.tr = nil
      if World.on_arrive then World.on_arrive(World.cur) end
    end
    return
  end
  local pcx, pcy = p.x + p.w / 2, p.y + p.h / 2
  p.x = max(p.x, r.x0)
  if r.f & 0x20 == 0 then p.x = min(p.x, r.x1 - p.w) end
  local nxt, prv = World.rooms[World.cur + 1], World.rooms[World.cur - 1]
  local on_last = pcx >= r.x1 - 256
  local on_first = pcx < r.x0 + 256
  if r.f & 0x20 ~= 0 and (pcx >= r.x1 - 20 or p.door) and nxt then
    begin("h", World.cur + 1, p)
  elseif nxt and on_last and r.f & 0x40 ~= 0 and pcy >= r.y0 + 232 then
    begin("d", World.cur + 1, p)
  elseif nxt and on_last and r.f & 0x80 ~= 0 and climbing and pcy < r.y0 + 4 then
    begin("u", World.cur + 1, p)
  elseif prv and on_first and prv.f & 0x40 ~= 0 and climbing and pcy < r.y0 + 4 then
    begin("u", World.cur - 1, p)
  elseif prv and on_first and prv.f & 0x80 ~= 0 and pcy >= r.y0 + 232 then
    begin("d", World.cur - 1, p)
  elseif pcy >= r.y0 + 232 then
    return true
  end
  if not World.tr then
    World.cx, World.cy = World.cam_x(r, pcx), World.cam_y(r, pcy, World.cy)
  end
end

-- Collision lookups cover only the current room. The area below the screen is empty. Positions above the screen clamp to row 0.
function World.band() local r = World.rooms[World.cur] return r.x0, r.x1, r.y0, r.y1 end
