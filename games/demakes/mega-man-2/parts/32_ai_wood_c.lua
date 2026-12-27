local fp = E.fp

-- Monking AI. Flag $20 marks the hidden state.
E.AI[0x1D] = function(e)
  local dx = E.face_player(e)
  if e.flags & 0x20 ~= 0 then
    if dx >= 0x50 then E.apply_alt(e) return end
    e.anim, e.frame = 0, 0
    e.flags = e.flags & 0xDF
    e.yv = fp.make(4, (select(2, fp.get(e.yv))))
  end
  if e.anim == 0 then
    e.frame = 0
    if E.vert_coll(e, 7, 1) ~= 0 then
      e.yv = fp.make(0, (select(2, fp.get(e.yv))))
      e.anim = e.anim + 1
    end
  else
    if e.anim == 2 then
      e.y = e.y + 5
      e.anim = 3
    end
    if e.anim < 8 then
      local jump = dx < 0x20
      if not jump then
        e.state = (e.state + 1) & 0xFF
        jump = e.state == 0x7D
      end
      if jump then
        e.y = e.y - 0x20
        e.flags = e.flags | 4
        e.state = 2
        e.anim = 8
        e.frame = 0
      elseif e.anim == 7 then
        e.anim = 3
      end
    else
      local hit = E.vert_coll(e, 8, 0x10)
      e.frame = 0
      if e.anim == 9 then
        if hit ~= 0 then
          e.anim = 8
          e.state = 0x32
          e.xv = 0
        end
      else
        e.state = (e.state - 1) & 0xFF
        if e.state == 0 then
          e.yv = 3 + 0x76 / 256
          e.xv = 1 + 0x7B / 256
          e.anim = 9
        end
      end
    end
  end
  E.apply(e)
end

local function marker_scan(t, e, slot)
  local y = 15
  while true do
    local f = E.find_scan(t, y)
    if not f then break end
    if select(2, fp.get(E.ent[16 + f].xv)) ~= 0 then
      e.flags = e.flags >> 1
      e.hit = 0
      E.ent[slot] = nil
      return true
    end
    y = f - 1
    if y <= 0 then break end
  end
  e.xv = fp.make((fp.get(e.xv)), 1)
  return false
end

E.AI[0x1E] = function(e, slot)
  if select(2, fp.get(e.xv)) == 0 and marker_scan(0x1E, e, slot) then return end
  e.x = E.px
  if e.state == 0 then
    if not E.find_count(0x1F, 1) then
      local _, c = E.spawn_child(0x1F, e, slot)
      if c then
        c.x = c.x + 0x78
        local _, _, y0 = World.band()
        local ry = flr(E.py) - y0
        c.y = ry >= 0x2C and flr(E.py) - 0x2C or y0 + 8
      end
    end
    e.state = 0x1F
  end
  e.state = (e.state - 1) & 0xFF
end

E.AI[0x1F] = function(e)
  if E.vert_coll(e, 8, 0x14) ~= 0 then
    local air = false
    if e.state == 0x13 then
      e.yv = 4 + 0x78 / 256
      e.state = 0
    end
    e.state = (e.state + 1) & 0xFF
    if e.state == 0 then air = true end
    if air then e.anim, e.frame = 2, 3 end
  else
    e.anim, e.frame = 2, 3
  end
  E.apply(e)
end

E.AI[0x20] = function(e, slot)
  local y = E.find_scan(0x1E, 15)
  while y do
    E.kill(16 + y)
    y = E.find_scan(0x1E, y - 1)
  end
  E.kill(slot)
end
