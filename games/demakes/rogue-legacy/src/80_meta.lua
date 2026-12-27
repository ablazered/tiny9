MALE = {"Lee", "Johannes", "Gerald", "Bors", "Alaric", "Edmund", "Percival", "Godfrey", "Roland", "Tristan", "Cedric", "Hugo"}
FEMALE = {"Jenny", "Isolde", "Mabel", "Agnes", "Rowena", "Elaine", "Matilda", "Beatrix", "Edith", "Ysolde", "Gwen", "Cecily"}
TRAITS = {
  {6, "Gigantism", "You were born to be a basketball player.", 1},
  {7, "Dwarfism", "You never get to ride rollercoasters.", 1},
  {14, "ADHD", "So energetic! You move faster.", 1},
  {9, "Endomorph", "You're so heavy, enemies can't knock you back.", 1},
  {16, "Hypergonadism", "You're perma-roided. Attacks knock enemies further.", 1},
  {8, "Baldness", "The bald and the beautiful.", 1},
  {10, "Ectomorph", "You're skinny, so every hit sends you flying.", 2},
  {12, "Dextrocardia", "Your MP and HP pools are swapped.  Who knew?", 2},
  {17, "Muscle Wk.", "You have weak limbs.  Enemies won't get knocked back.", 3},
  {25, "Hypochondriac", "You tend to EXAGGERATE.", 3},
  {30, "C.I.P.", "Congenital Insensitivity to Pain. Know no pain.", 3},
}
CONFLICT = {[6] = 7, [7] = 6, [9] = 10, [10] = 9, [16] = 17, [17] = 16}
HINTS = {
  "Make sure to expand your manor. You never know what new skills can be revealed.",
  "You should have picked the other child.",
  "Learn the nuances of your spell to maximize their potential.",
  "Try to hit enemies near the apex of the axe's arc in order to hit them multiple times.",
  "Better to use mana to kill enemies than to take unnecessary damage.",
  "Learning enemy 'tells' is integral to surviving the castle.",
  "Bury me with my money.",
  "Health is a very important stat to raise.",
}
HEALTH_UP = {base = 50, appr = 40, max = 75, per = 10}
SKILL_LEVEL_COST_INCREASE = 10

local function trait_by_id(id) for t in all(TRAITS) do if t[1] == id then return t end end end
local function roll_rarity()
  local r = flr(rnd(101))
  return r <= 48 and 1 or r <= 85 and 2 or 3
end
local function roll_trait(avoid)
  for i = 1, 50 do
    local rar, pool = roll_rarity(), {}
    for t in all(TRAITS) do if t[4] == rar then add(pool, t) end end
    local t = rnd(pool)
    if t and t[1] ~= avoid and CONFLICT[t[1]] ~= avoid then return t end
  end
end
function roll_heir(used)
  local female = rnd(1) < 0.5
  local name
  repeat name = rnd(female and FEMALE or MALE) until not used[name]
  used[name] = true
  local n = 0
  for a in all(ancestors) do if a.name == name then n += 1 end end
  local roman = n > 0 and ({"II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X"})[min(n, 9)] or ""
  local tr = {}
  local roll = flr(rnd(101))
  if roll < 94 then add(tr, roll_trait()) end
  if roll < 55 and tr[1] then add(tr, roll_trait(tr[1][1])) end
  return {name = name, roman = roman, female = female, traits = tr, spell = "Axe"}
end
function heir_has(h, id) for t in all(h.traits) do if t[1] == id then return true end end return false end
function heir_title(h) return ((h.female and "Lady " or "Sir ") .. h.name .. " " .. h.roman):gsub(" $", "") end
function apply_traits(h)
  h.scale, h.knock, h.speedmod, h.enemyknock, h.sx, h.sy = 1, 1, 1, 1, 1, 1
  if heir_has(h, 6) then h.scale = 3.0 / 2 end
  if heir_has(h, 7) then h.scale = 1.35 / 2 end
  if heir_has(h, 9) then h.knock, h.sx, h.sy = 0.5, 1.25, 1.175 end
  if heir_has(h, 10) then h.knock, h.sx, h.sy = 1.85, 0.825, 1.15 end
  if heir_has(h, 14) then h.speedmod = 1.3 end
  if heir_has(h, 16) then h.enemyknock = 2 end
  if heir_has(h, 17) then h.enemyknock = 0 end
