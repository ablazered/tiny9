local CONN = { "010100000", "101010000", "010001000", "100010100", "010101010", "001010001", "000100010", "000010101", "000001010" }
local rdes = {}
for i = 0, MAXROOMS - 1 do
  rdes[i] = { conn = {}, isconn = {}, ingraph = false }
  for j = 0, MAXROOMS - 1 do rdes[i].conn[j] = CONN[i + 1]:sub(j + 1, j + 1) == "1" end
end
function do_passages()
  local r1, r2
  local i1, i2
  for i = 0, MAXROOMS - 1 do
    for j = 0, MAXROOMS - 1 do rdes[i].isconn[j] = false end
    rdes[i].ingraph = false
  end
  local roomcount = 1
  i1 = rnd(MAXROOMS)
  rdes[i1].ingraph = true
  repeat
    r1 = rdes[i1]
    local j = 0
    for i = 0, MAXROOMS - 1 do
      if r1.conn[i] and not rdes[i].ingraph then
        j = j + 1
        if rnd(j) == 0 then i2 = i end
      end
    end
    if j == 0 then
      repeat i1 = rnd(MAXROOMS) until rdes[i1].ingraph
    else
      rdes[i2].ingraph = true
      conn(i1, i2)
      r1.isconn[i2] = true
      rdes[i2].isconn[i1] = true
      roomcount = roomcount + 1
    end
  until roomcount >= MAXROOMS
  roomcount = rnd(5)
  while roomcount > 0 do
    i1 = rnd(MAXROOMS)
    r1 = rdes[i1]
    local j = 0
    for i = 0, MAXROOMS - 1 do
      if r1.conn[i] and not r1.isconn[i] then
        j = j + 1
        if rnd(j) == 0 then i2 = i end
      end
    end
    if j ~= 0 then
      conn(i1, i2)
      r1.isconn[i2] = true
      rdes[i2].isconn[i1] = true
    end
    roomcount = roomcount - 1
  end
  passnum()
end
function conn(r1, r2)
  local rm, direc, rpf, rpt, rmt
  local distance, turn_distance = 0, 0
  local del, turn_delta, spos, epos = { x = 0, y = 0 }, { x = 0, y = 0 }, { x = 0, y = 0 }, { x = 0, y = 0 }
  if r1 < r2 then
    rm = r1
    if r1 + 1 == r2 then direc = 114 else direc = 100 end        -- ASCII codes of 'r' and 'd'
  else
    rm = r2
    if r2 + 1 == r1 then direc = 114 else direc = 100 end
  end
  rpf = rooms[rm]
  if direc == 100 then
    rmt = rm + 3
    rpt = rooms[rmt]
    del.x = 0; del.y = 1
    spos.x = rpf.r_pos.x; spos.y = rpf.r_pos.y
    epos.x = rpt.r_pos.x; epos.y = rpt.r_pos.y
    if (rpf.r_flags & ISGONE) == 0 then
      repeat
        spos.x = rpf.r_pos.x + rnd(rpf.r_max.x - 2) + 1
        spos.y = rpf.r_pos.y + rpf.r_max.y - 1
      until not ((rpf.r_flags & ISMAZE) ~= 0 and (flat(spos.y, spos.x) & F_PASS) == 0)
    end
    if (rpt.r_flags & ISGONE) == 0 then
      repeat
        epos.x = rpt.r_pos.x + rnd(rpt.r_max.x - 2) + 1
      until not ((rpt.r_flags & ISMAZE) ~= 0 and (flat(epos.y, epos.x) & F_PASS) == 0)
    end
    distance = abs(spos.y - epos.y) - 1
    turn_delta.y = 0
    turn_delta.x = (spos.x < epos.x) and 1 or -1
    turn_distance = abs(spos.x - epos.x)
  else
    rmt = rm + 1
    rpt = rooms[rmt]
    del.x = 1; del.y = 0
    spos.x = rpf.r_pos.x; spos.y = rpf.r_pos.y
    epos.x = rpt.r_pos.x; epos.y = rpt.r_pos.y
    if (rpf.r_flags & ISGONE) == 0 then
      repeat
        spos.x = rpf.r_pos.x + rpf.r_max.x - 1
        spos.y = rpf.r_pos.y + rnd(rpf.r_max.y - 2) + 1
      until not ((rpf.r_flags & ISMAZE) ~= 0 and (flat(spos.y, spos.x) & F_PASS) == 0)
    end
    if (rpt.r_flags & ISGONE) == 0 then
      repeat
        epos.y = rpt.r_pos.y + rnd(rpt.r_max.y - 2) + 1
      until not ((rpt.r_flags & ISMAZE) ~= 0 and (flat(epos.y, epos.x) & F_PASS) == 0)
    end
    distance = abs(spos.x - epos.x) - 1
    turn_delta.y = (spos.y < epos.y) and 1 or -1
    turn_delta.x = 0
    turn_distance = abs(spos.y - epos.y)
  end
  local turn_spot = rnd(distance - 1) + 1
  if (rpf.r_flags & ISGONE) == 0 then door(rpf, spos) else putpass(spos) end
  if (rpt.r_flags & ISGONE) == 0 then door(rpt, epos) else putpass(epos) end
  local curr = { x = spos.x, y = spos.y }
  while distance > 0 do
    curr.x = curr.x + del.x
    curr.y = curr.y + del.y
    if distance == turn_spot then
      while turn_distance > 0 do
        turn_distance = turn_distance - 1
        putpass(curr)
        curr.x = curr.x + turn_delta.x
        curr.y = curr.y + turn_delta.y
      end
    end
    putpass(curr)
    distance = distance - 1
  end
  curr.x = curr.x + del.x
  curr.y = curr.y + del.y
  if not ce(curr, epos) then msg("warning, connectivity problem on this level") end
