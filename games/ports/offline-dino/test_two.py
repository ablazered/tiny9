import json, os, subprocess, sys
os.chdir(os.path.dirname(os.path.abspath(__file__)))
T = '../../../cli/dist/tiny9-linux-x86_64'
LOG = r'''
local u, n = _update60, -1
function _update60()
  n += 1
  local k = btn()
  u()
  local a, b = D[1], D[2]
  printh("#" .. table.concat({n, state, players, meter, k, a.dead and 1 or 0, a.y, a.pic, b and b.dead and 1 or 0, b and b.y or 0, b and b.pic or 0, best, a.x, b and b.x or 0}, "|"))
end
'''
BOT = r'''
local real, n, loser, h = btn, 0, %d, {0, 0}
local f0 = _update60
local K = 0
function btn() return K end
function _update60()
  n += 1
  K = 0
  if n == 20 then K = 8 elseif n == 40 then K = 4 elseif n == 50 then K = 8 elseif n == 80 then K = 16
  elseif state == "over" and over == 90 then K = 4
  elseif n > 90 and state == "play" and active and not intro then
    for i, t in ipairs(D) do
      local up, down = ({4, 16})[i], ({8, 32})[i]
      if h[i] > 0 then h[i] -= 1 K = K | up
      elseif not (i == loser and meter > 60) and not t.jump then
        for o in all(O) do
          local d = o.x - t.x - 40
          if d > -20 and o.x + o.w > t.x and d < speed / 1000 * 8 then
            if o.y == 75 then K = K | down elseif o.y ~= 50 then K = K | up h[i] = 12 end
            break
          end
        end
      end
    end
  end
  f0()
end
'''
def play(src, name, n, keys):
    os.makedirs('out/two', exist_ok=True); open(f'out/two/{name}.lua', 'w').write(src)
    r = subprocess.run([T, 'run', f'out/two/{name}.lua', '--frames', str(n), '--out', f'out/two/{name}', '--shots', SH] + (['--keys', keys] if keys else []), capture_output=True, text=True)
    rep = json.loads(r.stdout); assert not rep['runtime_errors'] and not rep['load_error'], rep['runtime_errors'] or rep['load_error']
    return [l.rstrip('\n').split('#', 1)[1].split('|') for l in open(f'out/two/{name}/engine.log') if '#' in l and l.count('|') == 13]
game = open('out/offline-dino.lua').read()
NAMES = {4: 'up', 8: 'down', 16: 'a', 32: 'b'}
SH = '30'
for loser in (1, 2):
    bot = play(game + BOT % loser + LOG, f'bot{loser}', 6000, None)
    keys = '; '.join(f"{r[0]} " + '+'.join(v for b, v in NAMES.items() if int(r[4]) & b) for r in bot if int(r[4]))
    first = next(int(r[0]) for r in bot if r[5] == '1' or r[8] == '1'); end = next(int(r[0]) for r in bot if r[1] == 'over')
    SH = f'30,60,{first + 6},{end + 85}'
    rows = play(game + LOG, f'keys{loser}', 6000, keys); SH = '30'
    i = loser - 1; dead = lambda r: (r[5] == '1', r[8] == '1')
    assert rows[21][2] == '2' and rows[41][2] == '1' and rows[51][2] == '2', 'the choice'
    f = next(k for k, r in enumerate(rows) if any(dead(r))); e = next(k for k, r in enumerate(rows) if r[1] == 'over')
    assert dead(rows[f])[i] and not dead(rows[f])[1 - i] and rows[f][1] == 'play', 'the first crash'
    assert e > f + 60 and all(dead(rows[e])), 'the last crash'
    assert all(r[7 + 3 * i] == '5' for r in rows[f:e]), 'the crashed one keeps its picture'
    again = next(k for k in range(e, len(rows)) if rows[k][1] == 'play')
    assert not any(dead(rows[again])) and rows[again][2] == '2' and 85 < again - e < 95, 'the next run'
    assert int(rows[e][11]) > 0
    apart = sum(r[6] != r[9] for r in rows[90:f])
    assert apart > 50, 'the players jump apart'
    print(f'player {loser} falls first at {rows[f][3]} points (frame {f}), the other one runs to {rows[e][3]} (frame {e}), both start again in frame {again}; {apart} frames at different heights')
r = play(game + LOG, 'own', 330, '20 down; 60 a; 200-215 up; 260-275 a; 300-310 down; 320-325 b')
y = lambda c, a, b: {x[c] for x in r[a:b]}
assert y(6, 201, 216) != {'93'} and y(9, 201, 240) == {'93'} and y(9, 261, 276) != {'93'} and y(6, 261, 299) == {'93'}, 'own buttons'
assert r[305][7] in '67' and r[305][10] not in '67' and r[323][10] in '67' and r[323][7] not in '67', 'own ducks'
print('own buttons ok')
