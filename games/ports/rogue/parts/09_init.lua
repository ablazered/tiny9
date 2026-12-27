function init_player()
  player.t_stats = copy_stats(max_stats)
  bind_player()
  food_left = HUNGERTIME
  local obj = new_item()
  obj.o_type = FOOD
  obj.o_count = 1
  add_pack(obj, true)
  obj = new_item()
  obj.o_type = ARMOR
  obj.o_which = RING_MAIL
  obj.o_arm = a_class[RING_MAIL] - 1
  obj.o_flags = obj.o_flags | ISKNOW
  obj.o_count = 1
  cur_armor = obj
  add_pack(obj, true)
  obj = new_item()
  init_weapon(obj, MACE)
  obj.o_hplus = 1
  obj.o_dplus = 1
  obj.o_flags = obj.o_flags | ISKNOW
  add_pack(obj, true)
  cur_weapon = obj
  obj = new_item()
  init_weapon(obj, BOW)
  obj.o_hplus = 1
  obj.o_flags = obj.o_flags | ISKNOW
  add_pack(obj, true)
  obj = new_item()
  init_weapon(obj, ARROW)
  obj.o_count = rnd(15) + 25
  obj.o_flags = obj.o_flags | ISKNOW
  add_pack(obj, true)
end

local used = {}
function init_colors()
  for i = 0, NCOLORS - 1 do used[i] = false end
  for i = 0, MAXPOTIONS - 1 do
    local j
    repeat j = rnd(NCOLORS) until not used[j]
    used[j] = true
    p_colors[i] = rainbow[j]
  end
end
function init_names()
  for i = 0, MAXSCROLLS - 1 do
    local cp = ""
    local nwords = rnd(3) + 2
    while nwords > 0 do
      nwords = nwords - 1
      local nsyl = rnd(3) + 1
      while nsyl > 0 do
        nsyl = nsyl - 1
        local sp = sylls[rnd(NSYLLS)]
        if #cp + #sp > 40 then break end
        cp = cp .. sp
      end
      cp = cp .. " "
    end
    s_names[i] = cp:sub(1, #cp - 1)
  end
end
function init_stones()
  for i = 0, NSTONES - 1 do used[i] = false end
  for i = 0, MAXRINGS - 1 do
    local j
    repeat j = rnd(NSTONES) until not used[j]
    used[j] = true
    r_stones[i] = stones[j].st_name
    ring_info[i].oi_worth = ring_info[i].oi_worth + stones[j].st_value
  end
end
function init_materials()
  local metused = {}
  for i = 0, NWOOD - 1 do used[i] = false end
  for i = 0, NMETAL - 1 do metused[i] = false end
  for i = 0, MAXSTICKS - 1 do
    local str
    while true do
      if rnd(2) == 0 then
        local j = rnd(NMETAL)
        if not metused[j] then ws_type[i] = "wand"; str = metal[j]; metused[j] = true; break end
      else
        local j = rnd(NWOOD)
        if not used[j] then ws_type[i] = "staff"; str = wood[j]; used[j] = true; break end
      end
    end
    ws_made[i] = str
  end
end
local function sumprobs(info, bound)
  for i = 1, bound - 1 do info[i].oi_prob = info[i].oi_prob + info[i - 1].oi_prob end
end
function init_probs()
  sumprobs(things, NUMTHINGS); sumprobs(pot_info, MAXPOTIONS); sumprobs(scr_info, MAXSCROLLS); sumprobs(ring_info, MAXRINGS)
  sumprobs(ws_info, MAXSTICKS); sumprobs(weap_info, MAXWEAPONS); sumprobs(arm_info, MAXARMORS)
end
function pick_color(col) if on(player, ISHALU) then return rainbow[rnd(NCOLORS)] end return col end

-- The game modifies these tables during play. reload_info() restores the original values.
local INFO_NAMES = { "things", "arm_info", "pot_info", "ring_info", "scr_info", "weap_info", "ws_info" }
local pristine = {}
local function copy_info(t) local c = {}; for k, v in pairs(t) do local e = {}; for f, x in pairs(v) do e[f] = x end c[k] = e end return c end
for _, n in ipairs(INFO_NAMES) do pristine[n] = copy_info(_G[n]) end
local dmg_flytrap = monsters[5].m_stats.s_dmg
function reload_info()
  for _, n in ipairs(INFO_NAMES) do _G[n] = copy_info(pristine[n]) end
  monsters[5].m_stats.s_dmg = dmg_flytrap
end
