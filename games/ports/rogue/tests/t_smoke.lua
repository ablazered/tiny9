test("starts", function()
  ui_test_start(1234)
  for _ = 1, 6 do frame_with(0) end
  local t = term_text()
  expect(t:find("Level: 1  Gold: 0"), "status line shown")
  expect(t:find("@"), "hero shown")
  shot("smoke")
  local x0 = hero.x
  KEYLOG = {}
  press((1 << BTN_X), 2, 4)
  expect(t ~= term_text(), "X (inventory) changes the screen")
  expect(#KEYLOG >= 1 and KEYLOG[1][1] == "cmd" and KEYLOG[1][2] == 105, "X sends i at the command prompt")
end)
