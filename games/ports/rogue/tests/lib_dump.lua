-- Level dumps in the text format of the C oracle (tools/oracle).
function s16(f) if f >= 32768 then return f - 65536 end return f end
function level_sections()
  local S = {}
  S.hdr = sprintf("LEVEL %d hero %d,%d stairs %d,%d ntraps %d purse %d no_food %d seed %d", level, hero.y, hero.x, stairs.y, stairs.x, ntraps, purse, no_food, seed)
  local m, f = {}, {}
  for y = 0, NUMLINES - 1 do
    local r, q = {}, {}
    for x = 0, NUMCOLS - 1 do local c = chat(y, x); r[#r + 1] = string.char(c ~= 0 and c or 63); q[#q + 1] = sprintf("%02x", flat(y, x)) end
    m[#m + 1] = table.concat(r); f[#f + 1] = table.concat(q)
  end
  S.map, S.flags = table.concat(m, "\n"), table.concat(f, "\n")
  local R = {}
  for i = 0, MAXROOMS - 1 do
    local r = rooms[i]
    local l = sprintf("ROOM %d pos %d,%d max %d,%d gold %d,%d val %d flags %d nexits %d:", i, r.r_pos.y, r.r_pos.x, r.r_max.y, r.r_max.x, r.r_gold.y, r.r_gold.x, r.r_goldval, r.r_flags, r.r_nexits)
    for k = 0, r.r_nexits - 1 do l = l .. sprintf(" %d,%d", r.r_exit[k].y, r.r_exit[k].x) end
    R[#R + 1] = l
  end
  for i = 0, MAXPASS - 1 do
    local r = passages[i]
    local l = sprintf("PASS %d nexits %d:", i, r.r_nexits)
    for k = 0, r.r_nexits - 1 do l = l .. sprintf(" %d,%d", r.r_exit[k].y, r.r_exit[k].x) end
    R[#R + 1] = l
  end
  S.rooms = table.concat(R, "\n")
  local O = {}
  local o = lvl_obj.h
  while o ~= nil do
    O[#O + 1] = sprintf("OBJ type %d which %d pos %d,%d count %d hplus %d dplus %d arm %d flags %d group %d dmg %s hurl %s launch %d", o.o_type, o.o_which, o.o_pos.y, o.o_pos.x, o.o_count, o.o_hplus, o.o_dplus, o.o_arm, o.o_flags, o.o_group, o.o_damage, o.o_hurldmg, o.o_launch)
    o = o.l_next
  end
  S.objs = table.concat(O, "\n")
  local M = {}
  local mm = mlist.h
  while mm ~= nil do
    local ri = -1
    for i = 0, MAXROOMS - 1 do if mm.t_room == rooms[i] then ri = i end end
    if ri < 0 then for i = 0, MAXPASS - 1 do if mm.t_room == passages[i] then ri = 100 + i end end end
    local l = sprintf("MON %c pos %d,%d hp %d/%d lvl %d arm %d exp %d str %d flags %d dmg %s room %d dest %d,%d pack", mm.t_type, mm.t_pos.y, mm.t_pos.x, mm.t_stats.s_hpt, mm.t_stats.s_maxhp,
      mm.t_stats.s_lvl, mm.t_stats.s_arm, mm.t_stats.s_exp, mm.t_stats.s_str, s16(mm.t_flags), mm.t_stats.s_dmg, ri, mm.t_dest and mm.t_dest.y or -1, mm.t_dest and mm.t_dest.x or -1)
    local p = mm.t_pack.h
    while p ~= nil do l = l .. sprintf(" [%d %d %d]", p.o_type, p.o_which, p.o_count); p = p.l_next end
    M[#M + 1] = l
    mm = mm.l_next
  end
  S.mons = table.concat(M, "\n")
  S.rng = sprintf("RNG %d", seed)
  return S
end
function names_line()
  local t = "NAMES"
  for i = 0, MAXPOTIONS - 1 do t = t .. " " .. p_colors[i] end
  for i = 0, MAXSCROLLS - 1 do t = t .. " |" .. s_names[i] end
  for i = 0, MAXRINGS - 1 do t = t .. " " .. r_stones[i] end
  for i = 0, MAXSTICKS - 1 do t = t .. " " .. ws_type[i] .. ":" .. ws_made[i] end
  return t
end
function pack_line()
  local t = "PACK"
  local o = pack.h
  while o ~= nil do t = t .. sprintf(" [%c %d %d %d]", o.o_packch, o.o_type, o.o_which, o.o_count); o = o.l_next end
  return t
end
