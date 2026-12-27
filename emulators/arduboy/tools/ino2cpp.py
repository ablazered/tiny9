#!/usr/bin/env python3
"""Preprocess an Arduino sketch like the Arduino IDE does before compilation.

Usage: ino2cpp.py DIR OUT.cpp [MAIN.ino [only]]

The main .ino file comes first, then the other .ino files in name order. The output starts with `#include <Arduino.h>`.
A prototype for every top-level function is placed before the first function."""
import re, sys, pathlib

d = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2])
inos = sorted(d.glob("*.ino"))
main = d / sys.argv[3] if len(sys.argv) > 3 else next((p for p in inos if p.stem == d.name), inos[0])
order = [main] + ([] if sys.argv[4:] == ["only"] else [p for p in inos if p != main])
text = "\n".join(f'#line 1 "{p.name}"\n' + p.read_text(errors="replace") for p in order)

KW = {"if", "while", "for", "switch", "else", "return", "struct", "class", "enum", "typedef", "namespace", "union", "do", "case", "template", "using"}
DEF = re.compile(r"^(?!\s)([A-Za-z_][\w \t\*&:<>,]*?[ \t\*&]+)(\**\w+)[ \t]*\(([^;{}()]*(?:\([^()]*\)[^;{}()]*)*)\)[ \t]*(?:const)?[ \t]*\n?[ \t]*\{", re.M)
protos, first = [], None
depth_text = text
for m in DEF.finditer(text):
    head = m.group(1).split()
    if not head or head[0] in KW or m.group(2) in KW:
        continue
    pre = text[:m.start()]
    if pre.count("{") != pre.count("}"):
        continue
    if first is None:
        first = m.start()
    if m.group(2) in ("setup", "loop") and False:
        continue
    protos.append(f"{m.group(1).strip()} {m.group(2)}({m.group(3).strip()});")
body = text if first is None else text[:first] + "\n".join(protos) + "\n#line 1\n" + text[first:]
out.write_text("#include <Arduino.h>\n" + body)
