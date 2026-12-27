local air = E.air

E.AI[0x3D] = function(e, slot)
  local par = E.ent[e.parent]
  if not par or par.flags & 0x80 == 0 or par.type ~= 0x3E then E.free(slot) return end
  e.y = par.y - 0x14
  e.x = par.x
  E.face_player(e)
  e.state = (e.state + 1) & 255
  if e.state == 0x9D then
    local _, b = E.spawn(0x3F, e.x, e.y, slot)
    if b then b.parent = 0 end
    e.anim, e.frame, e.state = 3, 0, 0
  end
  if e.anim == 2 then e.anim = 0 end
  E.apply(e)
end

local C_YS = {[0] = 0x00, 0xCE, 0xA4, 0x87, 0x75, 0x87, 0xA4, 0xCE, 0x00, 0x32, 0x5C, 0x79, 0x8B, 0x79, 0x5C, 0x32}
local C_YH = {[0] = 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}
local C_XS = {[0] = 0x8B, 0x79, 0x5C, 0x32, 0x00, 0x32, 0x5C, 0x79, 0x8B, 0x79, 0x5C, 0x32, 0x00, 0x32, 0x5C, 0x79}
local C_F  = {[0] = 0x80, 0x80, 0x80, 0x80, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0x80, 0x80, 0x80, 0x80}
E.AI[0x3E] = function(e, slot)
  e.plat_height = 0x18
  if air.sub(e.xv) | air.sub(e.yv) == 0 then
    local i, c = E.spawn(0x3D, e.x, e.y, slot)
    if c then
      c.parent = slot
      c.y = e.y - 0x14
    end
  end
  if e.state == 0 then
    local y = e.parent & 15
    e.parent = y + 1
    e.yv = air.s8(C_YH[y]) + C_YS[y] / 256
    e.xv = air.setsub(e.xv, C_XS[y])
    e.flags = C_F[y]
    e.state = 0x2A
  end
  e.state = (e.state - 1) & 255
  if E.apply(e) then e.plat_height = 0 end
  e.plat_y = e.y - 8
end

local PAL = {[0] = 0x0F, 0x21, 0x21, 0x21, 0x0F, 0x31, 0x35, 0x21, 0x0F, 0x30, 0x25, 0x10, 0x0F, 0x30, 0x15, 0x0F}
local PAL_IDX = {[0] = 0x08, 0x0C}
local function set_palette(x, y)
  for k = 0, 3 do
    local v = PAL[y + k]
    E.pal.ram[x + k] = v
    for o = 0, 0x30, 0x10 do E.pal.anim[x + k + o] = v end
  end
end
local H_FLAGS = {[0] = 0xC3, 0x83}
local H_DX = {[0] = 29, -29}

E.AI[0x40] = function(e, slot)
  local dx = E.face_player(e)
  local pi = PAL_IDX[e.type - 0x40]
  local fire = true
  if e.flags & 0x20 ~= 0 then
    local active = true
    if E.pal.ram[pi + 2] == 0x15 then
      e.xv = air.setsub(e.xv, 4)
    elseif dx >= 0x60 then
      active = false
    end
    if active then e.flags = 0x82 end
    fire = active
  end
  if fire then
    if air.sub(e.xv) < 4 then
      if e.state & 3 == 0 then
        e.state = 0
        local s = air.sub(e.xv)
        e.xv = air.setsub(e.xv, (s + 1) & 255)
        set_palette(pi, s * 4)
      end
    else
      if dx < 0x28 and e.state & 0x3F == 0 and not air.count_check(0x45, 3) then
        local _, c = E.spawn(0x45, e.x, e.y, slot)
        if c then
          local x = air.whole(e.xv) & 1
          c.parent = 0
          c.flags = H_FLAGS[x]
          c.y = c.y + 3
          c.x = c.x + H_DX[x]
          c.state = 0x3F
          e.xv = air.setsub(((air.whole(e.xv) + 1) & 255), air.sub(e.xv))
        end
      end
      if e.yv == 0 then
        for t = 1, 0, -1 do
          local _, h = E.spawn(0x44, e.x, e.y, slot)
          if not h then break end
          h.parent = 0
          h.y = h.y - 0x25
          h.x = h.x + H_DX[t]
          h.state = 0x78
        end
        e.yv = 1 + 0x48 / 256
      end
      e.yv = e.yv - 1 / 256
    end
  end
  e.state = (e.state + 1) & 255
  E.apply_alt(e)
end
E.AI[0x41] = E.AI[0x40]

E.child_hp = E.child_hp or {}
E.AI[0x42] = function(e, slot)
  if e.rec then e.rec.armed = false end
  E.child_hp[e.parent] = 0
  set_palette(PAL_IDX[e.type - 0x42], 0)
  E.free(slot)
end
E.AI[0x43] = E.AI[0x42]

E.AI[0x44] = function(e, slot)
  if e.state == 0 then
    if e.parent < 1 then
      e.state, e.yv = 0x3E, 0
      e.parent = e.parent + 1
    elseif e.parent == 1 then
      e.yv = -2 + 0xC0 / 256
      e.state = 0x0B
      e.parent = e.parent + 1
    else
      E.free(slot)
      return
    end
  end
  e.state = (e.state - 1) & 255
  E.apply(e)
end

local function telly(e)
  if e.state == 0 then
    air.calc(e, 0x42, 0x00)
    e.state = 0x10
  end
  e.state = (e.state - 1) & 255
  E.apply(e)
end

E.AI[0x45] = function(e)
  if e.parent == 2 then telly(e) return end
  if e.state == 0 then
    if e.parent ~= 0 then e.parent = e.parent + 1 return end
    e.state = 0x1A
    e.xv = 0
    e.yv = 3 + 0x33 / 256
    e.parent = e.parent + 1
  end
  e.state = (e.state - 1) & 255
  E.apply(e)
end
