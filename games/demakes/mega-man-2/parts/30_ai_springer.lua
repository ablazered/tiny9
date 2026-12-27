E.AI[0x46] = function(e)
  if e.parent == 0 then
    local dir = e.flags & 0x40 ~= 0 and 8 or -8
    local flip = E.tile(e.x + dir, e.y + 9) == 0 or E.tile(e.x + dir, e.y) ~= 0
    if flip then e.flags = e.flags ~ 0x40 end
    e.xv = 0x41 / 256
    if abs(E.py - e.y) < 5 then
      e.xv = 2
      local fl = e.flags
      local dx = E.face_player(e)
      e.flags = fl
      if dx < 0x11 then
        e.anim, e.y, e.state = 1, e.y - 8, 0x70
        e.flags = e.flags & 0xF7
        e.parent = e.parent + 1
        goto springing
      end
    end
    e.anim, e.hb = 0, 7
    E.apply(e)
    do return end
  end
  ::springing::
  if e.anim == 5 then e.anim = 1 end
  e.hb = 9
  e.state = e.state - 1
  if e.state == 0 then
    e.parent = e.parent - 1
    e.anim = 0
    e.y = e.y + 8
  end
  E.apply_alt(e)
end
