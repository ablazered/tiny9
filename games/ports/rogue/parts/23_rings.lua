function ring_on()
  local obj = get_item("put on", RING)
  if obj == nil then return end
  if obj.o_type ~= RING then
    if not terse then msg("it would be difficult to wrap that around a finger") else msg("not a ring") end
    return
  end
  if is_current(obj) then return end
  local ring
  if cur_ring[LEFT] == nil and cur_ring[RIGHT] == nil then
    ring = gethand()
    if ring < 0 then return end
  elseif cur_ring[LEFT] == nil then ring = LEFT
  elseif cur_ring[RIGHT] == nil then ring = RIGHT
  else
    if not terse then msg("you already have a ring on each hand") else msg("wearing two") end
    return
  end
  cur_ring[ring] = obj
  if obj.o_which == R_ADDSTR then chg_str(obj.o_arm)
  elseif obj.o_which == R_SEEINVIS then invis_on()
  elseif obj.o_which == R_AGGR then aggravate() end
  if not terse then addmsg("you are now wearing ") end
  msg("%s (%c)", inv_name(obj, true), obj.o_packch)
end
function ring_off()
  local ring
  if cur_ring[LEFT] == nil and cur_ring[RIGHT] == nil then
    if terse then msg("no rings") else msg("you aren't wearing any rings") end
    return
  elseif cur_ring[LEFT] == nil then ring = RIGHT
  elseif cur_ring[RIGHT] == nil then ring = LEFT
  else
    ring = gethand()
    if ring < 0 then return end
  end
  mpos = 0
  local obj = cur_ring[ring]
  if obj == nil then
    msg("not wearing such a ring")
    return
  end
  if dropcheck(obj) then msg("was wearing %s(%c)", inv_name(obj, true), obj.o_packch) end
end
function gethand()
  while true do
    if terse then msg("left or right ring? ") else msg("left hand or right hand? ") end
    local c = readchar("hand")
    if c == ESCAPE then return -1 end
    mpos = 0
    if c == 108 or c == 76 then return LEFT
    elseif c == 114 or c == 82 then return RIGHT end
    if terse then msg("L or R") else msg("please type L or R") end
  end
end
local uses = { [0] = 1, 1, 1, -3, -5, 0, 0, -3, -3, 2, -2, 0, 1, 1 }
function ring_eat(hand)
  local ring = cur_ring[hand]
  if ring == nil then return 0 end
  local eat = uses[ring.o_which]
  if eat < 0 then eat = B(rnd(-eat) == 0) end
  if ring.o_which == R_DIGEST then eat = -eat end
  return eat
end
function ring_num(obj)
  if (obj.o_flags & ISKNOW) == 0 then return "" end
  local w = obj.o_which
  if w == R_PROTECT or w == R_ADDSTR or w == R_ADDDAM or w == R_ADDHIT then return sprintf(" [%s]", num(obj.o_arm, 0, RING)) end
  return ""
end
