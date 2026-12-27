local ji, finished = 1, false
function _init() end
function _update60()
  if finished then return end
  local co = tests[ji]
  if co then
    local ok, err = coroutine.resume(co)
    if not ok then fails[#fails + 1] = "test " .. ji .. " raised: " .. tostring(err); ji = ji + 1
    elseif coroutine.status(co) == "dead" then ji = ji + 1 end
  end
  if not tests[ji] then
    finished = true
    local rep = (#fails == 0 and "OK" or "FAIL") .. "\n" .. table.concat(notes, "\n")
    if #fails > 0 then rep = rep .. "\n" .. table.concat(fails, "\n") end
    save_put(512, rep .. "\nDONE")
  end
end
function _draw() cls(0); print(finished and "LOGIC DONE" or "LOGIC " .. ji .. "/" .. #tests, 0, 0) end
