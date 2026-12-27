-- id is the track number in the original game ($00-$17). The songs are in blobs/NAME.xm.
local SONG_NAMES = {[0] = "flash", "wood", "crash", "heat", "air", "metal", "quick", "bubble", "wily1", "wily2", "bossintro", "boss", "select", "title", "opening", "gameover", "password", "wilymap", "bossget", "epilogue", "credits", "clear", "wilydef", "weaponget"}
local ONCE = {bossintro = true, clear = true, credits = true, epilogue = true, gameover = true, opening = true, title = true, wilydef = true, wilymap = true}
function E.mus(id)
  local name = SONG_NAMES[id]
  local song = name and data(name .. ".xm")
  if song then music(song, not ONCE[name]) else music() end
end
