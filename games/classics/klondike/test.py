"""Klondike game scenarios. Screenshots are saved to out/scr/."""
import os, subprocess, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import screens

BOARDS = ["esp32s3-ls027b7dh01-400x240", "esp32-ssd1306-128x64", "esp32c3-st7567-128x64", "esp32s3-st7305-384x168", "esp32s3-st7305-400x300",
          "esp32s3-axs15231b-480x320"]


def lua(s):
    return " ".join(line.strip() for line in s.strip().splitlines())


HELP = "peek " + lua("""
(function()
  VALID = function()
    local seen, n = {}, 0
    for p = 1, 13 do
      local A = P[p]
      for i = 1, #A do
        local v = A[i]
        if seen[v % 64] then return "twice " .. v end
        seen[v % 64], n = true, n + 1
        if p == 1 and v >= 64 or p == 2 and v < 64 then return "stock or waste face " .. p end
        if p > 2 and p < 7 and (v < 64 or rk(v) ~= i - 1 or su(v) ~= su(A[1])) then return "foundation " .. p end
        if p > 6 and i > 1 and A[i - 1] >= 64 and (v < 64 or rk(A[i - 1]) ~= rk(v) + 1 or su(A[i - 1]) % 2 == su(v) % 2) then return "column " .. p end
      end
      if p > 6 and #A > 0 and A[#A] < 64 then return "column top face down " .. p end
    end
    return n == 52 or "count " .. n
  end
  SNAP = function()
    local s = ""
    for p = 1, 13 do s = s .. "|" .. table.concat(P[p], ",") end
    return s
  end
  FIND = function()
    for a = 7, 13 do
      local u = nup(a)
      for b = 7, 13 do
        if u > 0 and b ~= a and fits(P[a][#P[a] - u + 1], b, u) and #P[b] > 0 then cur, dep, FA, FB, FU = a, u, a, b, u return b - a end
      end
    end
    return false
  end
  return true
end)()""")

BOT = "peek " + lua("""
(function()
  local idle, moves = 0, 0
  while state == "play" and idle < 40 and moves < 3000 do
    local done = false
    for a = 2, 13 do if not done and (a == 2 or a > 6) and home(a) then done = true end end
    for a = 7, 13 do
      local u, m = nup(a), #P[a]
      for b = 7, 13 do
        if not done and u > 0 and m > u and b ~= a and fits(P[a][m - u + 1], b, u) then mv(a, b, u) done = true end
      end
    end
    for b = 7, 13 do if not done and top(2) and fits(top(2), b, 1) then mv(2, b, 1) done = true end end
    if done then idle = 0 else draw_stock() idle = idle + 1 end
    moves = moves + 1
    BOTV = BOTV or VALID()
    if VALID() ~= true then BOTV = VALID() break end
  end
  BOTM = moves
  return true
end)()""")

NEARWIN = "peek " + lua("""
(function()
  for p = 1, 13 do P[p] = {} end
  for s = 0, 3 do for r = 0, 12 do if s > 0 or r < 12 then add(P[3 + s], 64 + s * 13 + r) end end end
  P[7] = {64 + 12}
  cur, dep, going, tm = 7, 1, true, 4000
  return true
end)()""")

TALL = "peek " + lua("""
(function()
  local d = {}
  for i = 0, 51 do d[i] = true end
  local run = {}
  for r = 12, 0, -1 do local s = (12 - r) % 2 add(run, 64 + s * 13 + r) d[s * 13 + r] = nil end
  P[10] = {}
  local rest = {}
  for i = 0, 51 do if d[i] then add(rest, i) end end
  for i = 1, 6 do add(P[10], rest[i]) end
  for v in all(run) do add(P[10], v) end
  P[1] = {}
  for i = 7, #rest do add(P[1], rest[i]) end
  for p = 7, 13 do if p ~= 10 then P[p] = {} end end
  for p = 2, 6 do P[p] = {} end
  cur, dep = 10, 7
  return true
end)()""")

HELDSCAN = lua("""
(function()
  local s0, c0 = SNAP(), card
  card = function(v, x, y, h)
    if x < 0 or y < 0 or x + CW > SW or y + h > SH then HELDBAD = "card at " .. x .. "," .. y .. " pile " .. cur end
    c0(v, x, y, h)
  end
  for c = 1, 13 do
    cur, dep = c, 1
    _draw()
    if SNAP() ~= s0 then HELDBAD = "table changed at pile " .. c end
  end
  card = c0
  return true
end)()""")

