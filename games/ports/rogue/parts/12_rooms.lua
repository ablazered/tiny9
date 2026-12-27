GOLDGRP = 1
function do_rooms()
  local bsze = { x = div(NUMCOLS, 3), y = div(NUMLINES, 3) }
  local top = { x = 0, y = 0 }
  local mp = { x = 0, y = 0 }
  for i = 0, MAXROOMS - 1 do local rp = rooms[i]; rp.r_goldval = 0; rp.r_nexits = 0; rp.r_flags = 0 end
  local left_out = rnd(4)
  for i = 0, left_out - 1 do local r = rooms[rnd_room()]; r.r_flags = r.r_flags | ISGONE end
  for i = 0, MAXROOMS - 1 do
    local rp = rooms[i]
    top.x = (i % 3) * bsze.x + 1
    top.y = div(i, 3) * bsze.y
    if (rp.r_flags & ISGONE) ~= 0 then
      repeat
        rp.r_pos.x = top.x + rnd(bsze.x - 2) + 1
        rp.r_pos.y = top.y + rnd(bsze.y - 2) + 1
        rp.r_max.x = -NUMCOLS
        rp.r_max.y = -NUMLINES
      until rp.r_pos.y > 0 and rp.r_pos.y < NUMLINES - 1
    else
      if rnd(10) < level - 1 then
        rp.r_flags = rp.r_flags | ISDARK
        if rnd(15) == 0 then rp.r_flags = ISMAZE end
      end
      if (rp.r_flags & ISMAZE) ~= 0 then
        rp.r_max.x = bsze.x - 1
        rp.r_max.y = bsze.y - 1
        rp.r_pos.x = top.x
        if rp.r_pos.x == 1 then rp.r_pos.x = 0 end
        rp.r_pos.y = top.y
        if rp.r_pos.y == 0 then rp.r_pos.y = rp.r_pos.y + 1; rp.r_max.y = rp.r_max.y - 1 end
      else
        repeat
          rp.r_max.x = rnd(bsze.x - 4) + 4
          rp.r_max.y = rnd(bsze.y - 4) + 4
          rp.r_pos.x = top.x + rnd(bsze.x - rp.r_max.x)
          rp.r_pos.y = top.y + rnd(bsze.y - rp.r_max.y)
        until rp.r_pos.y ~= 0
      end
      draw_room(rp)
      if rnd(2) == 0 and (not amulet or level >= max_level) then
        local gold = new_item()
        rp.r_goldval = GOLDCALC()
        gold.o_arm = rp.r_goldval
        find_floor(rp, rp.r_gold, false, false)
        gold.o_pos = copyc(rp.r_gold)
        PCH[pidx(rp.r_gold.y, rp.r_gold.x)] = GOLD
        gold.o_flags = ISMANY
        gold.o_group = GOLDGRP
        gold.o_type = GOLD
        attach(lvl_obj, gold)
      end
      if rnd(100) < (rp.r_goldval > 0 and 80 or 25) then
        local tp = new_item()
        find_floor(rp, mp, false, true)
        new_monster(tp, randmonster(false), mp)
        give_pack(tp)
      end
    end
  end
end
function draw_room(rp)
  if (rp.r_flags & ISMAZE) ~= 0 then
    do_maze(rp)
  else
    vert(rp, rp.r_pos.x)
    vert(rp, rp.r_pos.x + rp.r_max.x - 1)
    horiz(rp, rp.r_pos.y)
    horiz(rp, rp.r_pos.y + rp.r_max.y - 1)
    for y = rp.r_pos.y + 1, rp.r_pos.y + rp.r_max.y - 2 do
      for x = rp.r_pos.x + 1, rp.r_pos.x + rp.r_max.x - 2 do PCH[pidx(y, x)] = FLOOR end
    end
  end
end
function vert(rp, startx) for y = rp.r_pos.y + 1, rp.r_max.y + rp.r_pos.y - 1 do PCH[pidx(y, startx)] = 124 end end
function horiz(rp, starty) for x = rp.r_pos.x, rp.r_pos.x + rp.r_max.x - 1 do PCH[pidx(starty, x)] = 45 end end

local Maxy, Maxx, Starty, Startx = 0, 0, 0, 0
local maze = {}
function do_maze(rp)
  for y = 0, div(NUMLINES, 3) do
    maze[y] = maze[y] or {}
    for x = 0, div(NUMCOLS, 3) do maze[y][x] = maze[y][x] or { nexits = 0, exits = {}, used = false }; maze[y][x].used = false; maze[y][x].nexits = 0 end
  end
  Maxy, Maxx, Starty, Startx = rp.r_max.y, rp.r_max.x, rp.r_pos.y, rp.r_pos.x
  local starty = div(rnd(rp.r_max.y), 2) * 2
  local startx = div(rnd(rp.r_max.x), 2) * 2
  local pos = { y = starty + Starty, x = startx + Startx }
  putpass(pos)
  dig(starty, startx)
