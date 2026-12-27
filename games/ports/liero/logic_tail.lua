-- runner: one coroutine slice per frame, then the report
local ji, finished = 1, false
function _init() end
function _update()
  if finished then return end
  local co = tests[ji]
  if co then
    local ok, err = coroutine.resume(co)
    if not ok then fails[#fails + 1] = "test " .. ji .. " raised: " .. tostring(err); ji = ji + 1
    elseif coroutine.status(co) == "dead" then ji = ji + 1 end
  end
  if not tests[ji] then
    finished = true
    local function cut(l, room)                        -- The save image holds 4096 bytes, so long line lists are cut to fit.
      local out, used = {}, 0
      for i, s in ipairs(l) do
        if used + #s + 1 > room then out[#out + 1] = "... and " .. (#l - i + 1) .. " more lines"; break end
        out[#out + 1] = s; used = used + #s + 1
      end
      return table.concat(out, "\n")
    end
    local rep = (#fails == 0 and "OK" or "FAIL " .. #fails) .. "\n" .. cut(fails, 2200) .. "\n" .. cut(notes, 3600 - math.min(2200, #table.concat(fails, "\n")))
    save_put(0, rep .. "\nDONE")
  end
end
function _draw() cls(0); print(finished and "LOGIC DONE" or "LOGIC " .. ji .. "/" .. #tests, 0, 0) end
