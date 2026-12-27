import json, os, subprocess, sys
D = os.path.dirname(os.path.abspath(__file__)); sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(D, "../../classics"))
import screens

BIG = ["esp32s3-ls027b7dh01-400x240", "esp32s3-st7305-384x168", "esp32s3-st7305-400x300", "esp32s3-axs15231b-480x320"]
TINY = ["esp32c3-st7567-128x64", "esp32-ssd1306-128x64"]
one = lambda s: " ".join(l.strip() for l in s.strip().splitlines())


def wave(rule, n=12):
    return f"run 5; press a 1; run 20; peek (function() wave = {n - 1} ORDER[{n}] = {rule} next_wave() return true end)(); run 50"


def tick(edge="false"):
    return "peek " + one(f"""(function() for c in all(cells) do local w = wanted(c) c.on = w == true or w == nil and {edge} end return true end)()""")


CARTS = {"big": D + "/../../../engine/build/carts/captcha-the-flak.t9", "tiny": D + "/../../../engine/build/carts-128x64/captcha-the-flak.t9"}


def console_source():
    """Return main.lua with the blobs as strings. The tiny9 console does not load programs with blobs."""
    s, head = open(D + "/main.lua").read(), ""
    for n in ("logo", "flak.xm"):
        v = "BLOB_" + n.replace(".", "_")
        head += '%s = "%s"\n' % (v, "".join("\\%03d" % c for c in open(f"{D}/blobs/{n}", "rb").read()))
        s = s.replace(f'data("{n}")', v)
    return head + s


NEXT = "peek " + one("""(function() for c in all(cells) do if not c.n and next_in_order(c) then cx, cy = (c.i - 1) % 3, (c.i - 1) // 3 end end return true end)()""") + "; press a 1; run 5"
WRONG = "peek " + one("""(function() for c in all(cells) do if not c.n and not next_in_order(c) then cx, cy = (c.i - 1) % 3, (c.i - 1) // 3 end end return true end)()""") + "; press a 1; run 2"
WORD = 'run 5; peek (function() LEXICON = {"RADAR"} return true end)(); ' + wave(8)[len("run 5; "):]
UNIQUE = "(function() for i = 1, #SEQ do for k = 1, i - 1 do if SEQ[i] == SEQ[k] then return false end end end return true end)()"
LAYOUT = "GX + C * N < PX and GY + C * N < SH and BY + 11 < SH and PX + PW <= SW and GY >= HH"
OK, BAD = ['state == "result" and ok', "lives == 3 and streak == 1 and score >= 100"], ['state == "result" and not ok', "lives == 2 and score == 0"]
SEND = "press b 1; run 16"


MARKS = "peek " + one("""(function()
  MN, MW = MN or 0, (MW or 1) + 3
  local snap = function() local s = "" for c in all(cells) do s = s .. c.k end return s end
  for q = MW - 2, MW do local w = q % 14 + 2
    wave = w - 1 ORDER[w] = w % 3 + 1 next_wave() wait = 0 state = "play"
    if marks[#marks] and marks[#marks] < 61 then MBAD = "late mark" end
    while tm > 1 do
      cx, cy = rndi(4), rndi(3)
      local s, at, m = snap(), cells[cy * 3 + cx + 1], marks[1]
      local k = cx < 3 and at.k
      for c in all(cells) do c.age += 1 c.g = max(0, c.g - 1) end
      turn()
      if (snap() ~= s) ~= (tm == m) then MBAD = "wave " .. w .. " rule " .. rule .. " time " .. tm end
      if k and at.k ~= k then MBAD = "changed at the cursor" end
      if tm == m then MN += 1 end
    end
  end
  return true
end)()""")
EDGES = "peek " + one("""(function()
  EN = EN or 0
  for w = 1, 2 do
    wave = 11 ORDER[12] = 4 next_wave()
    for j = 0, 3 do area(j) end
    local full = 0
    for c in all(cells) do if c.a >= 0.3 then full += 1 elseif c.a > 0 then EN += 1 end end
    if full < #big then EBAD = full .. " full squares for " .. #big .. " bursts" end
    state = "check" _draw()
    for c in all(cells) do
      if c.a == 0 then
        local x, y = GX + (c.i - 1) % 4 * C, GY + (c.i - 1) // 4 * C
        for p = 1, C - 1 do for q = 1, C - 1 do if pget(x + p, y + q) == 0 then EBAD = "a point in an empty square" end end end
      end
    end
  end
  return true
end)()""")


