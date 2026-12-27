-- playdate.sound without sample playback. A sampleplayer plays the synth sound built from its WAV (assets.sounds). Fileplayers are silent.
local E = require("pd_engine")
local playdate = require("pd_core")
local assets = require("pd_assets")
local snd = {}
playdate.sound = snd
snd.kWaveSine, snd.kWaveSquare, snd.kWaveSawtooth, snd.kWaveTriangle, snd.kWaveNoise, snd.kWavePOPhase = 0, 1, 2, 3, 4, 5
snd.kWavePODigital, snd.kWavePOVosim = 6, 7
snd.kFormat8bitMono, snd.kFormat16bitMono = 0, 2
local WAVES = { [0] = "tri", "sq50", "saw", "tri", "noise", "sq25", "sq25", "saw" }
local master = 1
function snd.setOutputVolume(v) master = v end
function snd.getHeadphoneState() return false, false end
function snd.setOutputsActive() end
function snd.getCurrentTime() return playdate.getCurrentTimeMilliseconds() / 1000 end
function snd.playingSources() return {} end
function snd.addSource() end
local function player_class(has_sound)
  local P = {}
  P.__index = P
  function P.new(path)
    if type(path) ~= "string" then return setmetatable({ vol = 1 }, P) end
    local key = string.gsub(path, "%.%w+$", "")
    return setmetatable({ s = assets.sounds[key] or assets.sounds[path], vol = 1, path = path }, P)
  end
  function P:play(repeats, rate)
    self.t0, self.until_ = playdate.getCurrentTimeMilliseconds(), nil
    if self.s and has_sound then
      local s = {}
      for k, v in pairs(self.s) do s[k] = v end
      s.vol = (s.vol or 1) * self.vol * master
      if rate and rate > 0 then s.freq = s.freq and s.freq * rate or nil; s.ms = s.ms and s.ms / rate or nil end
      E.sfx(s)
      self.until_ = self.t0 + (s.ms or 100)
    end
    return 1
  end
  function P:playAt(t, ...) return self:play(...) end
  function P:stop() self.until_ = nil end
  function P:isPlaying() return self.until_ ~= nil and playdate.getCurrentTimeMilliseconds() < self.until_ end
  function P:setVolume(l) self.vol = l end
  function P:getVolume() return self.vol, self.vol end
  function P:setRate() end
  function P:setRateRange() end
  function P:setLoop() end
  function P:pause() end
  function P:setPaused() end
  function P:setFinishCallback(cb) self.finish = cb end
  function P:setLoopCallback() end
  function P:fadeVolume(v) self.vol = v end
  function P:setLoopRange() end
  function P:getLength() return self.s and self.s.ms / 1000 or 0 end
  function P:didUnderrun() return false end
  function P:setBufferLength() end
  function P:setOffset() end
  function P:getOffset() return 0 end
  function P:setSample() end
  function P:setSampleRange() end
  function P:copy() return setmetatable({ s = self.s, vol = self.vol }, P) end
  return P
end
snd.sampleplayer = player_class(true)
snd.fileplayer = player_class(false)
snd.sample = { new = function(path) return snd.sampleplayer.new(path) end }
local Synth = {}
Synth.__index = Synth
snd.synth = {}
function snd.synth.new(w) return setmetatable({ wave = w or 1, vol = 1, a = 0, d = 30, s = 0.6, r = 80 }, Synth) end
local NOTES = { c = 0, d = 2, e = 4, f = 5, g = 7, a = 9, b = 11 }
local function hz(p)
  if type(p) == "string" then
    local n, acc, oct = string.match(string.lower(p), "^([a-g])([#b]?)(%d)$")
    p = 12 * (tonumber(oct) + 1) + NOTES[n] + (acc == "#" and 1 or acc == "b" and -1 or 0)
    return 440 * 2 ^ ((p - 69) / 12)
  end
  return p
end
function Synth:playNote(pitch, vol, len)
  local ms = (len or 0.25) * 1000
  E.sfx { wave = WAVES[self.wave] or "sq50", freq = hz(pitch), ms = ms, vol = (vol or 1) * self.vol * master, attack = self.a, decay = self.d, sustain = self.s, release = self.r }
  return ms
end
function Synth:playMIDINote(n, vol, len) return self:playNote(440 * 2 ^ ((n - 69) / 12), vol, len) end
function Synth:setADSR(a, d, s, r) self.a, self.d, self.s, self.r = a * 1000, d * 1000, s, r * 1000 end
function Synth:setAttack(a) self.a = a * 1000 end
function Synth:setDecay(d) self.d = d * 1000 end
function Synth:setSustain(s) self.s = s end
function Synth:setRelease(r) self.r = r * 1000 end
function Synth:setWaveform(w) self.wave = w end
function Synth:setVolume(v) self.vol = v end
function Synth:noteOff() end
function Synth:stop() end
function Synth:isPlaying() return false end
function Synth:setFrequencyMod() end
function Synth:setAmplitudeMod() end
function Synth:copy() local c = snd.synth.new(self.wave); c.vol = self.vol; return c end
snd.channel = { new = function() return { addSource = function() end, setVolume = function() end, setPan = function() end, remove = function() end, addEffect = function() end } end }
snd.getDefaultChannel = function() return snd.channel.new() end
snd.effect = { bitcrusher = { new = function() return {} end }, overdrive = { new = function() return {} end }, twopolefilter = { new = function() return {} end },
  onepolefilter = { new = function() return {} end }, delayline = { new = function() return {} end }, ringmod = { new = function() return {} end } }
snd.lfo = { new = function() return { setRate = function() end, setCenter = function() end, setDepth = function() end, setType = function() end } end }
snd.envelope = { new = function() return {} end }
snd.instrument = { new = function() return { addVoice = function() end, playNote = function() end, setVolume = function() end } end }
snd.sequence = { new = function() return { play = function() end, stop = function() end, isPlaying = function() return false end, getTrackCount = function() return 0 end, getTrackAtIndex = function() return nil end, setLoops = function() end, setTempo = function() end, getTempo = function() return 120 end } end }
snd.track = { new = function() return {} end }
return snd
