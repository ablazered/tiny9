"""Combine a game's screenshots for the four boards (GAME/out/scr/<board>/<name>.png) into GAME/out/scr/sheet.png.
Usage: python3 games/ports/sheet.py GAME_DIR CART name [name ...]"""
import os, subprocess, sys
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.abspath(__file__))
TINY9 = os.path.join(ROOT, "../../cli/dist/tiny9-linux-x86_64")
BOARDS = ["esp32s3-ls027b7dh01-400x240", "esp32s3-st7305-400x300", "esp32s3-st7305-384x168", "esp32c3-st7567-128x64"]


def refused(game, cart, board):
    tmp = os.path.join(game, "out", "scr", board)
    os.makedirs(tmp, exist_ok=True)
    keys = "5 down; 15 a; 30 a; 40 down; 45 down; 50 down; 55 down; 60 down"
    subprocess.run([TINY9, "run", "--shell", "c", cart, "--board", board, "--keys", keys, "--frames", "80", "--shots", "79", "--out", tmp], capture_output=True)
    return os.path.join(tmp, "f79.png")


def main():
    game, cart, names = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), sys.argv[3:]
    out = os.path.join(game, "out", "scr")
    ims, notes = {}, {}
    for b in BOARDS:
        for n in names:
            p = os.path.join(out, b, n + ".png")
            if os.path.exists(p):
                ims[(n, b)] = Image.open(p).convert("L")
        if not any((n, b) in ims for n in names):
            ims[(names[0], b)] = Image.open(refused(game, cart, b)).convert("L")
            notes[b] = "  (the launcher refuses the cart)"
    for k, im in ims.items():
        if im.width < 400:
            ims[k] = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
    blank = Image.new("L", (256, 128), 160)
    colw = [max((ims[(n, b)].width for n in names if (n, b) in ims), default=256) for b in BOARDS]
    rowh = [max((ims[(n, b)].height for b in BOARDS if (n, b) in ims), default=128) for n in names]
    pad, head = 12, 24
    S = Image.new("L", (sum(colw) + pad * (len(BOARDS) + 1), sum(rowh) + (pad + head) * len(names) + pad), 160)
    d = ImageDraw.Draw(S)
    y = pad
    for r, n in enumerate(names):
        x = pad
        for c, b in enumerate(BOARDS):
            d.text((x, y + 6), f"{n}  {b}" + (notes.get(b, "") if r == 0 else ""), fill=0)
            S.paste(ims.get((n, b), blank), (x, y + head))
            x += colw[c] + pad
        y += rowh[r] + head + pad
    S.save(os.path.join(out, "sheet.png"))
    print("sheet:", os.path.join(out, "sheet.png"), f"{len(names)} screens x {len(BOARDS)} boards")


main()
