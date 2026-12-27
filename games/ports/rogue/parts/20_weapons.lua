NO_WEAPON = -1
local init_dam = { [0] =
  { "2x4", "1x3", NO_WEAPON, 0 }, { "3x4", "1x2", NO_WEAPON, 0 }, { "1x1", "1x1", NO_WEAPON, 0 },
  { "1x1", "2x3", BOW, ISMANY | ISMISL }, { "1x6", "1x4", NO_WEAPON, ISMISL }, { "4x4", "1x2", NO_WEAPON, 0 },
  { "1x1", "1x3", NO_WEAPON, ISMANY | ISMISL }, { "1x2", "2x4", NO_WEAPON, ISMANY | ISMISL }, { "2x3", "1x6", NO_WEAPON, ISMISL } }
function missile(ydelta, xdelta)
  local obj = get_item("throw", WEAPON)
  if obj == nil then return end
  if not dropcheck(obj) or is_current(obj) then return end
  obj = leave_pack(obj, true, false)
  do_motion(obj, ydelta, xdelta)
  if moat(obj.o_pos.y, obj.o_pos.x) == nil or not hit_monster(obj.o_pos.y, obj.o_pos.x, obj) then fall(obj, true) end
end
function do_motion(obj, ydelta, xdelta)
  obj.o_pos = copyc(hero)
  while true do
    if not ce(obj.o_pos, hero) and cansee(obj.o_pos.y, obj.o_pos.x) and not terse then
      local c = chat(obj.o_pos.y, obj.o_pos.x)
      if c == FLOOR and not show_floor() then c = 32 end
      mvaddch(obj.o_pos.y, obj.o_pos.x, c)
    end
    obj.o_pos.y = obj.o_pos.y + ydelta
    obj.o_pos.x = obj.o_pos.x + xdelta
    local c = winat(obj.o_pos.y, obj.o_pos.x)
    if step_ok(c) and c ~= DOOR then
      if cansee(obj.o_pos.y, obj.o_pos.x) and not terse then
        mvaddch(obj.o_pos.y, obj.o_pos.x, obj.o_type)
        refresh()
        delay(1)
      end
    else
      break
    end
  end
end
local fpos = { x = 0, y = 0 }
function fall(obj, pr)
  if fallpos(obj.o_pos, fpos) then
    local pi = pidx(fpos.y, fpos.x)
    PCH[pi] = obj.o_type
    obj.o_pos = copyc(fpos)
    if cansee(fpos.y, fpos.x) then
      if PMO[pi] ~= nil then PMO[pi].t_oldch = obj.o_type else mvaddch(fpos.y, fpos.x, obj.o_type) end
    end
    attach(lvl_obj, obj)
    return
  end
  if pr then
    if has_hit then
      endmsg()
      has_hit = false
    end
    msg("the %s vanishes as it hits the ground", weap_info[obj.o_which].oi_name)
  end
  discard(obj)
end
function init_weapon(weap, which)
  weap.o_type = WEAPON
  weap.o_which = which
  local iwp = init_dam[which]
  weap.o_damage = iwp[1]
  weap.o_hurldmg = iwp[2]
  weap.o_launch = iwp[3]
  weap.o_flags = iwp[4]
  weap.o_hplus = 0
  weap.o_dplus = 0
  if which == DAGGER then
    weap.o_count = rnd(4) + 2
    weap.o_group = group
    group = group + 1
  elseif (weap.o_flags & ISMANY) ~= 0 then
    weap.o_count = rnd(8) + 8
    weap.o_group = group
    group = group + 1
  else
    weap.o_count = 1
    weap.o_group = 0
  end
end
local mp_hit = { x = 0, y = 0 }
function hit_monster(y, x, obj)
  mp_hit.y = y
  mp_hit.x = x
  return fight(mp_hit, obj, true)
end
function num(n1, n2, type)
  local s = sprintf(n1 < 0 and "%d" or "+%d", n1)
  if type == WEAPON then s = s .. sprintf(n2 < 0 and ",%d" or ",+%d", n2) end
  return s
end
function wield()
  local oweapon = cur_weapon
  if not dropcheck(cur_weapon) then
    cur_weapon = oweapon
    return
  end
  cur_weapon = oweapon
  local obj = get_item("wield", WEAPON)
  if obj == nil then after = false; return end
  if obj.o_type == ARMOR then
    msg("you can't wield armor")
    after = false
    return
  end
  if is_current(obj) then after = false; return end
  local sp = inv_name(obj, true)
  cur_weapon = obj
  if not terse then addmsg("you are now ") end
  msg("wielding %s (%c)", sp, obj.o_packch)
end
function fallpos(pos, newpos)
  local cnt = 0
  for y = pos.y - 1, pos.y + 1 do
    for x = pos.x - 1, pos.x + 1 do
      if not (y == hero.y and x == hero.x) then
        local c = chat(y, x)
        if c == FLOOR or c == PASSAGE then
          cnt = cnt + 1
          if rnd(cnt) == 0 then
            newpos.y = y
            newpos.x = x
          end
        end
      end
    end
  end
  return cnt ~= 0
end
function wear()
  local obj = get_item("wear", ARMOR)
  if obj == nil then return end
  if cur_armor ~= nil then
    addmsg("you are already wearing some")
    if not terse then addmsg(".  You'll have to take it off first") end
    endmsg()
    after = false
    return
  end
  if obj.o_type ~= ARMOR then
    msg("you can't wear that")
    return
  end
  waste_time()
  obj.o_flags = obj.o_flags | ISKNOW
  local sp = inv_name(obj, true)
  cur_armor = obj
  if not terse then addmsg("you are now ") end
  msg("wearing %s", sp)
end
function take_off()
  local obj = cur_armor
  if obj == nil then
    after = false
    if terse then msg("not wearing armor") else msg("you aren't wearing any armor") end
    return
  end
  if not dropcheck(cur_armor) then return end
  cur_armor = nil
  if terse then addmsg("was") else addmsg("you used to be") end
  msg(" wearing %c) %s", obj.o_packch, inv_name(obj, true))
end
function waste_time()
  do_daemons(BEFORE)
  do_fuses(BEFORE)
  do_daemons(AFTER)
  do_fuses(AFTER)
end