FIT = "(function() local m, sel = ys(cur) return YS[m] + CH + K <= SH and YS[1] >= BY and m == 19 end)()"
START = HELP + "; run 5; press a 1; run 3"
MOVE = START + "; peek FIND(); press a 1; run 1"

GAME = os.path.dirname(os.path.abspath(__file__))
CART = os.path.join(GAME, "../../../engine/build/carts/klondike.t9")


def lazy_names():
    import minify
    src = "score = {11, 22}\nfunction _init() printh('A ' .. table.concat({unpack(score)}, ' ')) %s end\nfunction _draw() cls(0) end\n"
    bad = []
    for more in ("", "score = {unpack(score)} " * 4):
        text = minify.minify(src % (more + "printh('B ' .. #score)"), True)
        f = os.path.join(GAME, "out", "lazy.lua")
        with open(f, "w") as o:
            o.write(text)
        subprocess.run([screens.TINY9, "run", f, "--frames", "1", "--out", os.path.join(GAME, "out", "lazy")], cwd=GAME, capture_output=True)
        log = open(os.path.join(GAME, "out", "lazy", "engine.log")).read()
        if "A 11 22" not in log or "B 2" not in log:
            bad.append(f"minify --short: unpack is lost: {text!r}")
    return bad


def shipped():
    import minify
    from lua_lex import TokenStream
    bad = []
    keys = ";".join(l for l in open(os.path.join(GAME, "perf.keys")).read().splitlines() if not l.startswith("#"))
    for b in ("esp32s3-ls027b7dh01-400x240", "esp32c3-st7567-128x64"):
        for src in ("main.lua", CART):
            os.makedirs(os.path.join(GAME, "out", "same", b), exist_ok=True)
            subprocess.run([screens.TINY9, "run", src, "--board", b, "--frames", "700", "--keys", keys, "--shots", "100,300,500,699",
                            "--out", os.path.join(GAME, "out", "same", b, os.path.basename(src))], cwd=GAME, capture_output=True)
        for f in (100, 300, 500, 699):
            a, c = (open(os.path.join(GAME, "out", "same", b, n, f"f{f}.png"), "rb").read() for n in ("main.lua", "klondike.t9"))
            if a != c:
                bad.append(f"{b}: frame {f} of the cart differs from main.lua")
    names, _ = minify.short_names(open(os.path.join(GAME, "main.lua")).read())

    def ren(e):
        ts, out, last = TokenStream(e, "test"), [], 0
        for k, t in enumerate(ts.toks):
            if t.kind == "name" and t.text in names and not ts.is_field(k) and not ts.is_key(k):
                out += [e[last:t.start], names[t.text]]
                last = t.end
        return "".join(out) + e[last:]
    for b in ("esp32-ssd1306-128x64", "esp32c3-st7567-128x64"):
        cmd = (f"board {b}; load {CART}; {ren(HELP)}; run 11; press down 1; run 1; press a 1; run 3; {ren(BOT)}; "
               f"peek {ren('state')}; run 1500; peek {ren('state')}; peek {ren('wins')}; log")
        out = [l.strip() for l in subprocess.run([screens.TINY9, "-c", cmd], cwd=GAME, capture_output=True, text=True).stdout.splitlines()]
        vals = [out[i + 1] for i, l in enumerate(out) if l.startswith("> peek ") and i + 1 < len(out)][-3:]
        if vals != ['"win"', '"over"', "1"] or any("error" in l for l in out):
            bad.append(f"{b}: the cart's won deal gives {vals}")
    return bad


bad = lazy_names() + shipped()
for f in bad:
    print("FAIL:", f)
if bad:
    sys.exit(1)