HASH = "peek " + one("""(function()
  local h, W, bx, by, bw = 7, C * N, flat and PX or GX, flat and 21 or GY - HH + 21, flat and PW or C * N
  for y = GY, GY + W - 1 do for x = GX, GX + W - 1 do h = (h * 31 + pget(x, y)) % 1000003 end end
  for y = by, by + 4 do for x = bx, bx + bw - 1 do h = (h * 31 + pget(x, y)) % 1000003 end end
  H = H or {} add(H, h) return true
end)()""")
STOP = f"press b 1; {HASH}; " + "; ".join([f"run 1; {HASH}"] * 3) + "; " + "; ".join([f"run 9; {HASH}"] * 2)
SAME = "(function() for i = 2, #H do if H[i] ~= H[1] then return false end end return #H == 6 end)()"
CHANGE = "peek (function() marks = {tm - 6, tm - 100} return true end)(); run 12"


def scenarios(tiny):
    rules = (1, 2, 3, 6) if tiny else (1, 2, 3, 4, 6)
    s = [("title", "run 30", ['state == "title"']),
         ("start", "run 5; press a 1; run 70", ['state == "play" and wave == 1 and rule == 1', LAYOUT, "many(8) >= 3 and many(3) == 1"])]
    for r in rules:
        s.append((f"right{r}", f"{wave(r)}; {tick()}; {SEND}", OK + [f"rule == {r}", LAYOUT]))
    s += [("missed", f"{wave(1)}; {tick()}; peek (function() for c in all(cells) do if c.on then c.on = nil return true end end end)(); {SEND}", BAD + ["err[1] == 1"]),
          ("flag", f"{wave(1)}; {tick()}; peek (function() for c in all(cells) do if c.k == 3 then c.on = true end end return true end)(); {SEND}", BAD + ["err[3] == 1"]),
          ("skip", f"{wave(1)}; {SEND}", BAD),
          ("time", f"{wave(1)}; run 200; run 60", ["lives == 2 and err[4] == 1"]),
          ("timeok", f"{wave(1)}; peek (function() tm = 2 return true end)(); {tick()}; run 18", OK),
          ("fading", f"{wave(1)}; {tick()}; peek (function() for c in all(cells) do if c.k == 8 then change(c, 1) c.on = false return true end end end)(); {SEND}", OK),
          ("keys", "run 5; press a 1; run 70; press left 1; run 2; press up 1; run 2; press a 1; run 2",
           ["cx == 0 and cy == 0 and cells[1].on == true"]),
          ("button", f"{wave(1)}; {tick()}; press right 1; run 2; press right 1; run 2; peek cx == N; press a 1; run 16", OK),
          ("still", f"{wave(1)}; peek (function() E0 = 0 cx, cy = 1, 1 K0 = cells[5].k return true end)(); run 100", ["cells[5].k == K0"]),
          ("stop1", f"{wave(1)}; {CHANGE}; {tick()}; {STOP}", [SAME, 'state == "result" and ok', "#marks == 1"]),
         ("stop2", f"{wave(2)}; {CHANGE}; {tick()}; {STOP}", [SAME, 'state == "result" and ok', "many(7) > 1"]),
         ("stoptime", f"{wave(1)}; {tick()}; peek (function() tm = 1 marks = {{}} return true end)(); run 1; {HASH}; " + "; ".join([f"run 4; {HASH}"] * 5), [SAME, 'state == "result" and ok']),
         ("moves", f"{wave(1)}; {CHANGE}; {HASH}; run 9; {HASH}", ["H[1] ~= H[2]"]),
         ("marks", f"{wave(1)}; {"; ".join([MARKS] * 20)}", ["MBAD == nil", "MN > 60"]),
         ("over", f"{wave(1)}; peek (function() lives, score = 1, 777 return true end)(); {SEND}; run 90",
           ['state == "over" and lives == 0', "best == 777 and dget(0) == 777 and human > 0 and human < 100"]),
          ("again", f"{wave(1)}; peek (function() lives, score = 1, 777 return true end)(); {SEND}; run 90; press a 1; run 2",
           ['state ~= "over" and wave == 1 and lives == 3 and score == 0'])]
    if not tiny:
        s += [("edge", f"{wave(4)}; {tick('true')}; {SEND}; run 25", OK + ["score > 150 and nits > 0 and nits == seen"]),
              ("noedge", f"{wave(4)}; {tick()}; {SEND}; run 25", OK + ["nits == 0 and seen > 0 and score <= 200"]),
              ("fulls", f"{wave(4)}; peek (function() for c in all(cells) do if c.a >= 0.3 then FC = c end if edge(c) then c.on = true end end return true end)(); {SEND}", BAD + ["err[1] == 1", "nits == 0"]),
              ("empty", f"{wave(4)}; {tick()}; peek (function() for c in all(cells) do if c.a == 0 then c.on = true return true end end end)(); {SEND}", BAD + ["err[2] == 1"]),
              ("bigs", f"{wave(4)}; {"; ".join([EDGES] * 20)}", ["EBAD == nil", "EN > 60"]),
              ("areas", wave(4), ["(function() local t, w = 0, 0 for c in all(cells) do t += c.a if c.a >= 0.3 then w += 1 end end return t > 0.4 and w >= 1 end)()"]),
              ("clear", wave(5) + "; " + "; ".join([
                  "peek (function() for c in all(cells) do if c.k == 8 then cx, cy = (c.i - 1) % N, (c.i - 1) // N end end return true end)(); press a 1; run 27"] * 3)
               + "; peek (function() for c in all(cells) do if c.k == 8 then c.k = 1 end end return true end)(); " + SEND, OK + ["rule == 5"]),
              ("order", f"{wave(7)}; run 80; " + "; ".join([NEXT] * 4) + "; run 12", OK + ["#SEQ == 4", UNIQUE]),
              ("disorder", f"{wave(7)}; run 80; {NEXT}; {WRONG}", BAD),
              ("replay", f"{wave(7)}; run 80; {NEXT}; press b 1; run 4; peek again; run 66", ['state == "play" and not again', "step == 1", "lives == 3"]),
              ("word", f"{WORD}; " + "; ".join([NEXT] * 5) + "; run 12", OK + ['word == "RADAR"']),
              ("misspelled", f"{WORD}; {NEXT}; {WRONG}", BAD),
              ("reload", f"{WORD}; {NEXT}; peek (function() LEXICON = {{'TANK'}} return true end)(); press b 1; run 2", ['word == "TANK" and step == 0', "lives == 3"]),
              ("early", f"{wave(5)}; {SEND}", BAD),
              ("wrong5", f"{wave(5)}; peek (function() for c in all(cells) do if c.k == 3 then cx, cy = (c.i - 1) % N, (c.i - 1) // N end end return true end)(); press a 1; run 3", BAD)]
    return s


