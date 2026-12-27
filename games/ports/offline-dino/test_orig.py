"""Compares this game with the original (orig/orig.py) frame by frame, using a bot and the same keys and random numbers.
Arguments: [SEEDS] [WIDTH].
T9_BROWSER_PY: a Python with playwright and Chromium.
TYPESCRIPT: the file lib/typescript.js of the npm package typescript."""
import json, os, subprocess, sys
os.chdir(os.path.dirname(os.path.abspath(__file__)))
T = '../../../cli/dist/tiny9-linux-x86_64'
PW = os.environ.get('T9_BROWSER_PY', sys.executable)
BOT = r'''
local s, b, hold, n, seed = 1, 0, 0, -1, %d
function R() s = (s * 75 + 74) %% 65537 return s / 65537 end
local rs, upat, low = seed, 0, 0
local function q(k) rs = (rs * 171 + 11213) %% 53125 return rs * k // 53125 end
function btn()
  if n < 60 then return 0 end
  if n == 60 then return 16 end
  if n < 64 or state == "wait" then return 0 end
  if state == "over" then                               -- the key goes up before or after the 1200 ms, sometimes with down held
    if over == 0 then upat, low = 66 + q(14), q(3) == 0 and 8 or 0 end
    return low + ((over > 50 and over < upat or over > 85 and over < 90) and 16 or 0)
  end
  local t = D[1]
  if hold > 0 then
    hold -= 1
    if b & 20 ~= 0 and q(8) == 0 then b = b ~ (q(2) == 0 and 4 or 16) end      -- up and A together, one of them goes up
    return b
  end
  b = 0
  if t.jump then if t.v > -20000 and q(100) < %d then b, hold = 8, 3 + q(20) end return b end
  local o
  for p in all(O) do if p.x + p.w > t.x + 6 then o = p break end end
  if not o then return 0 end
  local d, v = o.x - t.x - 40, (speed + o.off) / 1000
  if o.y == 50 then if q(20) == 0 then b, hold = 8, q(15) end return b end
  if o.y == 75 and q(4) > 0 then if d < v * 6 then b = 8 end return b end
  if d < v * (4 + q(6)) then b, hold = q(2) == 0 and 16 or 4, 4 + q(18) end
  return b
end
local u = _update60
function _update60()
  n += 1
  local k = btn()
  local f = btn
  btn = function() return k end
  u()
  btn = f
  local t, l = D[1], {}
  for o in all(O) do add(l, (o.q[2] == 17 and "cS" or o.q[2] == 25 and "cL" or "pa") .. o.n .. "@" .. o.x .. "," .. o.y .. (o.q[2] == 46 and "f" .. o.f or "")) end
  printh("#" .. table.concat({n, state == "play" and 1 or 0, state == "over" and 1 or 0, t.x, t.y, t.duck and 1 or 0, night and 1 or 0, string.format("%%05d", meter), flashk > 0 and 1 or 0, table.concat(l, " "), string.format("%%.3f", speed / 1000), k}, "|"))
end
'''
cut = lambda o: o[1:8] + ['' if o[2] == '1' else o[8]] + o[9:11]
seeds, W = int(sys.argv[1]) if len(sys.argv) > 1 else 3, int(sys.argv[2]) if len(sys.argv) > 2 else 400
N, LATE, bad = 14000, 1500, 0
os.makedirs('out/t', exist_ok=True)
for seed in range(1, seeds + 1):
    open('out/t/t.lua', 'w').write(open('out/offline-dino.lua').read() + BOT % (seed * 977, 0 if seed % 2 else 8))
    board = {400: 'esp32s3-ls027b7dh01-400x240', 384: 'esp32s3-st7305-384x168', 480: 'esp32s3-axs15231b-480x320'}[W]
    r = subprocess.run([T, 'run', 'out/t/t.lua', '--frames', str(N), '--board', board, '--out', 'out/t/o', '--seed', str(seed)], capture_output=True, text=True)
    rep = json.loads(r.stdout); assert not rep['runtime_errors'], rep['runtime_errors']
    ours = [l.rstrip('\n').split('#', 1)[1].split('|') for l in open('out/t/o/engine.log') if '#' in l and l.count('|') == 11]
    keys, was = [], 0                                # The original starts only after the blinking ends, so the frame numbers are shifted by LATE - 60.
    for o in ours:
        n, k = int(o[0]) + LATE - 60, int(o[11])
        for bit, code in ((16, 32), (4, 38), (8, 40)):
            if (k ^ was) & bit: keys.append([n, 'down' if k & bit else 'up', code])
        was = k
    json.dump(keys, open('out/t/k.json', 'w'))
    json.dump(keys, open(f'out/t/k{seed}-{W}.json', 'w'))
    subprocess.run([PW, 'orig/orig.py', str(W), str(len(ours) + LATE - 60), '../out/t/k.json', '../out/t/orig.txt'], check=True, stdout=subprocess.DEVNULL)
    orig = [l.rstrip('\n').split('|') for l in open('out/t/orig.txt')]
    same = first = 0
    for o in ours[60:]:
        g = orig[int(o[0]) + LATE - 60]
        if cut(o) == cut(g): same += 1
        elif not first:
            first = 1; bad += 1
            i = int(o[0]); print('first difference in frame', i)
            for j in range(i - 2, i + 3): print('  ours', '|'.join(ours[j])); print('  orig', '|'.join(orig[j + LATE - 60]))
    runs = sum(a[2] == '0' and b[2] == '1' for a, b in zip(ours, ours[1:]))
    print(f'seed {seed} width {W}: {same} of {len(ours) - 60} frames equal, crashes {runs}, best score {max(int(o[7]) for o in ours)}, night frames {sum(o[6] == "1" for o in ours)}, birds {sum("pa" in o[9] for o in ours)}, duck {sum(o[5] == "1" for o in ours)}')
sys.exit(bad > 0)
