test("fights", function()
  local bad = 0
  for n, c in ipairs(MON_CASES) do
    local ok, text = pcall(mon_case, c[1], c[2], c[3], 15)
    if not ok then tick(); text = "ERROR " .. tostring(text) end
    if fnv(text) ~= c[4] then
      bad = bad + 1
      if bad <= 3 then note("MISMATCH case " .. n .. " seed " .. c[1] .. " monster " .. string.char(c[2]) .. " level " .. c[3] .. "\n" .. text) end
      expect(false, "monster " .. string.char(c[2]) .. " level " .. c[3] .. " (seed " .. c[1] .. ") differs from the original")
    end
    tick()
  end
  note("fight cases compared with the original: " .. #MON_CASES .. ", differing: " .. bad)
end)
