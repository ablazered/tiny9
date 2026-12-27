test("descend five levels", function()
  local total = 0
  for sd = 1, 6 do
    local per, why = bot_descend(sd, 5, 700)
    if per == nil then expect(false, "seed " .. sd .. ": " .. why) else
      local t = 0
      for _, n in ipairs(per) do t = t + n end
      total = total + t
      note("seed " .. sd .. ": 5 levels, commands per level " .. table.concat(per, " "))
    end
  end
end)
