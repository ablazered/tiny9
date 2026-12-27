-- frames: 120000
test("down to level 27", function()
  local per, why = bot_descend(2027, 26, 900)
  if per == nil then expect(false, why) else
    local t = 0
    for _, n in ipairs(per) do t = t + n end
    note("26 levels in " .. t .. " commands; per level: " .. table.concat(per, " "))
    expect(level >= 27, "reached level 27, now " .. level)
    note("Lua heap after the descent: " .. math.floor(collectgarbage("count")) .. " KB (the S3 profile allows 4096 KB)")
  end
end)
