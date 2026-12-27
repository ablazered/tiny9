local J = E.joe

local SB = {[0] = 0x04, 0x60, 0x6A, 0xA0, 0x88, 0x12, 0x58, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF, 0x8C, 0x4E, 0x9A, 0xC2, 0xD2,
            0x06, 0x07, 0x07, 0x07, 0x07}
local function shot_vy(i) return J.sv(SB[5 + i], SB[i]) end
local function shot_vx(i) return J.sv(SB[15 + i], SB[10 + i]) end

local function armor_death(e, slot)
  if e.hp ~= 0 then return end
  local _, c = J.child(0x4F, e, slot)
  if c then c.state = 0x7E end
end

E.AI[0x4E] = function(e, slot)
  J.hb0(e)
  if e.parent == 0 then
    if e.state == 0 then
      if e.anim == 2 then
        e.flags = 0x87
        E.face_player(e)
        e.yv = J.sv(0x04, 0x78)
        e.xv = J.sv(0x01, 0xC9)
        e.parent = e.parent + 1
      end
    else
      if e.anim == 0 then e.frame = 0 end
      e.state = (e.state - 1) & 255
    end
    if E.apply_alt(e) then armor_death(e, slot) end
    return
  end
  if e.parent == 1 then
    e.anim = 2
    local falling = e.yv < 0
    local hit = J.horiz(e, 0x0F, 0x1C)
    if falling and hit ~= 0 then
      E.snd(0x21)
      e.anim, e.xv, e.yv, e.frame = 3, 0, 0, 0
      e.flags = e.flags & 0xFB
      e.state = 0x3E
      e.parent = e.parent - 1
      if (flr(E.py) - flr(e.y)) & 255 == 0x10 then
        e.state = 0x12
        e.parent = 2
      end
      e.state = (e.state - 1) & 255
    end
  else
    if e.anim == 0 then e.frame = 0 end
    if e.state == 0 then
      E.snd(0x25)
      E.face_player(e)
      local _, c = J.child(0x35, e, slot)
      local x = slot
      if c then
        x = e.parent
        c.yv, c.xv = shot_vy(x), shot_vx(x)
      end
      if x == 6 then
        e.parent = 0
        e.state = 0x3F
      else
        e.state = 0x12
        e.parent = e.parent + 1
      end
    end
    e.state = (e.state - 1) & 255
  end
  if E.apply(e) then armor_death(e, slot) end
end

E.AI[0x4F] = function(e, slot)
  J.hb0(e)
  E.face_player(e)
  e.frame = 0
  J.horiz(e, 0x0B, 0x0C)
  local skip = false
  if e.anim == 0 then
    if e.state ~= 0 then skip = true
    else
      e.anim = 1
      e.state = 0x1F
      e.flags = e.flags & 0xF7
    end
  end
  if not skip and e.state == 0 then
    E.snd(0x25)
    local _, c = J.child(0x35, e, slot)
    if c then c.xv = J.sv(0x02, flr(c.xv * 256) & 255) end
    e.parent = e.parent + 1
    if e.parent == 3 then
      e.parent, e.anim = 0, 0
      e.state = 0x7E
      e.flags = e.flags | 8                                        -- Flag bit 8 raises the shield.
    else
      e.state = 0x1F
    end
  end
  e.state = (e.state - 1) & 255
  E.apply(e)
end

E.AI[0x50] = function(e, slot)
  J.hb0(e)
  if e.state == 0 then
    e.state = 0x20
    if not J.count(0x51, 3) then
      if E.face_player(e) < 0x48 then
        local _, c = J.child(0x51, e, slot)
        if c then
          c.y = c.y - 0x0C
          c.state = 0x1F
        end
      end
    end
  end
  e.state = (e.state - 1) & 255
  E.apply_alt(e)
end

E.AI[0x51] = function(e, slot)
  J.hb0(e)
  local anim_fix = false
  if e.parent == 0 then
    e.state = (e.state - 1) & 255
    if e.state == 0 then
      e.flags = 0x87
      local d = E.face_player(e) - (J.rng() & 0x1F)
      if d < 0 then d = 0 end
      d = flr(d) & 255
      e.xv = ((d >> 5) & 7) + ((d << 3) & 255) / 256
      e.yv = 4 + (e.yv - flr(e.yv))
      e.parent = e.parent + 1
    end
    anim_fix = true
  elseif e.parent < 2 then
    local falling = e.yv < 0
    local hit = J.horiz(e, 0x05, 0x08)
    if falling and hit ~= 0 then
      e.state = 0x5D
      e.parent = e.parent + 1
    else
      anim_fix = true
    end
  end
  if anim_fix then
    if e.anim == 0x0A then e.anim = 6 end
    E.apply(e)
    return
  end
  if e.state ~= 0 then
    e.state = e.state - 1
    if e.anim == 0x0A then e.anim = 6 end
  end
  E.apply_alt(e)
end
