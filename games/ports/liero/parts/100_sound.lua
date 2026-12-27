do
-- The sound events are the 30 names of tc.cfg [types].sounds, as OpenLiero plays them.
local SND = {
  shotgun = { 110, 90, WAVE_NOISE, 100 }, shot = { 140, 70, WAVE_NOISE, 90 }, rifle = { 200, 110, WAVE_NOISE, 100 },
  bazooka = { 160, 120, WAVE_SAW, 80 }, blaster = { 900, 60, WAVE_SQ25, 70 }, throw = { 500, 40, WAVE_SQ25, 50 },
  larpa = { 700, 70, WAVE_TRI, 60 }, exp3a = { 300, 40, WAVE_NOISE, 70 }, exp3b = { 260, 50, WAVE_NOISE, 70 },
  exp2 = { 90, 220, WAVE_NOISE, 120 }, exp3 = { 100, 200, WAVE_NOISE, 120 }, exp4 = { 80, 240, WAVE_NOISE, 120 },
  exp5 = { 70, 260, WAVE_NOISE, 120 }, dirt = { 200, 30, WAVE_NOISE, 40 }, bump = { 150, 30, WAVE_TRI, 60 },
  death1 = { 100, 400, WAVE_SAW, 110 }, death2 = { 120, 380, WAVE_SAW, 110 }, death3 = { 90, 420, WAVE_SAW, 110 },
  hurt1 = { 420, 60, WAVE_SQ50, 60 }, hurt2 = { 360, 60, WAVE_SQ50, 60 }, hurt3 = { 480, 60, WAVE_SQ50, 60 },
  alive = { 900, 150, WAVE_TRI, 70 }, ["begin"] = { 600, 120, WAVE_SQ25, 60 }, dropshel = { 2000, 15, WAVE_SQ12, 30 },
  reloaded = { 800, 60, WAVE_SQ50, 60 }, moveup = { 880, 40, WAVE_SQ50, 60 }, movedown = { 660, 40, WAVE_SQ50, 60 },
  select = { 1000, 70, WAVE_SQ50, 70 }, boing = { 250, 80, WAVE_TRI, 60 }, burner = { 120, 80, WAVE_NOISE, 60 },
}
Snd.map = SND
local snd_frame = {}
function Snd.play(name)
  local s = SND[name]
  if not Snd.on or not s or snd_frame[name] == Gm.frame then return end
  snd_frame[name] = Gm.frame
  tone(s[1], s[2], s[3], s[4])
end
function Snd.hurt()
  Snd.play("hurt" .. (1 + rndi(3)))
end
end
