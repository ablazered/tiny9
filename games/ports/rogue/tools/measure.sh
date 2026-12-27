#!/bin/sh
# measures what the main operations cost (Lua VM instructions, pixels, chip-model microseconds per frame): runs tests/t_measure.lua and the bot descent
# of tests/t_deep.lua with the runner's per-frame trace, prints the cost table.
set -eu
D="$(cd "$(dirname "$0")/.." && pwd)"; export D
cd "$D/../../../engine"
for t in t_measure t_deep; do
    cat $D/tests/lib*.lua $D/tests/$t.lua > build/rogue/$t.lua
    F=$(sed -n 's/^-- frames: //p' $D/tests/$t.lua | head -1)
    ROGUE_OPS=1 ./build/rogue/rogue_test build/lua/rogue.lua build/rogue logic build/rogue/$t.lua ${F:-20000} > build/rogue/$t.ops
done
python3 - <<'P'
import re
ops = {}
for l in open('build/rogue/t_measure.ops'):
    if l.startswith('OPS'):
        _, f, n, px, us = l.split(); ops[int(f)] = (int(n), int(px), int(us))
marks = re.search(r'MARKS (.*)', open('build/rogue/t_measure.ops').read()).group(1).split(';')
print('%-28s %12s %10s %10s' % ('operation (one frame)', 'Lua instr', 'pixels', 'chip ms'))
for m in marks:
    name, f = m.rsplit('=', 1)
    n, px, us = ops.get(int(f) + 1, ops.get(int(f), (0, 0, 0)))      # ops of tiny operations (one cell, inv_name) are below the 35 instructions every frame costs
    print('%-28s %12d %10d %10.1f' % (name, n, px, us / 1000))
fr = [v for v in (tuple(map(int, l.split()[1:])) for l in open('build/rogue/t_deep.ops') if l.startswith('OPS'))]
us = sorted(v[3] for v in fr); n = sorted(v[1] for v in fr)
print('Lua heap: %s' % re.search(r'HEAP (\d+)', open('build/rogue/t_measure.ops').read()).group(1) + ' KB after the measurements (limit 4096 KB on the S3 profile)')
print('bot, 26 levels (%d frames): median %d Lua instr, 99%% %d, max %d; chip model median %.1f ms, 99%% %.1f ms, max %.1f ms' %
      (len(fr), n[len(n)//2], n[int(len(n)*.99)], n[-1], us[len(us)//2]/1000, us[int(len(us)*.99)]/1000, us[-1]/1000))
P
