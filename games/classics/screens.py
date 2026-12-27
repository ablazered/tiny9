"""Runs the scenarios of a game on the four boards. A scenario is a list of tiny9 console commands and a list of expressions that must peek as true.
Screenshots are saved as GAME/out/scr/<scenario>_<board>.png, plus one sheet GAME/out/scr/sheet.png (a row per scenario, a column per board).
Usage from the test.py of a game: screens.run(__file__, [(name, commands, [assert expr, ...]), ...]). The exit code is 1 when an assert fails.
refused=(board, cart, keys): the launcher of this board refuses the game. The board column shows the launcher screen after keys (first row)."""
import os, subprocess, sys
from PIL import Image, ImageDraw

TINY9 = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../cli/dist/tiny9-linux-x86_64")
BOARDS = ["esp32s3-ls027b7dh01-400x240", "esp32s3-st7305-400x300", "esp32s3-st7305-384x168", "esp32c3-st7567-128x64"]


def run(test_file, scenarios, boards=BOARDS, refused=None):
    game = os.path.dirname(os.path.abspath(test_file))
    out = os.path.join(game, "out", "scr")
    os.makedirs(out, exist_ok=True)
    failed, shots = [], {}
    if refused:
        board, cart, keys = refused
        tmp = os.path.join(game, "out", "refused")
        subprocess.run([TINY9, "run", "--shell", "c", cart, "--board", board, "--keys", keys, "--frames", "80", "--shots", "79", "--out", tmp], cwd=game, capture_output=True)
        png = os.path.join(out, f"refused_{board}.png")
        os.replace(os.path.join(tmp, "f79.png"), png)
        shots[(scenarios[0][0], board)] = png
    for board in boards:
        if refused and board == refused[0]:
            continue
        for name, cmds, asserts in scenarios:
            png = os.path.join(out, f"{name}_{board}.png")
            script = f"board {board}; load main.lua; {cmds}; shot {png}; " + "; ".join(f"peek {a}" for a in asserts) + "; log"
            res = subprocess.run([TINY9, "-c", script], cwd=game, capture_output=True, text=True)
            lines = res.stdout.splitlines()
            vals = [lines[i + 1].strip() if i + 1 < len(lines) else "" for i, l in enumerate(lines) if l.startswith("> peek ")][-len(asserts):]
            errs = [l for l in lines if "error" in l.lower() and l.startswith("[tiny9]")]
            for a, v in zip(asserts, vals):
                if v != "true":
                    failed.append(f"{board} {name}: {a} -> {v}")
            if len(vals) < len(asserts) or res.returncode:
                failed.append(f"{board} {name}: tiny9 rc {res.returncode}, {len(vals)} of {len(asserts)} peeks\n{res.stdout[-600:]}{res.stderr[-300:]}")
            failed += [f"{board} {name}: {e}" for e in errs]
            shots[(name, board)] = png
    sheet(os.path.join(out, "sheet.png"), scenarios, boards, shots)
    for f in failed:
        print("FAIL", f)
    print(f"{os.path.basename(game)}: {len(scenarios)} scenarios x {len(boards)} boards, {len(failed)} failures; sheet {os.path.join(out, 'sheet.png')}")
    sys.exit(1 if failed else 0)


def sheet(path, scenarios, boards, shots):
    ims = {}
    for k, p in shots.items():
        im = Image.open(p).convert("L")
        if im.width < 400:
            im = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
        ims[k] = im
    blank = Image.new("L", (256, 128), 160)
    for n, _, _ in scenarios:
        for b in boards:
            ims.setdefault((n, b), blank)
    colw = [max(ims[(n, b)].width for n, _, _ in scenarios) for b in boards]
    rowh = [max(ims[(n, b)].height for b in boards) for n, _, _ in scenarios]
    pad, head = 12, 24
    S = Image.new("L", (sum(colw) + pad * (len(boards) + 1), sum(rowh) + (pad + head) * len(scenarios) + pad), 160)
    d = ImageDraw.Draw(S)
    y = pad
    for r, (n, _, _) in enumerate(scenarios):
        x = pad
        for c, b in enumerate(boards):
            d.text((x, y + 6), f"{n}  {b}" + ("  (launcher refuses the cart)" if "refused_" in shots.get((n, b), "") else ""), fill=0)
            S.paste(ims[(n, b)], (x, y + head))
            x += colw[c] + pad
        y += rowh[r] + head + pad
    S.save(path)
