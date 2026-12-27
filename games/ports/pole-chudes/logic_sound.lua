test(function()
  local got, real, real_free = {}, pcm_push, pcm_free
  pcm_push = function(b) got[#got + 1] = b; return #b // 2 end
  pcm_free = function() return PCM_RING - 24 end
  local function played(fn)
    got, AQ, ABYTES, APUSH = {}, {}, 0, 0
    NOW, CL = 0, 0
    local _, frames = run_blocking(fn)
    local lead = AQ[1] and AQ[1][1] or 0
    while AQ[1] do aud_pump() end
    local t, o = table.concat(got), {}
    for i = 2 * lead + 1, #t, 2 do o[#o + 1] = (string.unpack("<i2", t, i)) end
    return o, frames
  end
  local function edges(o) local n = 0; for i = 2, #o do if o[i - 1] <= 0 and o[i] > 0 then n = n + 1 end end; return n end
  local o, frames = played(function() sound(1000, 10) end)
  expect(#o == 220 and o[1] == AMP and edges(o) == 9, "Sound(1000, 10): 80 samples at 8 kHz, a square wave of 1000 Hz (10 periods) that starts high")
  expect(frames == 1 or frames == 2, "Sound(1000, 10) waits 10 ms")
  o = played(function() sound(50, 2) end)
  local allhigh = #o == 44
  for i = 1, #o do allhigh = allhigh and o[i] == AMP end
  expect(allhigh, "Sound(50, 2): the half period is longer than the buffer, one click of 2 ms")
  o = played(function() sound(0, 5) end)
  local zero = #o == 110
  for i = 1, #o do zero = zero and o[i] == 0 end
  expect(zero, "Sound(0, 5): 5 ms of silence")
  o = played(function() speech_sound() end)
  expect(#o == 1234, "SpeechSound: 7 bursts of 10 - i ms and 1 ms gaps, 56 ms")
  local silent = 0
  for i = 1, #o do if o[i] == 0 then silent = silent + 1 end end
  expect(silent >= 7 * 8 * 22050 // 8000 - 7, "SpeechSound: a 1 ms gap after every burst")
  o = played(function() local s = {}; for n = 1, 30 do pw(s, 1000 - n * 30, n // 5 + n // 3) end; playsegs(s) end)
  local want = 0
  for n = 1, 30 do want = want + (n // 5 + n // 3) end
  expect(math.abs(#o - want * 22) <= 30 and o[1] == AMP, "the wheel's end sound: 30 bursts that fall from 970 to 100 Hz")
  o = played(function() sound(1000, 10); delay(100); sound(1000, 10) end)
  expect(math.abs(#o - 120 * 22.05) <= 3, "a gap between two sounds is silence of the same length")
  pcm_push, pcm_free = real, real_free
end)
