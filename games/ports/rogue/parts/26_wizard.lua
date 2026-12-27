function whatis(insist, type)
  if pack.h == nil then
    msg("you don't have anything in your pack to identify")
    return
  end
  local obj
  while true do
    obj = get_item("identify", type)
    if insist then
      if n_objs == 0 then return
      elseif obj == nil then msg("you must identify something")
      elseif type ~= 0 and obj.o_type ~= type and not (type == R_OR_S and (obj.o_type == RING or obj.o_type == STICK)) then
        msg("you must identify a %s", type_name(type))
      else break end
    else
      break
    end
  end
  if obj == nil then return end
  local t = obj.o_type
  if t == SCROLL then set_know(obj, scr_info)
  elseif t == POTION then set_know(obj, pot_info)
  elseif t == STICK then set_know(obj, ws_info)
  elseif t == WEAPON or t == ARMOR then obj.o_flags = obj.o_flags | ISKNOW
  elseif t == RING then set_know(obj, ring_info) end
  msg(inv_name(obj, false))
end
function set_know(obj, info)
  info[obj.o_which].oi_know = true
  obj.o_flags = obj.o_flags | ISKNOW
  info[obj.o_which].oi_guess = nil
end
local tlist = { [POTION] = "potion", [SCROLL] = "scroll", [FOOD] = "food", [R_OR_S] = "ring, wand or staff", [RING] = "ring",
                [STICK] = "wand or staff", [WEAPON] = "weapon", [ARMOR] = "suit of armor" }
function type_name(type) return tlist[type] end
local tc = { x = 0, y = 0 }
function teleport()
  mvaddch(hero.y, hero.x, floor_at())
  find_floor(nil, tc, false, true)
  if roomin(tc) ~= player.t_room then
    leave_room(hero)
    setc(hero, tc)
    enter_room(hero)
  else
    setc(hero, tc)
    look(true)
  end
  mvaddch(hero.y, hero.x, PLAYER)
  if on(player, ISHELD) then
    player.t_flags = player.t_flags & ~ISHELD
    vf_hit = 0
    monsters[5].m_stats.s_dmg = "000x0"
  end
  no_move = 0
  count = 0
  running = false
  flush_type()
end
