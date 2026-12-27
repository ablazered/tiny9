do
local Z = Gm.zone
local ROWS_PER_SLICE = 10

local function select_spawn(w, h)
  local vruns, vdists, n, sx, sy = {}, {}, 0, nil, nil
  local rr = array(LW, "u8")
  for x = 0, LW - w do vruns[x], vdists[x] = 0, 0 end
  for y = 0, LH - 1 do
    local hrun, filled = 0, 0
    M.rock_row(y, rr)
    for x = 0, LW - 1 do
      if rr[x] == 0 then hrun = hrun + 1 else hrun = 0; filled = filled + 1 end
      local cx = x - (w - 1)
      if cx >= 0 then
        local vrun, vdist = vruns[cx], vdists[cx]
        if hrun >= w then
          if vdist > 0 then vrun, vdist = 0, 0 end
          vrun = vrun + 1
        else
          if vrun >= h and vdist <= 8 and filled > w // 4 then
            n = n + 1
            if rndi(n) < 1 then sx, sy = cx, y - h end
          end
          vdist = vdist + 1
        end
        vruns[cx], vdists[cx] = vrun, vdist
        filled = filled - rr[cx]
      end
    end
    if y % ROWS_PER_SLICE == ROWS_PER_SLICE - 1 then coroutine.yield() end
  end
  return sx, sy
end

local function find_zone()
  while Z.w >= 5 do
    local x, y = select_spawn(Z.w, Z.h - 8)
    if x then
      Z.x1, Z.y1, Z.x2, Z.y2 = x, y, x + Z.w, y + Z.h
      Z.timeout, Z.contender, Z.frames, Z.holder = Opt.zone * 70, -1, 0, -1
      return
    end
    Z.w, Z.h = Z.w // 2, Z.h // 2
  end
end

function Gm.zone_start()
  Z.w, Z.h, Z.x1, Z.holder, Z.contender, Z.frames, Z.timeout = 50, 34, nil, -1, -1, 0, 0
  Gm.zone_co = coroutine.create(find_zone)
end

local function zone_tick()
  if Gm.zone_co then                                   -- Zone search in progress: resume one slice per frame, on the first tick of each frame.
    if Gm.tick_n % 7 < 3 then
      local ok, err = coroutine.resume(Gm.zone_co)
      if not ok then error(err) end
      if coroutine.status(Gm.zone_co) == "dead" then Gm.zone_co = nil end
    end
    return
  end
  if not Z.x1 then return end
  local contender, n = -1, 0
  for _, w in ipairs(Gm.worms) do
    local x, y = ftoi(w.x), ftoi(w.y)
    if w.vis and x >= Z.x1 and x < Z.x2 and y >= Z.y1 and y < Z.y2 then contender = w.id; n = n + 1 end
  end
  if n == 0 then contender = Z.holder end
  if n <= 1 then
    if contender < 0 or (Z.contender ~= contender and Z.frames ~= 0) then
      if Z.frames == 0 then Z.contender, Z.holder = contender, -1
      else Z.frames = Z.frames - 1; if Z.frames == 0 then Z.contender, Z.holder = contender, -1 end end
    else
      Z.contender = contender
      if Z.frames < 70 then
        Z.frames = Z.frames + 1
        if Z.frames >= 70 and Z.holder ~= Z.contender then
          local t = Z.timeout + (Z.contender >= 0 and Opt.zone * 70 // 4 or Opt.zone * 70 // 8)
          Z.timeout, Z.holder = math.min(t, Opt.zone * 70), Z.contender
        end
      end
    end
  end
  local dec
  if Z.holder >= 0 then
    if Gm.tick_n % 70 == 0 then local h = Gm.worms[Z.holder]; h.timer = h.timer + 1 end
    dec = true
  else dec = Gm.tick_n % 4 == 0 end
  if dec then
    Z.timeout = Z.timeout - 1
    if Z.timeout <= 0 then Gm.zone_co = coroutine.create(find_zone) end
  end
end

function Gm.mode_tick()
  if Opt.mode == 2 then
    local it = Gm.it and Gm.worms[Gm.it]
    if it and Gm.worms[1].vis and Gm.worms[2].vis and Gm.tick_n % 70 == 0 and it.timer < Opt.tag then it.timer = it.timer + 1 end
  elseif Opt.mode == 3 then zone_tick() end
end
end
