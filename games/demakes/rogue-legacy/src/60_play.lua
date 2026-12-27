START_X, START_Y = 50, 380

function start_run(heir)
  hero = new_hero(START_X, START_Y, heir)
  spawn_enemies()
  gold, kills, runt = 0, 0, 0
  room = room_at(hero.x, hero.y - 10) or 1
  deadt = 0
  fx_clear()
  update_camera(hero.x, hero.y, room)
  state = "play"
  play_music("castle")
end

local function ebody(e) return {x = e.x - e.w / 2, y = e.y - e.h, w = e.w, h = e.h} end
function enemy_body(e) return ebody(e) end

function play_update()
  runt += 1
  if hero.dead then
    deadt += 1
    if deadt == 1 then
      music() sfx{wave = "saw", freq = 330, slide = -300, ms = 700, vol = 0.5}
    end
    if deadt == 90 then begin_death() end
    enemies_update() shots_update()
    return
  end
  hero_update(hero)
  enemies_update()
  shots_update()
  coins_update(hero)
  local ab = hero_attack_box(hero)
  if ab then
    for e in all(enemies) do if overlap(ab, ebody(e)) then hero_hit_enemy(hero, e) end end
  end
  local hb = hero_hurtbox(hero)
  for s in all(shots) do
    local sb = {x = s.x - s.r, y = s.y - s.r, w = 2 * s.r, h = 2 * s.r}
    if s.friendly then
      for e in all(enemies) do
        if overlap(sb, ebody(e)) then enemy_hit(e, s.dmg, s.x, ENEMY_KNOCK_AIR, true) end
      end
    elseif overlap(sb, hb) and hero.state ~= "hurt" and hero.inv <= 0 then
      hero_hurt(hero, s.dmg, s.x, s.src)
      emit("sparks", s.x, s.y, 5)
      del(shots, s)
    end
  end
  for e in all(enemies) do
    if not e.nocontact and overlap(enemy_weapon_box(e), hb) then hero_hurt(hero, e.def.dmg, e.x, e.def.name) end
  end
  local r = room_at(hero.x, hero.y - hero.h / 2)
  if r then room = r end
  update_camera(hero.x, hero.y, room)
end
