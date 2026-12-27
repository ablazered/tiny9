-- Test bot that walks to the stairs by sending key presses.
local KEYOF = { [-1] = { [-1] = 121, [0] = 107, [1] = 117 }, [0] = { [-1] = 104, [1] = 108 }, [1] = { [-1] = 98, [0] = 106, [1] = 110 } }
local function bot_cell_ok(y, x)
  local c, f = chat(y, x), flat(y, x)
  if c == 124 or c == 45 then return (f & F_REAL) == 0 end
  if c == 32 then return (f & F_PASS) ~= 0 end
  return step_ok(c) or (c >= 65 and c <= 90)
end
function bot_step(goal_y, goal_x)
  local prev, q, qi = {}, { { hero.y, hero.x } }, 1
  prev[hero.y * 100 + hero.x] = true
  while qi <= #q do
    local y, x = q[qi][1], q[qi][2]
    qi = qi + 1
    if y == goal_y and x == goal_x then break end
    for dy = -1, 1 do
      for dx = -1, 1 do
        local ny, nx = y + dy, x + dx
        if (dy ~= 0 or dx ~= 0) and ny >= 1 and ny <= NUMLINES - 2 and nx >= 0 and nx < NUMCOLS and not prev[ny * 100 + nx] and bot_cell_ok(ny, nx)
           and diag_ok({ y = y, x = x }, { y = ny, x = nx }) then
          prev[ny * 100 + nx] = { y, x }
          q[#q + 1] = { ny, nx }
        end
      end
    end
  end
  if not prev[goal_y * 100 + goal_x] then return nil end
  local y, x = goal_y, goal_x
  while true do
    local p = prev[y * 100 + x]
    if p == true then return nil end
    if p[1] == hero.y and p[2] == hero.x then return y - hero.y, x - hero.x end
    y, x = p[1], p[2]
  end
end
function bot_key(ctx)
  if ctx == "more" then return 32 elseif ctx == "ret" then return 10 elseif ctx == "yn" then return 121
  elseif ctx == "item" then return 97 elseif ctx == "dir" or ctx == "hand" or ctx == "str" or ctx == "char" then return 27 end
  if hungry_state >= 1 and (BOT.ate or 0) < 3 then BOT.ate = (BOT.ate or 0) + 1; return 101 end
  if chat(hero.y, hero.x) == STAIRS then return 62 end
  local dy, dx = bot_step(stairs.y, stairs.x)
  if dy == nil then BOT.stuck = (BOT.stuck or 0) + 1; return 115 end
  local ny, nx = hero.y + dy, hero.x + dx
  local c, f = chat(ny, nx), flat(ny, nx)
  if ((c == 124 or c == 45) and (f & F_REAL) == 0) or (c == 32 and (f & F_PASS) ~= 0) then BOT.searched = (BOT.searched or 0) + 1; return 115 end
  return KEYOF[dy][dx]
end
BOT = {}
function bot_descend(sd, levels, maxturns)
  fresh_game(sd)
  new_game_setup_from_fresh()
  pstats.s_hpt = 900; player.t_stats.s_maxhp = 900
  BOT = {}
  local real_death = death
  death = function(m) error("DEATH " .. string.char(m), 0) end
  local turns, per, start_level = 0, {}, level
  local last_level, lvl_turns = level, 0
  BOT_HOOK = function(ctx)
    local k = bot_key(ctx)
    coroutine.yield()
    return k
  end
  local ok, err = pcall(function()
    while level < start_level + levels do
      if pstats.s_hpt < 450 then pstats.s_hpt = 900 end
      command()
      turns = turns + 1
      lvl_turns = lvl_turns + 1
      if level ~= last_level then per[#per + 1] = lvl_turns; lvl_turns = 0; last_level = level end
      if lvl_turns > maxturns then error("SOFTLOCK on level " .. level .. " after " .. maxturns .. " commands", 0) end
    end
  end)
  death = real_death
  if not ok then return nil, tostring(err), per end
  return per
end

