tick = 0
state = "title"
function _init()
  build_world()
  place_torches()
  place_decor()
  bank, hp_level = dget(0), dget(2)
  ancestors = {}
  for i = 1, dget(1) do add(ancestors, {name = "?"}) end
  hero = new_hero(START_X, START_Y)
  current = {name = "Lee", roman = "", female = false, traits = {}}
  apply_traits(current)
  heirs, pick_i, gold, kills, runt = {}, 1, 0, 0, 0
  update_camera(hero.x, hero.y, 1)
  play_music("manor")
end
HINTS_FOR = {
  play = {{B = "jump", Y = "attack", A = "axe"}},
  title = {{A = "start"}, "pin"},
  over = {{A = "move on"}, "pin"},
  heirs = {{A = "choose", UD = "heir"}, "pin"},
  manor = {{A = "buy", B = "castle"}, "pin"},
}
function _update60()
  tick += 1
  local hn = HINTS_FOR[state]
  hints(hn[1], hn[2])
  if state == "play" then play_update()
  elseif state == "title" then title_update()
  elseif state == "over" then over_update()
  elseif state == "heirs" then heirs_update()
  elseif state == "manor" then manor_update() end
end
function _draw()
  if state == "play" then draw_world()
  elseif state == "title" then draw_title()
  elseif state == "over" then draw_over()
  elseif state == "heirs" then draw_heirs()
  elseif state == "manor" then draw_manor() end
end
function test_setup(x, y, heir, arena)
  if arena then
    for ty = 0, MAP_H - 1 do for tx = 0, MAP_W - 1 do
      local s = ty == MAP_H - 1 or tx == 0 or tx == MAP_W - 1
      solid[ty * MAP_W + tx] = s and 1 or 0
      mset(tx, ty, s and 1 or 0)
    end end
    ROOMS = {{0, 0, MAP_W, MAP_H}}
    DECOR, TORCHES = {}, {}
  end
  state = "play"
  start_run(heir)
  enemies, shots = {}, {}
  hero.x, hero.y = x, y
  hero.ground = true
  return "ok"
end
function test_dummy(kind, x, y, contact)
  local def = EN[kind]
  local e = {kind = kind, def = def, x = x, y = y, w = def.w, h = def.h, hp = 999, face = -1, dir = -1, speed = 0, ax = 0, vy = 0,
    inv = 0, pinv = 0, flash = 0, anim = "idle", age = 0, room = room_at(x, y - 5) or 1, bob = 0, nocontact = not contact}
  e.co = coroutine.create(function() while true do coroutine.yield() end end)
  add(enemies, e)
  return #enemies
end
function test_contact(i) enemies[i].nocontact = false return i end
function test_giant()
  local h = {name = "Test", roman = "", traits = {{6, "Gigantism", "", 1}}}
  apply_traits(h)
  local x, y = hero.x, hero.y
  hero = new_hero(x, y, h)
  hero.ground = true
  return h.scale
end
