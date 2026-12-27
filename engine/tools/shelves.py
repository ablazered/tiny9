#!/usr/bin/env python3
"""Copy the carts of LIST into OUT_DIR/<shelf>/<KEY>.t9, for a memory card and the Wi-Fi page of a board.

Usage: shelves.py LIST OUT_DIR (LIST has one KEY=FILE per line)

A program with its own data carts gets its own folder in the shelf.
The launcher, the shared instruments and the BROWSER_ONLY programs (with their data carts) are left out.
OUT_DIR is deleted and created again."""
import pathlib
import re
import shutil
import sys

import pack

SYSTEM = ("launcher", "instruments")
BROWSER_ONLY = (b"megadrive",)
DATA = 3
listed, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
files = dict(l.split("=", 1) for l in listed.read_text().splitlines() if l)
head = {k: pack.parse(pathlib.Path(f).read_bytes()) for k, f in files.items() if k not in SYSTEM}
head = {k: h for k, h in head.items() if h["strings"][1 if h["type"] == DATA else 2] not in BROWSER_ONLY}
shelf = {k: h["shelves"][0].decode() if h["shelves"] else "" for k, h in head.items()}
program = {h["strings"][2]: k for k, h in head.items() if h["type"] != DATA}
owner = {k: program.get(h["strings"][1]) for k, h in head.items() if h["type"] == DATA and not shelf[k]}
folder = lambda text: re.sub(r'[\\/:*?"<>|]', "-", text).strip(" .")              # A folder name that is valid on FAT.

shutil.rmtree(out, ignore_errors=True)
for k in head:
    p = owner.get(k) or k
    to = out / folder(shelf[p] or "Other")
    if p in owner.values():
        to /= folder(head[p]["strings"][0].decode())
    to.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(files[k], to / f"{k}.t9")
print(f"{out}: {len(head)} carts in {len(list(out.iterdir()))} folders")
