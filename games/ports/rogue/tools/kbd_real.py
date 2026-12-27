#!/usr/bin/env python3
"""Tests the one-key question of the help command in the tiny9 tool by typing on the system keyboard.
usage: kbd_real.py MAIN_LUA TINY9 WORK_DIR"""
import json, os, subprocess, sys
main, tiny9, work = sys.argv[1:4]
HOOK = '''
do local ac = ask_char
ask_char = function(prompt) local r = ac(prompt) printh("ASKCHAR " .. prompt .. " " .. tostring(r)) return r end end
'''
os.makedirs(work, exist_ok=True)
lua = os.path.join(work, "main_hook.lua")
with open(main, encoding="utf-8") as src, open(lua, "w", encoding="utf-8") as dst:
    dst.write(src.read() + HOOK)
MENU = "20-23 b; 60-63 right; 100-103 up; 140-143 a"
fail = False
for records, want in (("141 text:*; 141 done", "ASKCHAR Help for key 42"), ("141 cancel", "ASKCHAR Help for key 27")):
    out = os.path.join(work, "run")
    r = subprocess.run([tiny9, "run", lua, "--frames", "600", "--keys", MENU + "; " + records, "--out", out], capture_output=True)
    rep = json.loads(r.stdout.decode("utf-8", "replace"))
    log = open(os.path.join(out, "engine.log"), encoding="utf-8", errors="replace").read()
    ok = rep["keyboard"] == {"answers": 1, "auto_answers": 0, "stuck_frame": None} and want in log
    print("%s keyboard records %r -> %r: %s" % ("ok  " if ok else "FAIL", records, want, rep["keyboard"]))
    fail = fail or not ok
sys.exit(1 if fail else 0)