screens.run(__file__, [
    ("menu", HELP + "; run 20", ['state == "menu"', "VALID() == true", "#P[1] == 24 and #P[13] == 7"]),
    ("deal", START + "; press up 1; run 2; press a 1; run 2; press right 1; run 2",
     ['state == "play"', "#P[2] == 1 and #P[1] == 23", "cur == 2", "VALID() == true"]),
    ("take", MOVE + "; peek (function() cur = FB return true end)(); press a 1; run 2",
     ["hold == 0", "#P[FB] > 0 and nup(FB) >= FU", "VALID() == true", "#U == 2"]),
    ("undo", MOVE + "; peek (function() S0, P0, cur = SNAP(), pts, FB return true end)(); press a 1; run 2; press y 1; run 2",
     ["#U == 0", "SNAP() == S0 and pts == P0", "VALID() == true"]),
    ("f2f", START + "; peek (function() P[3] = {64 + 13} add(P[7], deli(P[1], 1)) cur = 3 return true end)(); press a 1; run 1; "
     "press right 1; run 1; press a 1; run 1", ["#P[3] == 1 and #P[4] == 0", "pts == 0 and #U == 0", "hold == 0"]),
    ("confirm", START + "; press up 1; run 1; press a 1; run 2; press start 1; run 1; press down 1; run 1; press a 1; run 1",
     ['state == "menu" and ask == 2', "#P[2] == 1"]),
    ("confirmed", START + "; press up 1; run 1; press a 1; run 2; press start 1; run 1; press down 1; run 1; press a 1; run 1; "
     "press a 1; run 2", ['state == "play" and #P[2] == 0 and #U == 0', "played == 1 and wins == 0 and dget(5) == 1"]),
    ("unplayed", HELP + "; run 5; press down 1; run 1; press a 1; run 2", ['state == "play"', "played == 0 and dget(5) == 0"]),
    ("resumed", START + "; press up 1; press a 1; peek (function() _init() return true end)(); press down 1; run 1; press a 1; run 1; press a 1; run 2",
     ['state == "play" and #P[2] == 0', "played == 1"]),
    ("held", START + "; " + TALL + "; peek (function() dep = 13 return true end)(); press a 1; run 1; peek " + HELDSCAN,
     ["HELDBAD == nil", "hold == 10 and hn == 13", "VALID() == true"]),
    ("held3", HELP + "; run 5; press down 1; run 1; press down 1; run 1; press a 1; run 2; press up 1; run 1; press a 1; run 2; "
     "press right 1; run 1; press a 1; run 2", ["hold == 2 and #P[2] == 3", "VALID() == true"]),
    ("corrupt", HELP + "; peek (function() dset(0, 1) save_put(256, string.rep('\\255', 300)) _init() return true end)(); run 2",
     ['state == "menu"', "VALID() == true", "dget(0) == 1 and save_get(256, 1) ~= '\\255'"]),
    ("draw3", HELP + "; run 5; press down 1; run 1; press down 1; run 1; press a 1; run 2; press up 1; run 1; "
     "press a 1; run 2; press a 1; run 2", ["draw_n == 3 and #P[2] == 6 and #P[1] == 18", "VALID() == true"]),
    ("blink", START + "; press a 1; run 2; press a 1; run 1", ["hint > tt and hv == top(7)", "hold == 0 and #U == 0"]),
    ("double", START + "; " + NEARWIN + "; press a 1; run 2; press a 1; run 2", ['state == "win"']),
    ("tall", START + "; " + TALL + "; run 2", [FIT, "VALID() == true"]),
    ("home", START + "; " + NEARWIN + "; press up 1; run 1; press down 1; run 1; press x 1; run 40",
     ['state == "win"', "wins == 1"]),
    ("over", START + "; " + NEARWIN + "; press x 1; run 2000",
     ['state == "over"', "wins == 1 and played == 1 and dget(4) == 1 and dget(0) == 0", "final == score() + bonus and bonus == 700000 // (4000 // 30)"]),
    ("save", HELP + "; run 5; press down 1; run 1; press down 1; run 1; press a 1; run 2; press up 1; run 1; press a 1; run 40; "
     "press start 1; run 1; peek (function() S0, P0, T0 = SNAP(), pts, tm P[7], pts, tm, draw_n = {}, 99, 1, 1 return restore() end)()",
     ["SNAP() == S0 and pts == P0 and tm == T0 and T0 > 30", "draw_n == 3", "VALID() == true"]),
    ("botwin", HELP + "; run 11; press down 1; run 1; press a 1; run 3; " + BOT + "; run 30",
     ["BOTV == true", 'state == "win"', "wins == 1"]),
    ("bot", START + "; " + BOT + "; run 2", ["BOTV == true", "BOTM > 10", 'state == "play" or state == "win"']),
], boards=BOARDS)