end
local del = { { x = 2, y = 0 }, { x = -2, y = 0 }, { x = 0, y = 2 }, { x = 0, y = -2 } }
function dig(y, x)
  local pos = { x = 0, y = 0 }
  while true do
    local cnt, nexty, nextx = 0, 0, 0
    for k = 1, 4 do
      local cp = del[k]
      local newy, newx = y + cp.y, x + cp.x
      if not (newy < 0 or newy > Maxy or newx < 0 or newx > Maxx) and (flat(newy + Starty, newx + Startx) & F_PASS) == 0 then
        cnt = cnt + 1
        if rnd(cnt) == 0 then nexty = newy; nextx = newx end
      end
    end
    if cnt == 0 then return end
    accnt_maze(y, x, nexty, nextx)
    accnt_maze(nexty, nextx, y, x)
    if nexty == y then
      pos.y = y + Starty
      if nextx - x < 0 then pos.x = nextx + Startx + 1 else pos.x = nextx + Startx - 1 end
    else
      pos.x = x + Startx
      if nexty - y < 0 then pos.y = nexty + Starty + 1 else pos.y = nexty + Starty - 1 end
    end
    putpass(pos)
    pos.y = nexty + Starty
    pos.x = nextx + Startx
    putpass(pos)
    dig(nexty, nextx)
  end
end
function accnt_maze(y, x, ny, nx)                        -- nexits is never incremented, so only exits[0] is written.
  local sp = maze[y][x]
  for k = 0, sp.nexits - 1 do
    if sp.exits[k].y == ny and sp.exits[k].x == nx then return end
  end
  sp.exits[sp.nexits] = { y = ny, x = nx }
end
function rnd_pos(rp, cp)
  cp.x = rp.r_pos.x + rnd(rp.r_max.x - 2) + 1
  cp.y = rp.r_pos.y + rnd(rp.r_max.y - 2) + 1
end
function find_floor(rp, cp, limit, monst)
  local pickroom = (rp == nil)
  local compchar = 0
  if limit == false or limit == nil then limit = 0 end
  if not pickroom then compchar = ((rp.r_flags & ISMAZE) ~= 0) and PASSAGE or FLOOR end
  local cnt = limit
  while true do
    if limit ~= 0 then
      local c0 = cnt
      cnt = cnt - 1
      if c0 == 0 then return false end
    end
    if pickroom then
      rp = rooms[rnd_room()]
      compchar = ((rp.r_flags & ISMAZE) ~= 0) and PASSAGE or FLOOR
    end
    rnd_pos(rp, cp)
    local pi = pidx(cp.y, cp.x)
    if monst then
      if PMO[pi] == nil and step_ok(PCH[pi]) then return true end
    elseif PCH[pi] == compchar then return true end
  end
end
function enter_room(cp)
  local rp = roomin(cp)
  player.t_room = rp
  door_open(rp)
  if (rp.r_flags & ISDARK) == 0 and not on(player, ISBLIND) then
    for y = rp.r_pos.y, rp.r_max.y + rp.r_pos.y - 1 do
      move(y, rp.r_pos.x)
      for x = rp.r_pos.x, rp.r_max.x + rp.r_pos.x - 1 do
        local tp = moat(y, x)
        local c = chat(y, x)
        if tp == nil then
          if inch() ~= c then addch(c) else move(y, x + 1) end
        else
          tp.t_oldch = c
          if not see_monst(tp) then
            if on(player, SEEMONST) then standout(); addch(tp.t_disguise); standend() else addch(c) end
          else addch(tp.t_disguise) end
        end
      end
    end
  end
end
function leave_room(cp)
  local rp = player.t_room
  if (rp.r_flags & ISMAZE) ~= 0 then return end
  local flr
  if (rp.r_flags & ISGONE) ~= 0 then flr = PASSAGE
  elseif (rp.r_flags & ISDARK) == 0 or on(player, ISBLIND) then flr = FLOOR
  else flr = 32 end
  player.t_room = passages[flat(cp.y, cp.x) & F_PNUM]
  for y = rp.r_pos.y, rp.r_max.y + rp.r_pos.y - 1 do
    for x = rp.r_pos.x, rp.r_max.x + rp.r_pos.x - 1 do
      move(y, x)
      local c = inch()
      if c == FLOOR then
        if flr == 32 and c ~= 32 then addch(32) end
      elseif isupper(c) then
        if on(player, SEEMONST) then
          standout(); addch(c); standend()
        else
          addch(chat(y, x) == DOOR and DOOR or flr)
        end
      end
    end
  end
  door_open(rp)
end
