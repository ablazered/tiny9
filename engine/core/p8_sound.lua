-- Sound functions, in one chunk with p8.lua, so the locals of p8.lua are visible here.
local WAVES = {sq12 = 0, sq25 = 1, sq50 = 2, sq75 = 3, pulse = 2, square = 2, tri = 4, triangle = 4, saw = 5, sawtooth = 5, noise = 6, tab0 = 7, tab1 = 8, tab2 = 9, tab3 = 10}
local function clamp(v, lo, hi) return v < lo and lo or v > hi and hi or v end

-- sfx{wave=, freq=Hz, slide=Hz/s, ms=, vol=0..1, attack=ms, decay=ms, sustain=0..1, release=ms, vibrato=depth %, vibrato_rate=Hz}
local function block(s)
  local w = s.wave or "sq50"
  w = type(w) == "number" and clamp(floor(w), 0, 10) or WAVES[w] or 2
  local ms = clamp(tonumber(s.ms) or 150, 10, 2000)
  local att, dec, rel = clamp(tonumber(s.attack) or 2, 0, 500), clamp(tonumber(s.decay) or 20, 0, 1000), clamp(tonumber(s.release) or 30, 0, 1000)
  local hold = clamp(ms - att - dec - rel, 0, 2500)
  local vib = clamp(floor((tonumber(s.vibrato) or 0)), 0, 15) * 16 + clamp(floor((tonumber(s.vibrato_rate) or 6) / 2), 0, 15)
  return spack("<BBHhBBBBBB", w, clamp(floor((tonumber(s.vol) or 0.8) * 255), 0, 255), clamp(floor(tonumber(s.freq) or 440), 16, 11000),
    clamp(floor(tonumber(s.slide) or 0), -32767, 32767), att // 2, dec // 4, floor(clamp(tonumber(s.sustain) or 0.7, 0, 1) * 255),
    hold // 10, rel // 4, vib)
end

function _sfx_bytes(s) return block(s) end

local function N(at, wave, freq, ms, vol, slide, extra)
  local e = {at = at, wave = wave, freq = freq, ms = ms, vol = vol or 0.8, slide = slide or 0}
  for k, v in pairs(extra or {}) do e[k] = v end
  return e
end

local NAMES = {"coin", "pickup", "jump", "hit", "hurt", "explosion", "laser", "shoot", "powerup", "blip", "select"}
local PRESETS = {
  coin = {N(0, "sq50", 988, 70), N(70, "sq50", 1319, 200)},
  pickup = {N(0, "sq25", 523, 50), N(50, "sq25", 659, 50), N(100, "sq25", 784, 110)},
  jump = {N(0, "sq50", 250, 160, 0.8, 1800)},
  hit = {N(0, "noise", 4000, 90, 0.9, -2000)},
  hurt = {N(0, "saw", 330, 230, 0.9, -1100)},
  explosion = {N(0, "noise", 2200, 550, 1, -3000, {release = 250})},
  laser = {N(0, "sq25", 2000, 220, 0.7, -8000)},
  shoot = {N(0, "sq50", 1200, 120, 0.7, -6000)},
  powerup = {N(0, "tri", 392, 70), N(70, "tri", 494, 70), N(140, "tri", 587, 70), N(210, "tri", 784, 220)},
  blip = {N(0, "sq50", 880, 45, 0.7)},
  select = {N(0, "sq50", 660, 40, 0.7), N(45, "sq50", 880, 70, 0.7)},
}
local ALIAS = {explode = "explosion", bomb = "explosion", boom = "explosion", click = "blip", beep = "blip", ping = "blip", step = "blip",
  bounce = "blip", death = "hurt", die = "hurt", lose = "hurt", gameover = "hurt", error = "hurt", fall = "hurt", win = "powerup",
  start = "powerup", levelup = "powerup", bump = "hit", land = "hit", bonus = "pickup", item = "pickup", gem = "coin", fire = "shoot",
  menu = "select", confirm = "select", flap = "jump", flip = "jump", swoosh = "jump", swish = "jump", launch = "shoot",
  eat = "pickup", drop = "pickup", score = "coin", spawn = "blip", engine = "blip"}

local function frames(ms) return floor(ms * stat(7) / 1000 + 0.5) end

function sfx(n, ch)
  local ty = type(n)
  if ty == "string" and #n == 12 and sbyte(n) <= 10 then sfx_block(n) return end
  if ty == "table" then
    sfx_at(0, block(n))
  elseif ty == "string" then
    local key = n:lower()
    local p = PRESETS[key] or PRESETS[ALIAS[key]]
    if not p then
      note("sfx:" .. key, "sfx(\"" .. n .. "\") is not a preset; using blip. Presets: " .. table.concat(NAMES, " "))
      p = PRESETS.blip
    end
    for _, e in ipairs(p) do sfx_at(frames(e.at), block(e)) end
  elseif ty == "number" then
    if n == -2 and ch == nil or n == -2 and ch >= 0 then return end   -- -2 releases a loop. Sounds here do not loop, so the call does nothing.
    if n < 0 or ch == -2 then snd_clear() return end                   -- sfx(-1) and sfx(n, -2) stop all sounds, because sounds are not tracked by number.
    note("sfx:n", "sfx(n) has no sound bank on Tiny9: a preset sound is played for the number (11 presets); use sfx(\"coin\"), sfx{...} or music(\"MML\")")
    sfx(NAMES[floor(n) % #NAMES + 1])
  end
end

-- music: the C sequencer (core/audio_seq.inc) plays everything; this part turns tables into its calls and reports its errors.
-- music() takes MML or tracker grid text, module bytes or a table. In the table form, tracks and slots are numbered from 1.
local MUSIC_VOL = 70 / 255
local function music_msg() local e = music_error(120) return (e:gsub("\0.*", "")) end

local function inst_block(t)                                     -- A music instrument has no hold time. The song ends each note.
  local w = t.wave or "sq50"
  w = type(w) == "number" and clamp(floor(w), 0, 10) or WAVES[w] or 2
  local drum = w == 6 and t.sustain == nil                        -- Noise without an explicit sustain is a drum with a default decay of 60 ms.
  local att, dec, rel = clamp(tonumber(t.attack) or 2, 0, 500), clamp(tonumber(t.decay) or (drum and 60 or 0), 0, 1000), clamp(tonumber(t.release) or 20, 0, 1000)
  local vib = clamp(floor(tonumber(t.vibrato) or 0), 0, 15) * 16 + clamp(floor((tonumber(t.vibrato_rate) or 6) / 2), 0, 15)
  return spack("<BBHhBBBBBB", w, clamp(floor((tonumber(t.vol) or MUSIC_VOL) * 255 + 0.5), 0, 255), 0, clamp(floor(tonumber(t.slide) or 0), -32767, 32767),
    att // 2, dec // 4, drum and 0 or floor(clamp(tonumber(t.sustain) or 1, 0, 1) * 255), 0, rel // 4, vib)
end

local function music_slot(slot, t)                               -- wave = "@guitar": a shared instrument of the engine, with its own envelope
  local w = t.wave
  if type(w) ~= "string" or sbyte(w) ~= 64 then return music_inst(slot, inst_block(t)) end
  return _music_sample(slot, ssub(w, 2), clamp(floor((tonumber(t.vol) or 0.5) * 255 + 0.5), 0, 255))
end

local function music_table(m, loop)
  local lp = (loop or m.loop) and 1 or 0
  if m.module ~= nil then return music_module(type(m.module) == "userdata" and m.module or tostr(m.module), lp) end
  if m.grid ~= nil then return music_play(type(m.grid) == "userdata" and m.grid or tostr(m.grid), lp) end
  local r = music_begin(floor(tonumber(m.tempo) or 120), lp)
  local unit = m.unit == "samples" and 1 or 22.05                 -- event times: ms, or samples
  local function smp(v) return floor((tonumber(v) or 0) * unit + 0.5) end
  for i, t in ipairs(m.tracks or {}) do
    if r ~= 0 then break end
    r = music_slot(i - 1, t)
    if r == 0 and t.notes ~= nil then r = music_mml(i - 1, tostr(t.notes)) end
  end
  for slot, t in pairs(m.instruments or {}) do
    if r ~= 0 then break end
    r = music_slot(floor(tonumber(slot) or 0) - 1, t)
  end
  if r == 0 and m.stream ~= nil then r = music_stream(m.stream) end
  local ev = {}
  for _, e in ipairs(m.events or {}) do ev[#ev + 1] = e end
  table.sort(ev, function(a, b) return smp(a.at) < smp(b.at) end)  -- The sequencer requires the events of each track in time order.
  for _, e in ipairs(ev) do
    if r ~= 0 then break end
    local tr = floor(tonumber(e.track) or 1)
    local v = clamp(floor((tonumber(e.vol) or 1) * 255 + 0.5), 0, 255)
    local ins = floor(tonumber(e.inst) or 0)
    if e.wave ~= nil and e.hz == nil then r = music_wave(tr - 1, smp(e.at), type(e.wave) == "number" and clamp(floor(e.wave), 0, 10) or WAVES[e.wave] or 2)
    elseif e.reg or e.ms == nil then r = music_reg(tr - 1, smp(e.at), floor(tonumber(e.hz) or 0), v, ins - 1)
    else r = music_note(tr - 1, smp(e.at), floor(tonumber(e.hz) or 440), smp(e.ms), v, ins - 1) end
  end
  if r == 0 and m.loop_at ~= nil then r = music_loop_at(smp(m.loop_at)) end
  if r == 0 then r = music_go() end
  return r
end

local JINGLES = {start = 0, win = 1, lose = 2, level = 3, pickup = 4}      -- music("jingle_win") or jingle("win"): a short tune over the song
function music(m, loop)
  local ty, r = type(m), 0
  if ty == "userdata" then r = music_play(m, loop and 1 or 0)      -- A data() blob (a module or a text) is read in place.
  elseif ty == "string" then
    if ssub(m, 1, 7) == "jingle_" then
      local tune = JINGLES[ssub(m, 8)]
      if not tune then note("jingle:" .. m, "jingles: start win lose level pickup") return end
      _jingle(tune)
      return true
    end
    if m == "" then music_stop(0) return true end
    r = music_play(m, loop and 1 or 0)
  elseif ty == "table" then
    r = music_table(m, loop)
  else
    music_stop(0)
    if ty == "number" and m >= 0 then
      note("music:n", "music(n) has no pattern data on Tiny9; pass an MML string, e.g. music(\"t120 o4 l8 cdefgab>c\")")
    end
    return
  end
  if r ~= 0 then
    music_stop(0)
    local e = music_msg()
    note("music:" .. e, "music: " .. e)
    return false, e
  end
  local w = music_msg()
  if w ~= "" then note("music:" .. w, "music: " .. w) end
  return true
end
play = music
