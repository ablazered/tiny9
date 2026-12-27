#!/usr/bin/env python3
"""Checks that launcher texts have translations in every language, with no unused rows and matching %d marks and prefix spaces."""
import glob, re, sys

LIT = r'"((?:[^"\\]|\\.)*)"'
ROW = re.compile(r'\{ ' + LIT + r', ' + LIT + r' \}')
CODES = ["uk", "zh", "es", "pt", "de", "fr", "ja"]
NO_SPACE_RULE = {"zh", "ja"}

def rows(path):
    return ROW.findall(open(path, encoding="utf-8").read())

english = rows("core/lang_shell.inc")
table = dict(english)
used = set()
for path in sorted(glob.glob("launcher/parts/*.lua")):
    src = open(path, encoding="utf-8").read()
    used.update(re.findall(r'\btr\(' + LIT + r'\)', src))
    block = re.search(r'INSTALL_RESULT = \{(.*?)\n\}', src, re.S)
    if block:
        used.update(re.findall(r'=\s*' + LIT, block.group(1)))
for path in sorted(glob.glob("core/shell_c*.inc")):
    src = open(path, encoding="utf-8").read()
    used.update(re.findall(r'\btc_sys_tr\(' + LIT + r'\)', src))
    used.update(re.findall(r'\{ -?\d+, ' + LIT + r' \}', src))
bad = [f"no English row for: {t}" for t in sorted(used - set(table))] + [f"unused row: {t}" for t in sorted(set(table) - used)]
for code in CODES:
    got = dict(rows(f"core/lang_shell_{code}.inc"))
    bad += [f"{code}: no row for: {t}" for t in table if t not in got] + [f"{code}: row without a key in lang_shell.inc: {t}" for t in got if t not in table]
    for key, tr in got.items():
        if key not in table:
            continue
        if key.count("%d") != tr.count("%d"):
            bad.append(f"{code}: the number of %d differs: {key}")
        if code not in NO_SPACE_RULE and (key.startswith(" ") != tr.startswith(" ") or key.endswith(" ") != tr.endswith(" ")):
            bad.append(f"{code}: the spaces at the ends differ: {key!r} -> {tr!r}")
for b in bad:
    print(b)
sys.exit(1 if bad else 0)
