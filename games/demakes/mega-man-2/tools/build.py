#!/usr/bin/env python3
"""Assembles the game from src/header.lua (the help texts at the top), parts/*.lua (each in its own do ... end block, sharing code by globals)
and src/body.lua (the game), then packs the cartridge with the blobs.
usage: tools/build.py [--out FILE] [--parts a,b,c] [--pack]
  --out FILE     write FILE instead of mega-man-2.lua (to build into another folder)
  --parts LIST   comma list of part names (file name without .lua, in the order given) instead of every parts/*.lua
  --pack         also write mega-man-2.t9 (tiny9 pack with blobs/)"""
import glob, os, re, subprocess, sys
D = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
args = sys.argv[1:]
def opt(name):
    return args[args.index(name) + 1] if name in args else None
out_file = opt("--out") or os.path.join(D, "mega-man-2.lua")
names = opt("--parts")
files = [os.path.join(D, "parts", n + ".lua") for n in names.split(",")] if names else sorted(glob.glob(os.path.join(D, "parts", "*.lua")))
out = [open(os.path.join(D, "src", "header.lua")).read()]
for p in files:
    out.append("-- ==== %s ====\ndo\n%s\nend\n" % (os.path.basename(p), open(p).read()))
out.append(open(os.path.join(D, "src", "body.lua")).read())
os.makedirs(os.path.dirname(out_file), exist_ok=True)
open(out_file, "w").write("\n".join(out))
# Comments are stripped from the packed copy because of the 1216 KB cartridge limit.
TOKEN = re.compile(r'--\[(=*)\[.*?\]\1\]|--[^\n]*|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|\[(=*)\[.*?\]\2\]', re.S)
def strip(src):
    head_end = src.index("\n\n", src.index("-- difficulty:")) if "-- difficulty:" in src else 0
    head, body = src[:head_end], src[head_end:]
    body = TOKEN.sub(lambda m: m.group(0) if not m.group(0).startswith("--") else "", body)
    lines = [l.rstrip() for l in body.split("\n")]
    return head + "\n" + "\n".join(l for l in lines if l.strip())
if "--pack" in args:
    min_dir = os.path.join(D, "build")
    os.makedirs(min_dir, exist_ok=True)
    min_file = os.path.join(min_dir, "mega-man-2.lua")
    open(min_file, "w").write(strip(open(out_file).read()))
    out_file = min_file
    pack = os.path.join(D, "..", "..", "..", "engine", "tools", "pack.py")
    subprocess.run(["python3", pack, "--type", "lua", "--min-pool", "230", "--blob-dir", os.path.join(D, "blobs"), "--shelf", "Featured",
                    out_file, os.path.join(D, "mega-man-2.t9")], check=True)
