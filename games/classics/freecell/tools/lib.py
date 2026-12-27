import os, subprocess
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
T = "../../../cli/dist/tiny9-linux-x86_64"
KEY = {"l": "left", "r": "right", "u": "up", "d": "down", "a": "a", "b": "b", "x": "x", "y": "y", "s": "start"}
bad = []


def keys(s, gap=1):
    return "; ".join(f"press {KEY[c]} 1; run {gap}" for c in s if c != " ")


def play(name, cmds, asserts, board="esp32s3-ls027b7dh01-400x240"):
    c = f"board {board}; load main.lua; {cmds}; shot out/t-{name}.png; " + "; ".join("peek " + a for a in asserts) + "; log"
    r = subprocess.run([T, "-c", c], capture_output=True, text=True)
    o = r.stdout.splitlines()
    v = [o[i + 1].strip() for i, l in enumerate(o) if l.startswith("> peek ")][-len(asserts):]
    for a, x in zip(asserts, v):
        if x != "true":
            bad.append(f"{name}: {a} -> {x}")
    if len(v) < len(asserts) or r.returncode or any("rror" in l for l in o):
        bad.append(f"{name}: rc {r.returncode}\n" + "\n".join(l for l in o if "rror" in l)[:600] + r.stdout[-300:])


def solution(no):
    return subprocess.run(["out/hostlua", "tools/keys.lua", str(no)], capture_output=True, text=True).stdout.strip()


FN = lambda body: "(function() " + " ".join(l.strip() for l in body.strip().splitlines()) + " end)()"
SNAP = "peek " + FN("SNAP = function() local s = '' for p = 1, 16 do s = s .. '|' .. table.concat(P[p], ',') end return s end return true")
ALL52 = FN("local n, s = 0, {} for p = 1, 16 do for v in all(P[p]) do if s[v] then return false end s[v] = true n += 1 end end return n == 52")
ROW = lambda *r: FN("local t = split('%s', ' ', false) for i = 1, #t do local v = P[9 + (i - 1) %% 8][(i - 1) // 8 + 1] "
                    "if sub('A23456789TJQK', v // 4 + 1, v // 4 + 1) .. sub('SHCD', v %% 4 + 1, v %% 4 + 1) ~= t[i] then return false end end return true" % " ".join(r))
def table(cells, homes, cols):
    q = lambda s: "{" + ",".join(str("A23456789TJQK".index(c[0]) * 4 + "SHCD".index(c[1])) for c in s.split()) + "}"
    h = ["{" + ",".join(str(r * 4 + s) for r in range(n)) + "}" for s, n in enumerate(homes)]
    P = [q(c) for c in (cells + [""] * 4)[:4]] + h + [q(c) for c in (cols + [""] * 8)[:8]]
    return "peek " + FN("P = {" + ",".join(P) + "} hist, autos, plans, dead = {}, {}, {}, {} for p = 9, 16 do if #P[p] > 0 then cur = p break end end place(P) rest() after_change() return true")


# Deal 1 after 27 random moves: moves are left, but there is no solution.
LOST = "2593,3633,2817,2705,3601,3489,433,2833,433,2321,3489,401,2833,433,3601,2337,657,2081,3025,4049,753,2593,673,3617,3729,2193,2273"
RUN5 = table([], [0, 0, 0, 0], ["2S JH TS 9H 8S 7H", "3C QS", "4C AH AS", "5C KD", "6C KH", "7C KC", "8C KS", "9C QC"])