def carts():
    T, bad = screens.TINY9, []
    if os.path.getsize(CARTS["tiny"]) > 4096: bad.append("the 128x64 cart is over 4096 bytes")
    for k, bs in (("big", BIG), ("tiny", TINY)):
        for b in bs:
            o = f"{D}/out/test/check-{b}"
            r = subprocess.run([T, "check", CARTS[k], "--board", b, "--out", o], capture_output=True, text=True)
            j = json.load(open(o + "/report.json"))
            print(f"{k} {b}: {'PASS' if j['pass'] else 'FAIL'} worst {j['chip']['worst_ms']} ms, heap {j['memory']['heap_peak_kb']} of {j['memory']['heap_kb']} KB")
            if r.returncode or not j["pass"] or j["runtime_errors"] or j["unknown_functions"]: bad.append(f"{k} {b}: {r.stdout[:400]}")
        r = subprocess.run([T, "check", CARTS[k], "--sizes", *(["min"] if k == "tiny" else []), "--out", f"{D}/out/test/sizes-{k}"], capture_output=True, text=True)
        if r.returncode: bad.append(f"{k}: --sizes\n{r.stdout[-900:]}")
    print("\n".join("FAIL " + b for b in bad) or "carts ok"); return bad


if __name__ == "__main__":
    if len(sys.argv) > 1:
        tiny = sys.argv[1] == "tiny"; screens.run(f"{D}/out/test/{sys.argv[1]}/test.py", scenarios(tiny), boards=TINY if tiny else BIG)
    subprocess.run(["sh", D + "/pack.sh"], check=True)
    rc = 0
    for k, s in (("big", console_source()), ("tiny", open(D + "/out/tiny.lua").read())):
        os.makedirs(f"{D}/out/test/{k}", exist_ok=True); open(f"{D}/out/test/{k}/main.lua", "w").write(s)
        rc |= subprocess.run([sys.executable, __file__, k]).returncode
    sys.exit(1 if carts() or rc else 0)
