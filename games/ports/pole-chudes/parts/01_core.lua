-- name: Поле чудес
-- id: pole-chudes
-- hints: yes
-- Поле чудес (Vadim Bashurov, 1993): port of the DOS game POLE2.EXE to the 1-bit console (a 400x228 scene; 06_draw, 15_main: other screens).
-- Logic and numbers come from the Delphi reconstruction fersatgit/Pole2 (Unlicense), PoleWin32.dpr; "dpr:N" below = line N of that file.
-- Data (sprites, 686 words and themes, top-8 table) is (c) Vadim Bashurov, converted by tools/convert_assets.py.
-- The DOS code is one blocking thread (MainThread: Delay, WaitForSingleObject, Sound); here it is a coroutine resumed once
-- per frame at 60 fps, and draw() paints the whole scene from the state variables (the console has no off-screen copy).
-- Parts are concatenated by test.sh; locals of earlier parts are visible to later ones, so the number of top-level locals is kept low.
-- how: На заставке: число игроков
--   «Кручу»: барабан и буква
--   «Скажу»: слово целиком
--   Остальные игроки — компьютер
-- controls: left/right=выбрать A=подтвердить, пропустить start=начать
-- screen: min 384x156
local A, B, UP, DOWN, LEFT, RIGHT, START, SELECT = BTN_A, BTN_B, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_START, BTN_SELECT
local FMS = 1000 / 60
local INF = 1000000000
local yield, cocreate, coresume, costatus = coroutine.yield, coroutine.create, coroutine.resume, coroutine.status
local max, min, floor = math.max, math.min, math.floor
local NOW, CL = 0, 0                                       -- NOW: time of the current frame in ms. CL: the clock of the coroutine in ms.
local KEY, ENT = false, false
local NH = 1
local function rand(n) return rndi(n) end

-- CL advances separately from NOW, so many short delays in a row take their total time, not one frame each.
local function delay(ms)
  if NOW - CL > FMS then CL = NOW end
  CL = CL + ms
  while NOW < CL do yield() end
end
local function waitkey(ms)
  local e = NOW + ms
  while true do
    if KEY then KEY = false; CL = NOW; return true end
    if NOW >= e then CL = NOW; return false end
    yield()
  end
end

-- PWM(f, ms): a square wave of f Hz, built at 8 kHz and sample-held to 22050 Hz. Each call starts high. f = 0 is silence.
local AMP, AQ, ABYTES, APUSH = 7000, {}, 0, 0           -- AQ: queued sounds as {start sample, bytes}. APUSH: start sample of the next push. Samples are game time at 22050 Hz.
local function pwm_render(segs)
  local lv, n = {}, 0
  for _, sg in ipairs(segs) do
    local f, cnt = sg[1], sg[2] * 8
    local pw, pos, amp = f ~= 0 and 4000 / f or 0, 0, f ~= 0 and 1 or 0
    for _ = 1, cnt do
      if f ~= 0 and pos >= pw then pos = pos - pw; amp = -amp end
      pos = pos + 1; n = n + 1; lv[n] = amp
    end
  end
  local m = n * 22050 // 8000
  local out = array(m, "i16")
  for k = 0, m - 1 do out[k] = lv[k * 8000 // 22050 + 1] * AMP end
  return out:pack(), m
end
local function aud_queue(at_ms, segs)
  if ABYTES > 88200 then return end                        -- More than 2 s of sound is queued (the mixer is stalled): drop the new sound to limit the queue.
  local bytes = pwm_render(segs)
  AQ[#AQ + 1] = { floor(at_ms * 22.05), bytes }
  ABYTES = ABYTES + #bytes
end
local function aud_pump()
  local free = pcm_free()
  while AQ[1] and free > 0 do
    local c = AQ[1]
    if APUSH < c[1] then
      if free == PCM_RING then APUSH = c[1]
      else
        local gap = min(c[1] - APUSH, free)
        pcm_push(string.rep("\0\0", gap)); APUSH = APUSH + gap; free = free - gap
      end
    else
      local k = pcm_push(c[2]:sub(1, 2 * free))
      free = free - k
      c[1], c[2] = c[1] + k, c[2]:sub(2 * k + 1)
      APUSH = c[1]; ABYTES = ABYTES - 2 * k
      if c[2] == "" then table.remove(AQ, 1) end
    end
  end
end

local function total_ms(segs)
  local t = 0
  for _, sg in ipairs(segs) do t = t + sg[2] end
  return t
end
local function playsegs(segs)
  if NOW - CL > FMS then CL = NOW end
  aud_queue(CL, segs)
  delay(total_ms(segs))
end
local function sound(f, ms) playsegs({ { f, ms } }) end
local function pw(segs, f, ms) segs[#segs + 1] = { f, ms } end
local function speech_sound()
  local s = {}
  for i = 0, 6 do pw(s, rand(100), 10 - i); pw(s, 0, 1) end
  playsegs(s)
end
