-- Tests of the button layer through update(). Every command of the original game must be reachable.
local L, R, U, D, A, Bb, X, Y, ST, SE = (1 << BTN_LEFT), (1 << BTN_RIGHT), (1 << BTN_UP), (1 << BTN_DOWN), (1 << BTN_A), (1 << BTN_B), (1 << BTN_X), (1 << BTN_Y), (1 << BTN_START), (1 << BTN_SELECT)
local function wait_cmd() for _ = 1, 4 do frame_with(0) end end
local function keyname(k) return k and string.char(k) or "nil" end
test("buttons to keys", function()
  ui_test_start(77)
  wait_cmd()
  expect(term_text():find("Level: 1"), "game running")
  local function try(name, mask, want, hold)
    KEYLOG = {}
    press(mask, hold or 3, 6)
    local got = nil
    for _, e in ipairs(KEYLOG) do if e[1] == "cmd" then got = e[2]; break end end
    expect(got == want, name .. ": expected " .. keyname(want) .. " got " .. keyname(got))
  end
  try("left", L, 104) try("right", R, 108) try("up", U, 107) try("down", D, 106)
  try("left+up", L | U, 121) try("right+up", R | U, 117) try("left+down", L | D, 98) try("right+down", R | D, 110)
  try("Y+right runs", Y | R, 76) try("Y+left+up runs", Y | L | U, 89)
  try("SELECT+right runs to adjacent", SE | R, 12) try("SELECT+down", SE | D, 10)
  try("SELECT alone: last message", SE, 16)
  try("X: inventory", X, 105)
  press(A, 2, 4)
  try("A: search", A, 115)
  setc(hero, stairs)
  try("A on the stairs", A, 62)
  setc(hero, stairs)
  amulet = true
  try("A on the stairs with the Amulet", A, 60)
  amulet = false
end)
test("command menu", function()
  ui_test_start(78)
  wait_cmd()
  KEYLOG = {}
  press(Bb, 2, 3)
  expect(ovl.ch[1 * COLS + 2] ~= nil, "B opens the command menu on the overlay")
  shot("menu")
  for _ = 1, 3 do press(D, 2, 3) end
  press(A, 2, 6)
  local k = last_key()
  expect(k == 62, "menu entry 4 is Go down (>), got " .. keyname(k))
  expect(next(ovl.ch) == nil, "the menu closes after a choice")
  KEYLOG = {}
  press(ST, 2, 3)
  press(U, 2, 3); press(U, 2, 3)
  press(A, 2, 3)
  press(R, 2, 3)
  local got = {}
  for _, e in ipairs(KEYLOG) do got[#got + 1] = e[2] end
  expect(got[1] == 51 and got[2] == 108, "count 3 then right: keys " .. table.concat(got, ","))
end)
test("every original command is reachable", function()
  local menu = {}
  for c = 1, 3 do for _, e in ipairs(UI_MENU[c]) do if e[3] > 0 then menu[e[3]] = true end end end
  for _, c in ipairs({ 104, 106, 107, 108, 121, 117, 98, 110 }) do menu[c] = true; menu[c - 32] = true; menu[c & 31] = true end
  for d = 48, 57 do menu[d] = true end
  menu[27] = true
  local missing = {}
  for i = 0, #helpstr do
    local h = helpstr[i]
    if h.h_ch ~= 0 and not menu[h.h_ch] then missing[#missing + 1] = unctrl(h.h_ch) end
  end
  expect(#missing == 0, "commands not reachable from the buttons: " .. table.concat(missing, " "))
  note("helpstr commands checked: " .. (#helpstr + 1))
end)
test("item picker and text entry", function()
  ui_test_start(79)
  wait_cmd()
  KEYLOG = {}
  press(Bb, 2, 3)
  for _ = 1, 8 do press(D, 2, 2) end
  press(A, 2, 3)
  expect(last_key() == 113, "menu: quaff")
  shot("item_prompt")
  press(D, 2, 3)
  shot("picker")
  press(Bb, 2, 6)
  local k, ctx = last_key()
  expect(ctx == "item" and k == 27, "B in the picker cancels (Esc), got " .. tostring(ctx) .. " " .. keyname(k))
end)
local function menu_do(col, row)
  for _ = 1, 3 do if term_text():find("--More--", 1, true) then press(A, 2, 3) end end
  UI.mcol, UI.mrow = col, row
  press(Bb, 2, 3)
  press(A, 2, 4)
end
test("text entry, discoveries, help, options", function()
  ui_test_start(80)
  wait_cmd()
  menu_do(2, 8)
  press(A, 2, 3)
  expect(KBD.asked and KBD.asked[1] == "Call it" and KBD.asked[3] == MAXINP, "the system keyboard asks for the label")
  KBD.result = "aa"; press(0, 4, 3)
  wait_cmd()
  local o = pack.h
  while o ~= nil and o.o_packch ~= 98 do o = o.l_next end
  expect(o ~= nil and o.o_label == "aa", "call: label typed on the keyboard is aa, got " .. tostring(o and o.o_label))
  expect(inv_name(o, false):find("called aa"), "the label shows in the name: " .. inv_name(o, false))
  menu_do(2, 13)
  press(A, 2, 4)
  expect(term_text():find("anything about any potions") ~= nil, "discoveries: nothing found yet")
  press(A, 2, 4)
  menu_do(2, 15)
  expect(KBD.asked and KBD.asked[1] == "Help for key" and KBD.asked[3] == 1, "the system keyboard asks for one key")
  KBD.result = "a"; press(0, 4, 4)
  expect(term_text():find("repeat last command") ~= nil, "help for the key a: 'repeat last command'")
  press(A, 2, 4)
  UI.mcol, UI.mrow = 3, 1
  menu_do(3, 1)
  expect(terse == false, "terse starts false")
  press(A, 2, 4)
  local ks = {}
  for i = math.max(1, #KEYLOG - 4), #KEYLOG do ks[#ks + 1] = KEYLOG[i][1] .. ":" .. KEYLOG[i][2] end
  expect(terse == true, "the options screen sets terse; last keys " .. table.concat(ks, " "))
  press(Bb, 2, 4)
  press(A, 2, 4)
  expect(term_text():find("Level: 1") ~= nil, "back in the game")
end)
