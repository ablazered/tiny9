local SPRITES = { "wheel0", "wheel1", "wheel2", "wheel3", "plus", "i5", "i10", "i15", "i20", "death", "x2", "x4", "zero", "prize", "i25", "i50",
  "arrow", "lb0", "lb1", "lb2", "lb3", "p_choose_l", "p_left", "as_stay", "as_m1", "as_m2", "as_m3", "yak_base", "snik", "hand", "money",
  "brick1", "brick2", "brick3", "lamp", "bubble", "box_closed", "box_open", "box_money", "bubble2", "wall_l", "wall_r", "yak_act",
  "eyes_open", "eyes_close", "yak_pas", "logo_pole", "logo_chudes", "c_ia", "c_carlsen", "c_owl", "c_rabbit", "adware", "c_pyat",
  "c_vinny", "c_freken", "c_bagira", "p_choose_r", "p_right", "player", "rub" }
test(function()
  expect(#QUESTIONS == 686, "686 word/theme pairs of POLE.OVL, got " .. #QUESTIONS)
  local bad, longest, tl = 0, 0, 0
  for _, q in ipairs(QUESTIONS) do
    local ls = letters_of(q[1])
    for _, c in ipairs(ls) do if LIDX[c] == nil then bad = bad + 1 end end
    longest, tl = max(longest, #ls), max(tl, utf8.len(q[2]))
    if #ls < 2 or q[2] == "" then bad = bad + 1 end
  end
  expect(bad == 0, "every word is 2+ letters of the 32 DOS letters (no Ё), every theme is set: " .. bad .. " bad")
  expect(longest == 14 and tl == 18, "longest word 14 letters, longest theme 18: " .. longest .. "/" .. tl)
  expect(QUESTIONS[1][1] == "БИБЛИОГРАФИЯ" and QUESTIONS[1][2] == "НАУЧНЫЙ ТЕРМИН", "first record of the OVL")
  expect(#ALPHABET + 1 == 32 and ALPHABET[0] == "А" and ALPHABET[31] == "Я" and LIDX["Я"] == 31, "alphabet А..Я in the DOS order")
  note("data: 686 questions, longest word " .. longest .. ", longest theme " .. tl)
end)
local OWN_SIZE = { prize = true, zero = true, death = true, hand = true, arrow = true, snik = true, adware = true,
  i5 = true, i10 = true, i15 = true, i20 = true, i25 = true, i50 = true, x2 = true, x4 = true }
test(function()
  local n = 0
  for _, name in ipairs(SPRITES) do
    local s = SP[name]
    expect(s ~= nil, "sprite " .. name)
    if s then
      n = n + 1
      local need = ((s.w + 7) // 8) * s.h
      expect(#s.b == need, name .. " bits " .. #s.b .. " bytes, " .. need .. " needed")
      expect(s.m == nil or #s.m == need, name .. " mask size")
      local kx = (name == "bubble" and 0.75) or (name == "bubble2" and 0.8) or 0.625
      if not OWN_SIZE[name] then expect(s.w == floor(s.sw * kx + 0.5) and s.h == floor(s.sh * 0.625 + 0.5), name .. " is the DOS sprite shrunk to 5/8") end
    end
  end
  expect(n == 61, "61 sprites of POLE2.LIB")
  expect(SP.wheel0.sw == 223 and SP.wheel0.sh == 172 and SP.yak_base.sw == 152 and SP.yak_base.sh == 153, "DOS sizes of the wheel and the host")
end)
test(function()
  for i = 0, 15 do
    local icon = ICONS[((16 - i) & 15) + 1]
    local want = (i == 14 and "death") or ((i == 4 or i == 10) and "zero") or (i == 12 and "plus") or (i == 0 and "x2") or (i == 2 and "x4")
      or (i == 6 and "prize") or ("i" .. SECTOR_VALUES[i])
    expect(icon == want, "sector " .. i .. " shows " .. icon .. ", the case of MainThread expects " .. want)
  end
  for k = 0, 31 do
    local t = k * math.pi / 16 - math.pi / 2
    local o = floor(math.cos(t) * 84 + 0.5) + 0xE5 + (floor(math.sin(t) * 63 + 0.5) + 0xEB) * 640
    expect(WHEEL_OFS[k + 1] == o, "icon place " .. k .. " is the dpr formula")
  end
  for k = 1, 3 do
    local S_ = SEAT[k]
    expect(S_.bx == S_.sx + 32 and S_.by == S_.sy - 28, "speech bubble = sprite offset - 17888 (seat " .. k .. ")")
  end
  expect(#STAGE_NAMES == 8 and #PRIZES == 10 and #MONEY_VALUES == 4 and #CHARS0 == 8, "tables of MainThread")
end)
test(function()
  S.sector = 0
  local final = 0
  for j = 1, 30 do final = final + j // 5 + j // 3 end
  local hist, steps_ok, time_ok = {}, true, true
  for n = 1, 600 do
    local before = S.sector
    local i, frames = run_blocking(function() return spin() end)
    local steps = (S.sector - before) & 31
    if steps < 10 or steps > 28 or steps % 2 ~= 0 then steps_ok = false end
    local ms = steps * 10 + steps * 10 + 3 * (steps * (steps - 1) // 2) + final
    if math.abs(frames * FMS - ms) > 4 * FMS then time_ok = false end
    expect(i == S.sector >>> 1, "spin returns CurSector shr 1")
    hist[i] = (hist[i] or 0) + 1
    yield()
  end
  local lo = 9999
  for i = 0, 15 do lo = min(lo, hist[i] or 0) end
  expect(steps_ok, "the wheel moves 10..28 half-steps, an even number (dpr:(random(10)+5) shl 1)")
  expect(time_ok, "a spin lasts the sum of its delays (10 ms + 3 ms per step) within 4 frames")
  expect(lo >= 15, "every sector comes up in 600 spins (rarest " .. lo .. " times)")
  note("wheel: 600 spins, rarest sector " .. lo)
end)
