test("generation", function()
  local bad = 0
  for sd, g in pairs(GOLDEN) do
    fresh_game(sd)
    expect(fnv(names_line()) == g.names, "seed " .. sd .. ": names of potions, scrolls, rings and sticks")
    expect(fnv(pack_line()) == g.pack, "seed " .. sd .. ": starting pack")
    for l = 1, #g.levels do
      level = l
      new_level()
      local S, G = level_sections(), g.levels[l]
      for _, k in ipairs({ "hdr", "map", "flags", "rooms", "objs", "mons", "rng" }) do
        if fnv(S[k]) ~= G[k] then
          bad = bad + 1
          if bad <= 3 then note("MISMATCH seed " .. sd .. " level " .. l .. " " .. k .. "\n" .. S[k]:sub(1, 1500)) end
          expect(false, "seed " .. sd .. " level " .. l .. ": " .. k .. " differs from the original")
        end
      end
      tick()
    end
  end
  local total = 0
  for _, g in pairs(GOLDEN) do total = total + #g.levels * 7 end
  note("compared " .. total .. " sections of the original; differing: " .. bad)
end)

local function passable(y, x)
  local c, f = chat(y, x), flat(y, x)
  if c == 46 or c == 35 or c == 43 or c == 37 or c == 94 then return true end
  if c == 124 or c == 45 then return (f & F_REAL) == 0 end
  if c == 32 then return (f & F_PASS) ~= 0 end
  return c ~= 0 and c >= 33 and not (c >= 65 and c <= 90) and c ~= 124 and c ~= 45
end
local function reachable_set()
  local seen, q, qi = {}, { { hero.y, hero.x } }, 1
  seen[hero.y * 100 + hero.x] = true
  while qi <= #q do
    local y, x = q[qi][1], q[qi][2]
    qi = qi + 1
    for _, d in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do
      local ny, nx = y + d[1], x + d[2]
      if ny >= 1 and ny <= NUMLINES - 2 and nx >= 0 and nx < NUMCOLS and not seen[ny * 100 + nx] and passable(ny, nx) then
        seen[ny * 100 + nx] = true
        q[#q + 1] = { ny, nx }
      end
    end
  end
  return seen
end
test("invariants over 100 seeds", function()
  local levels, rooms_seen = 0, 0
  for sd = 1000, 1099 do
    fresh_game(sd)
    for l = 1, 3 do
      level = l
      new_level()
      levels = levels + 1
      local seen = reachable_set()
      expect(seen[stairs.y * 100 + stairs.x], "seed " .. sd .. " level " .. l .. ": stairs not reachable")
      expect(chat(stairs.y, stairs.x) == STAIRS, "seed " .. sd .. " level " .. l .. ": no staircase where stairs says")
      expect(player.t_room ~= nil and chat(hero.y, hero.x) ~= 0, "seed " .. sd .. ": hero placed")
      local n = 0
      for y = 1, NUMLINES - 2 do for x = 0, NUMCOLS - 1 do if chat(y, x) == STAIRS then n = n + 1 end end end
      expect(n == 1, "seed " .. sd .. " level " .. l .. ": exactly one staircase, found " .. n)
      for i = 0, MAXROOMS - 1 do
        local r = rooms[i]
        if (r.r_flags & ISGONE) == 0 then
          rooms_seen = rooms_seen + 1
          expect(seen[(r.r_pos.y + 1) * 100 + r.r_pos.x + 1] or (r.r_flags & ISMAZE) ~= 0, "seed " .. sd .. " level " .. l .. ": room " .. i .. " not reachable")
          for k = 0, r.r_nexits - 1 do
            local e = r.r_exit[k]
            expect(seen[e.y * 100 + e.x], "seed " .. sd .. " level " .. l .. ": exit of room " .. i .. " not reachable")
          end
        end
      end
      tick()
    end
  end
  note("generation invariants checked on " .. levels .. " levels, " .. rooms_seen .. " rooms")
end)
