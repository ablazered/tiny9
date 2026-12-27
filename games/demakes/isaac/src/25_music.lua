-- ============ music: covers of the soundtracks (README.md, "Rights") ============
cur_mus = nil
MUSBACK = {cellar = "base", catacombs = "cave", necropolis = "depth", utero = "womb", finalboss = "boss", lastboss = "finalboss", satan = "lastboss", secret = "base", library = "shop"}
function play_mus(name, once)
  while not MUSF[name] and MUSBACK[name] do name = MUSBACK[name] end
  if cur_mus == name then return end
  cur_mus = name
  local song = MUSF[name] and data(MUSF[name] .. ".xm")
  if song then music(song, not once) else music() end
end
ALTKEY = {base = "cellar", cave = "catacombs", depth = "necropolis", womb = "utero"}
function area_mus()
  local tex = FLOORS[FLOOR.n].tex
  if FLOOR.name == FLOORS[FLOOR.n].alt and ALTKEY[tex] then return ALTKEY[tex] end
  return tex
end
function boss_mus(k)
  if k == "mom" or k == "moms_heart" then return "finalboss" end
  if k == "satan" then return "satan" end
  if k == "isaac_boss" or k == "blue_baby" or k == "the_lamb" then return "lastboss" end
  return "boss"
end
