-- Background changes during play, drawn over the stage tiles: Friender, Picopico-kun holes, Quick Man dark rooms, boss doors.
-- API: E.bg_reset(), E.bg_update() once per update, E.draw_bgparts(cam_x), E.draw_dark(x0, x1, y0, y1), E.doors (World.door)
local HOLES = {}                                       -- {x, y} in world px
local pic = {}
local function picture(name, size, x, y)
  local n = size * size // 8
  if not pic[name] then local d = data(name .. ".pic") pic[name] = {d:sub(1, n), d:sub(n + 1, 2 * n)} end
  color(7)
  local m = drawmode("paper")
  blit(pic[name][2], size, size, x, y, 0)
  drawmode(m)
  blit(pic[name][1], size, size, x, y, 0)
end

function E.bg_update()
  local a = E.attr
  if a.count & 0x80 == 0 then return end
  local _, _, y0 = World.band()
  for k = 1, a.count & 0x7F do
    local ad = (a.hi[k] & 3) << 8 | a.lo[k]
    add(HOLES, {x = flr(E.px / 256) * 256 + (ad & 31) * 8, y = y0 + (ad >> 5) * 8})
  end
  a.count = 0
end

function E.draw_bgparts(cam_x)
  for _, h in ipairs(HOLES) do picture("pico", 16, h.x - cam_x, h.y) end
  for i = 16, 31 do
    local e = E.ent[i]
    if e and e.type == 0x1C and e.bg and e.state ~= 0xFF then
      picture("friender", 64, e.bg.x0 - cam_x, e.bg.y0)
    end
  end
end

local SHADE = {[0] = 0, 0x5A5A, 0x5000, 0xFFFF, 0x5000, 0x5A5A, 0}
function E.draw_dark(x0, x1, y0, y1)
  local s = E.dark and SHADE[E.dark.step] or 0
  if s == 0 then return end
  color(7)
  if s ~= 0xFFFF then fillp(s) end
  rectfill(x0, y0, x1, y1, 7)
  fillp()
end

local FIRST = {[0] = 0x15, 0x13, 0x15, 0x13, 0x15, 0x11, 0x13, 0x11, 0x00, 0x00, 0x26, 0x25, 0x00, 0x1E}
local LAST = {[0] = 0x17, 0x15, 0x17, 0x15, 0x17, 0x13, 0x15, 0x13, 0x00, 0x27, 0x27, 0x26, 0x00, 0x1F}
local TOP = {[0] = 0x60, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x80}
local OLD = {}
local art
E.door_frames = 25
local function put(tx, ty, n) add(OLD, {tx, ty, mget(tx, ty)}) mset(tx, ty, n) end

local function has_door(r)
  local s = E.stage
  local sc = r.first + (r.x1 - r.x0) // 256 - 1
  return FIRST[s] ~= 0 and sc >= FIRST[s]
end
function World.door(r, t)                              -- t is the frame of the door opening, starting at 0.
  if t >= E.door_frames or not has_door(r) then return false end
  mapsel(0)
  local tx, ty = r.x1 // 16 - 1, (r.y0 + TOP[E.stage]) // 16
  if t == 0 then
    art = {}
    for k = 0, 3 do art[k] = mget(tx, ty + k) end
  end
  if t % 8 == 0 then
    E.snd(0x34)
    local k = 3 - t // 8
    put(tx, ty + k, mget(tx - 1, ty + k))
  end
  return true
end
function World.close_door(from, r, t)
  if t >= E.door_frames or not has_door(from) or not art then return false end
  if E.stage >= 8 and E.stage ~= 11 and r.first >= LAST[E.stage] then return false end
  mapsel(0)
  if t % 8 == 0 then
    E.snd(0x34)
    local k = t // 8
    put(r.x0 // 16, (r.y0 + TOP[E.stage]) // 16 + k, art[k])
  end
  return true
end

function E.bg_reset()
  HOLES = {}
  E.dark, E.attr.count = nil, 0
  mapsel(0)
  for i = #OLD, 1, -1 do mset(OLD[i][1], OLD[i][2], OLD[i][3]) end
  OLD, art = {}, nil
end
