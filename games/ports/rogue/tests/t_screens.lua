-- Screenshot test: opens the game screens with button input and checks only that they render without errors.
local L, R, U, D, A, Bb, X, Y, ST, SE = (1 << BTN_LEFT), (1 << BTN_RIGHT), (1 << BTN_UP), (1 << BTN_DOWN), (1 << BTN_A), (1 << BTN_B), (1 << BTN_X), (1 << BTN_Y), (1 << BTN_START), (1 << BTN_SELECT)
local function settle() for _ = 1, 4 do frame_with(0) end end
test("pictures", function()
  ui_test_start(2026)
  settle()
  shot("play_start")
  local steps = 0
  while steps < 40 do
    local dy, dx = bot_step(stairs.y, stairs.x)
    if dy == nil then break end
    local m = 0
    if dy < 0 then m = m | U elseif dy > 0 then m = m | D end
    if dx < 0 then m = m | L elseif dx > 0 then m = m | R end
    press(m, 3, 3)
    steps = steps + 1
  end
  settle()
  shot("play_walk")
  press(A, 2, 3)
  press(X, 2, 4)
  shot("inventory")
  press(A, 2, 4)
  press(Bb, 2, 3); for _ = 1, 8 do press(D, 2, 2) end; press(A, 2, 3)
  shot("picker_quaff")
  press(Bb, 2, 4)
  UI.mcol, UI.mrow = 1, 1
  press(Bb, 2, 3); press(R, 2, 2); press(R, 2, 2); press(A, 2, 4)
  shot("options")
  press(Bb, 2, 4)
  press(A, 2, 4)
  press(ST, 2, 3); press(U, 2, 3); press(U, 2, 3)
  shot("count")
  press(Bb, 2, 4)
  UI.mcol, UI.mrow = 1, 1
  press(Bb, 2, 3); press(R, 2, 2); for _ = 1, 4 do press(D, 2, 2) end
  shot("menu_right")
  press(Bb, 2, 4)
  UI.mcol, UI.mrow = 1, 1
  press(Bb, 2, 3); press(R, 2, 2); press(R, 2, 2); for _ = 1, 3 do press(D, 2, 2) end; press(A, 2, 4)
  expect(true, "")
end)