end
function putpass(cp)
  local pi = pidx(cp.y, cp.x)
  PFL[pi] = PFL[pi] | F_PASS
  if rnd(10) + 1 < level and rnd(40) == 0 then PFL[pi] = PFL[pi] & ~F_REAL else PCH[pi] = PASSAGE end
end
function door(rm, cp)
  rm.r_exit[rm.r_nexits] = copyc(cp)
  rm.r_nexits = rm.r_nexits + 1
  if (rm.r_flags & ISMAZE) ~= 0 then return end
  local pi = pidx(cp.y, cp.x)
  if rnd(10) + 1 < level and rnd(5) == 0 then
    if cp.y == rm.r_pos.y or cp.y == rm.r_pos.y + rm.r_max.y - 1 then PCH[pi] = 45 else PCH[pi] = 124 end
    PFL[pi] = PFL[pi] & ~F_REAL
  else
    PCH[pi] = DOOR
  end
end
local pnum, newpnum = 0, false
function passnum()
  pnum = 0
  newpnum = false
  for i = 0, MAXPASS - 1 do passages[i].r_nexits = 0 end
  for i = 0, MAXROOMS - 1 do
    local rp = rooms[i]
    for k = 0, rp.r_nexits - 1 do
      newpnum = true
      numpass(rp.r_exit[k].y, rp.r_exit[k].x)
    end
  end
end
function numpass(y, x)
  if x >= NUMCOLS or x < 0 or y >= NUMLINES or y <= 0 then return end
  local pi = pidx(y, x)
  if (PFL[pi] & F_PNUM) ~= 0 then return end
  if newpnum then pnum = pnum + 1; newpnum = false end
  local c = PCH[pi]
  if c == DOOR or ((PFL[pi] & F_REAL) == 0 and (c == 124 or c == 45)) then
    local rp = passages[pnum]
    rp.r_exit[rp.r_nexits].y = y
    rp.r_exit[rp.r_nexits].x = x
    rp.r_nexits = rp.r_nexits + 1
  elseif (PFL[pi] & F_PASS) == 0 then
    return
  end
  PFL[pi] = PFL[pi] | pnum
  numpass(y + 1, x)
  numpass(y - 1, x)
  numpass(y, x + 1)
  numpass(y, x - 1)
end
