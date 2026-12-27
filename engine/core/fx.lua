
do
  local N = _fxn
  _fxn = nil
  local ease_id, ease_at, bigprint, cfont = N.ease_id, N.ease_at, N.bigprint, N.font
  local max, min, flr, sin, ease = N.max, N.min, N.flr, N.sin, N.ease
  local tweens, tr_cb = {}, nil

  -- tween(obj, field, to, frames [, ease [, done]]) or tween(obj, {x=, y=}, frames [, ease [, done]]). frames counts updates. Returns the tween.
  function tween(obj, a, b, c, d, e)
    local to, frames, name, done
    if type(a) == "table" then to, frames, name, done = a, b, c, d else to, frames, name, done = {[a] = b}, c, d, e end
    if type(obj) ~= "table" then return end
    local id = ease_id(name or "outQuad")
    if id < 0 then note("ease:" .. tostr(name), "tween(obj, field, to, frames, ease): unknown easing '" .. tostr(name) .. "'; see ease()") id = 0 end
    local from = {}
    for k in pairs(to) do from[k] = obj[k] or 0 end
    for _, tw in ipairs(tweens) do if tw.obj == obj then for k in pairs(to) do tw.to[k] = nil end end end
    local tw = {obj = obj, from = from, to = to, frames = max(1, floor(frames or 30)), t = 0, id = id, done = done}
    tweens[#tweens + 1] = tw
    return tw
  end

  function tween_stop(obj, field)
    for _, tw in ipairs(tweens) do
      if tw.obj == obj then if field == nil then tw.to = {} else tw.to[field] = nil end end
    end
  end

  local function tween_step()
    local i = 1
    while i <= #tweens do
      local tw = tweens[i]
      tw.t += 1
      local k, last, live = ease_at(tw.id, tw.t / tw.frames), tw.t >= tw.frames, false
      for f, v in pairs(tw.to) do
        live = true
        tw.obj[f] = last and v or tw.from[f] + (v - tw.from[f]) * k
      end
      if last or not live then
        tremove(tweens, i)
        if last and tw.done then tw.done(tw.obj) end
      else i += 1 end
    end
  end

  -- transition(kind, frames [, f]) covers and uncovers the screen. f() runs while the screen is covered and can switch screens.
  function transition(kind, frames, f, x, y)
    _transition(kind, frames, x, y)
    tr_cb = type(f) == "function" and f or nil
  end

  -- transition_cover keeps the screen covered until transition_uncover. f() runs when the screen is covered. transitioning() is true throughout.
  function transition_cover(kind, frames, f, x, y)
    _transition(kind, frames, x, y, 1)
    tr_cb = type(f) == "function" and f or nil
  end
  function transition_uncover(kind, frames, x, y)
    _transition(kind, frames, x, y, 2)
    tr_cb = nil
  end

  -- Timer callbacks run at the start of the update, before update(). At most 512 timers exist (TC_TIMERS). A full pool gives nil.
  local timer_start, timer_next, timer_cancel, timer_clear = N.timer_start, N.timer_next, N.timer_cancel, N.timer_clear
  local timers, tmax = {}, 512
  local function add_timer(frames, f, repeating)
    if type(f) ~= "function" then return end
    local h = timer_start(max(1, floor(frames or 1)), repeating and 1 or 0)
    if h == 0 then note("timers", "after/every: at most " .. tmax .. " timers at once, or no memory left for the timer table; this one was not started") return end
    timers[h] = {f, repeating}
    return h
  end
  -- every(p, f) with a fractional p or p below 1 runs f once per p updates on average, at most 4 times per update. A larger backlog is dropped.
  local slow, slow_h = {}, 1000
  local function every_slow(p, f)
    slow_h += 1
    slow[#slow + 1] = {h = slow_h, p = max(p, 0.25), acc = 0, f = f}
    return slow_h
  end
  local function slow_step()
    local live = {table.unpack(slow)}
    for _, s in ipairs(live) do
      s.acc += 1
      local n = 0
      while s.acc >= s.p and n < 4 and not s.dead do s.acc -= s.p n += 1 s.f() end
      if s.acc >= s.p then s.acc = 0 end
    end
  end
  function after(frames, f) return add_timer(frames, f, false) end
  function every(frames, f)
    if type(f) == "function" and type(frames) == "number" and (frames < 1 or frames % 1 ~= 0) then return every_slow(frames, f) end
    return add_timer(frames, f, true)
  end
  function cancel(h)
    if not h then return end
    if h > 1000 then
      for i, s in ipairs(slow) do if s.h == h then s.dead = true tremove(slow, i) break end end
      return
    end
    timers[h] = nil timer_cancel(h)
  end
  function cancel_all() timers = {} slow = {} timer_clear() end
  local function timer_step()
    local h = timer_next()
    while h ~= 0 do
      local t = timers[h]
      if t then
        if not t[2] then timers[h] = nil end
        t[1]()
      end
      h = timer_next()
    end
  end

  local fx_update, fx_clear0 = __update, N.fx_clear
  function fx_clear() tweens = {} tr_cb = nil timers = {} slow = {} timer_clear() fx_clear0() end
  function __update()
    if tr_cb and _transition_mid() then local f = tr_cb tr_cb = nil f() end
    if next(timers) then timer_step() end
    if slow[1] then slow_step() end
    tween_step()
    fx_update()
  end

  function jingle(name) music("jingle_" .. tostr(name)) end

  -- Call title and gameover every frame from _draw. Both reset camera, clip and fill pattern. gameover dims the frame drawn before the call.
  local seen = {}
  local function age(key)
    local f = frame()
    if not seen[key] or f - seen[key][2] > 3 then seen[key] = {f, f} end
    seen[key][2] = f
    return f - seen[key][1]
  end
  local function cprint(s, y, c, scale)
    local f = cfont()
    local w = (utf8.len(s) or #s) * (f == 2 and 8 or 6) * (scale or 1)
    if scale then bigprint(s, (SCREEN_W - w) // 2, y, scale, c) else print(s, (SCREEN_W - w) // 2, y, c) end
  end
  local function fit(s, width, most)
    local k, w = most or 4, cfont() == 2 and 8 or 6
    local n = utf8.len(s) or #s
    while k > 1 and n * w * k > width do k -= 1 end
    return k
  end
  local function say(s, y, c)
    cprint(s, y, c or 7, fit(s, SCREEN_W - 40, 2))
  end

  function title(o)
    o = o or {}
    local a, f, W, H = age("title"), frame(), SCREEN_W, SCREEN_H
    camera() clip() fillp() cls(0)
    for i = 0, 31 do if (f // 6 + i * 3) % 7 ~= 0 then pset((i * 97 + 31) % W, (i * 53 + 17) % H, 7) end end
    rrect(4, 4, W - 8, H - 8, 6, 7)
    local name = tostr(o.name or "GAME")
    cfont(2)
    local k = fit(name, W - 60, 5)
    local y0, y1 = 32, 32 + 16 * k + 24
    local e = ease("outBounce", min(1, a / 30))
    rectfill(10, y0, W - 10, y1, 7)
    fillp(0x5a5a)
    rectfill(10, y0 - 10 + (f // 4) % 2, W - 10, y0 - 3, 7)
    rectfill(10, y1 + 3, W - 10, y1 + 10 - (f // 4) % 2, 7)
    fillp()
    clip(10, y0, W - 20, y1 - y0 + 1)
    cprint(name, y0 + 12 + flr(sin(f / 60) * 3) - flr((1 - e) * (16 * k + 24)), 0, k)
    clip()
    cfont(0)
    local y = y1 + 12
    if o.sub then say(tostr(o.sub), y) y += 24 end
    if o.best and o.best > 0 then say("BEST " .. tostr(o.best), y) end
    if a > 20 and (f // 15) % 2 == 0 then say(tostr(o.prompt or "Press Ⓐ to start"), H - 42) end
    if o.hint then cprint(tostr(o.hint), H - 16, 7) end
  end

  function gameover(o)
    o = o or {}
    local a, f, W, H = age("gameover"), frame(), SCREEN_W, SCREEN_H
    camera() clip()
    fillp(0x1414) rectfill(0, 0, W, H, 0) fillp()
    local pw, ph = 300, 160
    local e = ease("outBack", min(1, a / 20))
    local px, py = (W - pw) // 2, flr((H - ph) / 2 + (1 - e) * -(H / 2 + ph))
    rectfill(px, py, px + pw, py + ph, 0)
    rrect(px, py, pw, ph, 8, 7)
    rrect(px + 4, py + 4, pw - 8, ph - 8, 5, 7)
    local name = tostr(o.name or "GAME OVER")
    cfont(2)
    cprint(name, py + 12, 7, fit(name, pw - 30, 4))
    cfont(0)
    local y = py + 12 + 16 * fit(name, pw - 30, 4) + 8
    if o.score then say("SCORE " .. tostr(o.score), y) y += 22 end
    if o.best then
      if o.score and o.score >= o.best and o.score > 0 then
        if (f // 8) % 2 == 0 then say("NEW BEST!", y) end
      else say("BEST " .. tostr(o.best), y) end
    end
    if a > 25 and (f // 15) % 2 == 0 then say(tostr(o.prompt or "Press Ⓐ"), py + ph - 28) end
  end
end
