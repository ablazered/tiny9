#!/usr/bin/env python3
"""Test the Pole Chudes name keyboard: key records type on the system keyboard of the real tiny9 tool.
usage: kbd_real.py MAIN_LUA TINY9 WORK_DIR"""
import json, os, subprocess, sys
main, tiny9, work = sys.argv[1:4]
HOOK = '''
do local u = _update60
_update60 = function() u() if frame() == 1500 then printh("SEAT " .. PL[1].name .. " " .. tostring(PL[1].human)) end end end
'''
os.makedirs(work, exist_ok=True)
lua = os.path.join(work, "main_hook.lua")
with open(main, encoding="utf-8") as src, open(lua, "w", encoding="utf-8") as dst:
    dst.write(src.read() + HOOK)
fail = False
for typed, want in (("Заяц-Ёж 1", "SEAT ЗАЯЦЕЖ true"), ("Anna", "SEAT ИГРОК true")):
    out = os.path.join(work, "run")
    r = subprocess.run([tiny9, "run", lua, "--frames", "1600", "--keys", "10-1500 a; 789 text:%s; 789 done" % typed, "--out", out], capture_output=True)
    rep = json.loads(r.stdout.decode("utf-8", "replace"))
    log = open(os.path.join(out, "engine.log"), encoding="utf-8", errors="replace").read()
    ok = rep["keyboard"] == {"answers": 1, "auto_answers": 0, "stuck_frame": None} and want in log
    print("%s name typed on the real keyboard %r -> %r: %s, %s" % ("ok  " if ok else "FAIL", typed, want, rep["keyboard"], [l for l in log.split("\n") if "SEAT" in l]))
    fail = fail or not ok
sys.exit(1 if fail else 0)
