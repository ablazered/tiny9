test("scripted play", function()
  local bad = 0
  for n, c in ipairs(PLAY_CASES) do
    local ok, text = pcall(play_case, c[1], c[2])
    if not ok then tick(); text = "ERROR " .. tostring(text) end
    if fnv(text) ~= c[3] then
      bad = bad + 1
      if bad <= 2 then note("MISMATCH play case " .. n .. " seed " .. c[1] .. "\n" .. text:sub(1, 1200)) end
      expect(false, "play script of seed " .. c[1] .. " differs from the original")
    end
    tick()
  end
  note("play scripts compared with the original: " .. #PLAY_CASES .. ", differing: " .. bad)
end)
