-- extern.c: the global variables (initial values as in the original)
NCOLORS = NRAINBOW
BEFORE, AFTER = 1, 2
after, again, seenstairs, amulet, door_stop, fight_flush, firstmove, has_hit = false, false, false, false, false, false, false, false
inv_describe, jump, kamikaze, move_on, passgo, playing, q_comm, running = true, false, false, false, false, true, false, false
see_floor, to_death, tombstone, noscore = true, false, true, 0
dir_ch, runch, take = 0, 0, 0
file_name, fruit, whoami, prbuf = "", "slime-mold", "", ""
p_colors, r_stones, s_names, ws_made, ws_type = {}, {}, {}, {}, {}
pack_used = {}
for i = 0, 25 do pack_used[i] = false end
l_last_comm, l_last_dir, last_comm, last_dir = 0, 0, 0, 0
n_objs, ntraps, hungry_state, inpack, inv_type, level, max_hit, max_level, mpos = 0, 0, 0, 0, 0, 1, 0, 0, 0
no_food, count, food_left, lastscore, no_command, no_move, purse, quiet, vf_hit = 0, 0, 0, -1, 0, 0, 0, 0, 0
delta, oldpos, stairs = { x = 0, y = 0 }, { x = 0, y = 0 }, { x = 0, y = 0 }
cur_armor, cur_ring, cur_weapon, l_last_pick, last_pick = nil, { [0] = nil, nil }, nil, nil, nil
lvl_obj, mlist = new_list(), new_list()
max_stats = { s_str = 16, s_exp = 0, s_lvl = 1, s_arm = 10, s_hpt = 12, s_dmg = "1x4", s_maxhp = 12 }
oldrp = nil
rooms, passages = {}, {}
for i = 0, MAXROOMS - 1 do
  rooms[i] = { r_pos = { x = 0, y = 0 }, r_max = { x = 0, y = 0 }, r_gold = { x = 0, y = 0 }, r_goldval = 0, r_flags = 0, r_nexits = 0, r_exit = {} }
  for k = 0, 11 do rooms[i].r_exit[k] = { x = 0, y = 0 } end
end
for i = 0, MAXPASS - 1 do
  passages[i] = { r_pos = { x = 0, y = 0 }, r_max = { x = 0, y = 0 }, r_gold = { x = 0, y = 0 }, r_goldval = 0, r_flags = ISGONE | ISDARK, r_nexits = 0, r_exit = {} }
  for k = 0, 11 do passages[i].r_exit[k] = { x = 0, y = 0 } end
end
player = { l_next = nil, l_prev = nil, t_pos = { x = 0, y = 0 }, t_turn = false, t_type = 0, t_disguise = 0, t_oldch = 0, t_dest = nil, t_flags = 0,
           t_stats = { s_str = 0, s_exp = 0, s_lvl = 0, s_arm = 0, s_hpt = 0, s_dmg = "", s_maxhp = 0 }, t_room = nil, t_pack = new_list(), t_reserved = 0 }
function bind_player() hero = player.t_pos; pstats = player.t_stats; pack = player.t_pack end
bind_player()
d_list = {}
total, between, group = 0, 0, 2
nh = { x = 0, y = 0 }
function reset_places() for i = 0, (MAXCOLS << 5) + 31 do PCH[i] = 32; PFL[i] = 0; PMO[i] = nil end end
reset_places()
