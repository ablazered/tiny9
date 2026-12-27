
-- ===== music: arrangements of the original soundtrack, shipped as data blobs =====
cur_tune = nil
function play_music(name)
  if MUS_V ~= 256 then MUS_V = 256 music_vol(-1, 256) end      -- engine_roar in h_flight.lua turns the music volume down
  if name == cur_tune then return end
  cur_tune = name
  if name == "space" then music_stop(400) SPACE_WAIT = 45 return end
  local d = name and data(name .. ".xm")
  if d then music(d, true) else music_stop(800) end
end
SPACE_SONGS = {"space", "impact", "dreamy", "frost", "frozen", "bathed", "wizardtorium"}
SPACE_WAIT, SPACE_LIST, SPACE_LAST = 0, {}, nil
function space_music()
  if cur_tune ~= "space" then return end
  if SPACE_WAIT == 0 then
    if music_playing() then return end
    SPACE_WAIT = 300 + flr(rnd(300))
  end
  SPACE_WAIT -= 1
  if SPACE_WAIT > 0 then return end
  -- Starting a song takes a few frames, so the start waits while an engine burns.
  if act and (act.T or 0) > 0 and (act.heat or 0) + (SPACE_LATE or 0) < 900 then SPACE_WAIT = 1 SPACE_LATE = (SPACE_LATE or 0) + 1 return end
  SPACE_LATE = 0
  if #SPACE_LIST == 0 then
    for n in all(SPACE_SONGS) do add(SPACE_LIST, n .. ".xm", flr(rnd(#SPACE_LIST + 1)) + 1) end
    if #SPACE_LIST > 1 and SPACE_LIST[1] == SPACE_LAST then add(SPACE_LIST, deli(SPACE_LIST, 1)) end
  end
  SPACE_LAST = deli(SPACE_LIST, 1)
  if SPACE_LAST then music(data(SPACE_LAST), false) end
end
