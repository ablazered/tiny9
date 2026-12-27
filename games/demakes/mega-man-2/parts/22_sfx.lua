-- Sound effects $21-$42 (blobs/sfx_NN.reg): APU register writes for each frame at 60.0988 Hz, played with tone().
local NAMES = {blip = 0x2F, select = 0x2F, hit = 0x2B, hurt = 0x26, shoot = 0x24, death = 0x41, explosion = 0x41}
local NOISE_PER = {4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068}
local CPU_HZ, FRAME_HZ = 1789773, 60.0988
local active = {}

function E.sfx(id)
  local d = data(string.format("sfx_%02X.reg", id))
  if not d then return end
  active[id] = {d = d, n = d:byte(1) + d:byte(2) * 256, pos = 0}
end

function E.sfxn(name) local id = NAMES[name] if id then E.sfx(id) end end

function E.play_snd(id)
  if id >= 0x21 and id <= 0x42 then E.sfx(id)
  elseif id <= 0x17 then E.mus(id)
  elseif id == 0xFF then music() end
end

-- One tone() per channel, because pcm_push of the whole mix is too slow on the chip.
function E.sfx_pump()
  for id, s in pairs(active) do
    local f = s.pos
    if f >= s.n then active[id] = nil
    else
      local r0, t0l, t0h, r1, t1l, t1h, r2, t2l, t2h, r3, p3 = s.d:byte(3 + f * 12, 13 + f * 12)
      local v = r0 & 15
      local t = t0l | t0h << 8
      if v > 0 and t >= 8 then tone(CPU_HZ // (16 * (t + 1)), 17, (r0 >> 6) & 3, v * 5) end
      v = r1 & 15
      t = t1l | t1h << 8
      if v > 0 and t >= 8 then tone(CPU_HZ // (16 * (t + 1)), 17, (r1 >> 6) & 3, v * 5) end
      t = t2l | t2h << 8
      if r2 & 0x7F ~= 0 and t >= 2 then tone(CPU_HZ // (32 * (t + 1)), 17, WAVE_TRI, 70) end
      v = r3 & 15
      if v > 0 then tone(min(12000, CPU_HZ // NOISE_PER[(p3 & 15) + 1] // 2), 17, WAVE_NOISE, v * 5) end
      s.pos = f + 1
    end
  end
end