end
function roll_heirs()
  local used = {}
  heirs = {}
  for i = 1, 3 do add(heirs, roll_heir(used)) end
  local seen = false
  for h in all(heirs) do if heir_has(h, 6) or heir_has(h, 7) then seen = true end end
  if not seen then
    local h = heirs[flr(rnd(3)) + 1]
    local t = trait_by_id(rnd(1) < 0.5 and 6 or 7)
    h.traits = {t, h.traits[1] and CONFLICT[h.traits[1][1]] ~= t[1] and h.traits[1][1] ~= t[1] and h.traits[1] or nil}
  end
  for h in all(heirs) do apply_traits(h) end
  pick_i = 1
end

function begin_death()
  add(ancestors, {name = current.name, title = heir_title(current), killed = kills})
  dset(1, #ancestors)
  local by = hero.killer
  death_line = by and (heir_title(current) .. " has been slain by a " .. by) or (heir_title(current) .. " has been slain")
  parting = rnd(HINTS)
  overt = 0
  bank += gold
  dset(0, bank)
  transition("iris", 30, function() state = "over" play_music("over") end, hero.x - cam.x, hero.y - cam.y)
end

function skill_cost() return HEALTH_UP.base + hp_level * HEALTH_UP.appr + SKILL_LEVEL_COST_INCREASE * hp_level end

function over_update()
  overt += 1
  if overt > 60 and btnp(4, -1) and not transitioning() then
    sfx("select")
    roll_heirs()
    transition("wipe", 24, function() state = "heirs" play_music("lineage") end)
  end
end
function heirs_update()
  if btnp(2, -1) then pick_i = (pick_i - 2) % 3 + 1 sfx("blip") end
  if btnp(3, -1) then pick_i = pick_i % 3 + 1 sfx("blip") end
  if btnp(4, -1) and not transitioning() then
    current = heirs[pick_i]
    sfx("select")
    transition("wipe", 24, function() state = "manor" play_music("manor") end)
  end
end
function manor_update()
  if btnp(4, -1) then
    local c = skill_cost()
    if bank >= c and hp_level < HEALTH_UP.max then
      bank -= c
      hp_level += 1
      dset(0, bank) dset(2, hp_level)
      sfx{wave = "sq25", freq = 660, slide = 600, ms = 160, vol = 0.4}
      emit("confetti", width() / 2, height() / 2 - 20, 20, {screen = true})
      popup("+10 hp", width() / 2, height() / 2 - 30)
      shake(2, 6)
    else
      sfx{wave = "sq12", freq = 110, ms = 160, vol = 0.35}
      shake(2, 4)
    end
  end
  if btnp(5, -1) and not transitioning() then
    sfx("select")
    transition("iris", 30, function() begin_run() end)
  end
end
function begin_run()
  start_run(current)
  hero.maxhp = H_HEALTH + HEALTH_UP.per * hp_level
  if heir_has(current, 12) then hero.maxhp, hero.maxmp = hero.maxmp, hero.maxhp end
  hero.hp, hero.mp = hero.maxhp, hero.maxmp
end

local function hband(y, h) rectfill(0, y, width(), y + h, 7) end

function draw_over()
  cls(0)
  local sw, sh = width(), height()
  fillp(0x7777) rectfill(0, 0, sw, sh, 7) fillp()
  rectfill(14, 14, sw - 15, sh - 15, 0) rect(16, 16, sw - 17, sh - 17, 7)
  font(2) print("GAME OVER", width() // 2, 26, 7, "center") font(0)
  drawf(HERO.dead, sw / 2, 96)
  print(death_line, width() // 2, 104, 7, "center")
  print("-" .. current.name .. "'s Parting Words", width() // 2, 126, 7, "center")
  local hh = textbox(parting, 40, 140, sw - 80, "center", 7)
  print("gold " .. gold .. "   kills " .. kills, width() // 2, 150 + hh, 7, "center")
  if overt > 60 and (tick // 20) % 3 < 2 then print("Press Ⓐ to move on", width() // 2, sh - 32, 7, "center") end
end

function draw_heir_card(h, x, y, w, sel, ch)
  if sel then rectfill(x - 3, y - 3, x + w + 2, y + ch + 2, 7) rectfill(x, y, x + w - 1, y + ch - 1, 0) end
  rect(x, y, x + w - 1, y + ch - 1, 7)
  local s = h.scale * 4 / 3
  rectfill(x + 4, y + 4, x + 56, y + ch - 5, 0)
  rect(x + 4, y + 4, x + 56, y + ch - 5, 7)
  if ch < 40 then s = s * 0.6 end
  local f = HERO.idle[1]
  local ps = s
  clip(x + 5, y + 5, 51, ch - 10)
  rspr(f.img, x + 30, y + ch - 6 - f.h * ps * h.sy / 2, 0, {ps * h.sx, ps * h.sy})
  clip()
  local tx = x + 64
  local tl = {}
  for tr in all(h.traits) do add(tl, tr[2]) end
  local lines = {heir_title(h), "the Knight", #tl > 0 and table.concat(tl, ", ") or "No Traits", "Spell - Axe"}
  local n = ch >= 50 and 4 or ch >= 32 and 3 or 2
  if n == 2 then lines[2] = lines[3] end
  local dy = (ch - 8) // n
  for i = 1, n do print(lines[i], tx, y + 3 + (i - 1) * dy, 7) end
end

function draw_heirs()
  cls(0)
  local sw, sh = width(), height()
  hband(0, 22) font(2) print("Choose Your Heir", 10, 3, 0) font(0)
  local cw = min(sw - 20, 380)
  local x = (sw - cw) // 2
  local y0 = 28
  local ch = min(62, (sh - y0 - 24) // 3 - 4)
  local gap = 4
  for i, h in ipairs(heirs) do draw_heir_card(h, x, y0 + (i - 1) * (ch + gap), cw, i == pick_i, ch) end
  local h = heirs[pick_i]
  local ty = y0 + 3 * (ch + gap) + 1
  local lines = {}
  for tr in all(h.traits) do add(lines, tr[2] .. " - " .. tr[3]) end
  if #h.traits == 0 then add(lines, "Class - Knight: Your standard hero. Pretty good at everything.") end
  for l in all(lines) do
    local th = textbox_size(l, sw - 16)
    if ty + th <= sh then textbox(l, 8, ty, sw - 16) ty += th + 1 end
  end
end

function draw_manor()
  cls(0)
  local sw, sh = width(), height()
  drawf(MANOR, sw / 2, min(sh - 70, 130))
  for x = 0, sw, 6 do pset(x, min(sh - 70, 130) + 2, 7) end
  hband(0, 22) font(2) print("The Manor", 10, 3, 0) font(0)
  rectfill(sw - 90, 4, sw - 6, 18, 0) drawf(COINBIG, sw - 80, 16) print(tostr(bank), sw - 70, 7, 7)
  local px, py = 10, min(sh - 74, 140)
  rectfill(px, py, sw - 10, sh - 6, 0) rect(px, py, sw - 10, sh - 6, 7)
  local ix, iy = px + 22, py + 22
  circfill(ix, iy, 13, 7) circfill(ix, iy, 10, 0)
  rectfill(ix - 2, iy - 7, ix + 2, iy + 7, 7) rectfill(ix - 7, iy - 2, ix + 7, iy + 2, 7)
  font(1) print("Health Up", px + 42, py + 5, 7) font(0)
  local dh = textbox("Improve your cardio workout. A better heart means better health.", px + 42, py + 17, sw - px - 58)
  local ly = py + 19 + dh
  local maxhp = H_HEALTH + HEALTH_UP.per * hp_level
  print("Current: " .. maxhp .. " hp   Upgrade: +10 hp", px + 42, ly, 7)
  print("Level: " .. hp_level .. "/" .. HEALTH_UP.max, px + 42, ly + 10, 7)
  rect(px + 42, ly + 21, px + 141, ly + 25, 7)
  local lw = flr(98 * hp_level / HEALTH_UP.max)
  if lw > 0 then rectfill(px + 43, ly + 22, px + 42 + lw, ly + 24, 7) end
  local c = skill_cost()
  local can = bank >= c
  print(c .. " gold to " .. (hp_level == 0 and "unlock" or "upgrade"), px + 150, ly + 10, 7)
end

function draw_title()
  cls(0)
  local sw, sh = width(), height()
  local base = sh - 30
  rectfill(0, base, sw, sh, 7)
  local cx = sw / 2
  local k = mid(0.35, (base - 70) / 185, 1)
  for i, tw in ipairs({{-120, 70, 20}, {-70, 110, 26}, {-20, 150, 30}, {40, 120, 26}, {95, 85, 22}}) do
    local x, hgt, w = cx + tw[1], flr(tw[2] * k), tw[3]
    rectfill(x, base - hgt, x + w, base, 7)
    trifill(x - 4, base - hgt, x + w + 4, base - hgt, x + w / 2, base - hgt - w, 7)
    for wy = base - hgt + 12, base - 12, 18 do rectfill(x + w / 2 - 2, wy, x + w / 2 + 2, wy + 6, 0) end
  end
  local wh = flr(50 * k)
  rectfill(cx - 150, base - wh, cx + 150, base, 7)
  for x = cx - 150, cx + 146, 12 do rectfill(x, base - wh - 6, x + 6, base - wh, 7) end
  rectfill(cx - 12, base - flr(30 * k), cx + 12, base, 0)
  circfill(cx, base - flr(30 * k), 12, 0)
  circfill(sw - 60, 40, 16, 7) circfill(sw - 54, 36, 14, 0)
  for i = 0, 4 do
    local bx = (tick * (0.6 + i * 0.13) + i * 97) % (sw + 40) - 20
    local by = base - 120 * k + sin(tick / 70 + i) * 14 + i * 9
    local f = (tick // 6 + i) % 2
    line(bx - 5, by - 2 - f * 2, bx, by, 7) line(bx, by, bx + 5, by - 2 - f * 2, 7) rectfill(bx - 1, by - 1, bx + 1, by + 1, 7)
  end
  -- Acknowledgment that the Rogue Legacy Source Code License v1.0 requires in a product (LICENSE-ROGUE-LEGACY.md).
  print("Copyright of Cellar Door Games and based on", width() // 2, 2, 7, "center")
  print("the Rogue Legacy 1 source code", width() // 2, 11, 7, "center")
  rectfill(0, 22, sw, 62, 0)
  text_scaled("ROGUE LEGACY", (sw - text_width("ROGUE LEGACY") * 3) // 2, 28, 3, 7)
  if #ancestors > 0 then
    print("heirs fallen: " .. #ancestors .. "   gold: " .. bank, 10, 68, 7)
  end
  if (tick // 20) % 3 < 2 then
    local s = #ancestors > 0 and "Ⓐ Choose Your Heir" or "Ⓐ Start"
    rectfill(cx - 64, sh - 22, cx + 64, sh - 10, 0)
    print(s, cx, sh - 20, 7, "center")
  end
end
function title_update()
  if btnp(4, -1) and not transitioning() then
    sfx("select")
    if #ancestors > 0 then
      roll_heirs()
      transition("wipe", 24, function() state = "heirs" play_music("lineage") end)
    else
      current = {name = "Lee", roman = "", female = false, traits = {}}
      apply_traits(current)
      transition("iris", 30, function() begin_run() end)
    end
  end
end
