#!/usr/bin/env python3
"""Treemaps of the flash and memory maps: docs/img/memory-flash.svg and docs/img/memory-ram.svg.
--check builds both in memory, checks that the parts of every map add up to its whole, and fails when a committed SVG differs."""
import argparse
import csv
import json
import math
import sys
from pathlib import Path

import board_memory as M

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "docs" / "img"
KIB, MIB = 1024, 1024 * 1024
INK, PAPER = "#1e1c1c", "#eeeeec"
TABLE_AT, BOOT_END = 0x8000, 0x9000   # The partition table address (CONFIG_PARTITION_TABLE_OFFSET) and the end of the table sector. The bootloader is below the table.
SYSTEM = ("nvs", "otadata", "phy_init", "settings")
FLASH_ORDER = ("factory", "rx", "saves", "carts", "user", "hib")
MAIN_BOARD = "esp32s3-ls027b7dh01"
SMALL_BOARDS = ("esp32c3-st7567", "esp32-ssd1306")


class Node:
    def __init__(self, name, size, children=()):
        self.name, self.children = name, [c for c in children if c.size]
        self.size = size if size is not None else sum(c.size for c in self.children)
        if self.children and sum(c.size for c in self.children) != self.size:
            raise SystemExit(f"memory_map: the parts of {name} add up to {sum(c.size for c in self.children)} B, not {self.size} B")


def size_text(n):
    if n >= MIB:
        v = n / MIB
        return f"{v:.2f}".rstrip("0").rstrip(".") + " MB"
    return f"{round(n / KIB)} KB"


def flash_map(mb):
    rows = [r for r in csv.reader(l for l in (ROOT / f"firmware/t9/partitions-{mb}mb.csv").read_text().splitlines() if l.strip() and not l.startswith("#"))]
    parts, system, at, gap = {}, [Node("bootloader", TABLE_AT), Node("partition table", BOOT_END - TABLE_AT)], BOOT_END, 0
    for name, _type, _sub, off, size in ([c.strip() for c in r] for r in rows):
        off, size = int(off, 0), int(size, 0)
        if off < at:
            raise SystemExit(f"memory_map: partitions-{mb}mb.csv: {name} starts at {off:#x}, inside the previous partition (it ends at {at:#x})")
        gap += off - at
        at = off + size
        if name in SYSTEM:
            system.append(Node(name, size))
        elif name in FLASH_ORDER:
            parts[name] = Node(name, size)
        else:
            raise SystemExit(f"memory_map: partitions-{mb}mb.csv: {name} has no place in FLASH_ORDER")
    if at != mb * MIB:
        raise SystemExit(f"memory_map: partitions-{mb}mb.csv ends at {at:#x}, the flash is {mb * MIB:#x}")
    return Node(f"{mb} MB flash", mb * MIB, [parts[n] for n in FLASH_ORDER if n in parts] + [Node("system", None, system), Node("gap", gap)])


def load(rel):
    return json.loads((ROOT / rel).read_text())


def display(board):
    panels = load("boards/panels.json")
    p = panels[board["hardware"]["panels"][0]["panel"]]
    return p["w"], p["h"]


def internal_sram(board, chip, inner):
    w, h = display(board)
    screen = M.screen_need(w, h)
    total = chip["ram_kb"] * KIB
    return Node("SRAM", total, [Node("screen", screen)] + inner + [Node("system and free", total - screen - sum(n.size for n in inner))])


def psram_board(board_id):
    board = load(f"boards/{board_id}.json")
    chip = load(f"boards/chips/{board['chip']}.json")
    lim, w = board["limits"], display(board)[0]
    body = lim["body_kb"] * KIB
    scratch = Node("unpacking room", body)
    psram = board["hardware"]["psram"]["mb"] * MIB
    area, most = M.psram_heap_max(board, chip, w)
    heap = lim["heap_kb"] * KIB
    hib = M.HIB_SAVE_IMAGE
    after = chip["psram_after_kb"] * KIB
    saves = 2 * lim["save_kb"] * KIB + M.SETTINGS_BYTES
    image = chip["xip_psram_kb"] * KIB
    fixed = image + chip["psram_boot_kb"] * KIB + M.arena_need(lim, w) + area + after + saves
    system = chip["psram_boot_kb"] * KIB + M.ENGINE_KEEPS + M.HEAP_SLACK + after + saves
    parts = [Node("firmware code", image), Node("code pool", lim["pool_kb"] * KIB), Node("cart file", lim["file_max_kb"] * KIB), scratch, Node("game data", body),
             Node("save", lim["save_kb"] * KIB), Node("Lua heap", heap), Node("hibernation", hib), Node("engine and system", system), Node("free", most - heap + (psram - fixed))]
    sram = internal_sram(board, chip, [])
    sram.name = "ESP32-S3 SRAM"
    return [sram, Node("ESP32-S3 PSRAM", psram, parts)]


def small_board(board_id):
    board = load(f"boards/{board_id}.json")
    chip = load(f"boards/chips/{board['chip']}.json")
    lim = board["limits"]
    body = lim["body_kb"] * KIB
    inner = [Node("code pool", lim["pool_kb"] * KIB), Node("cart file", lim["file_max_kb"] * KIB), Node("unpacking room", body), Node("game data", body),
             Node("save", lim["save_kb"] * KIB), Node("Lua heap", lim["heap_kb"] * KIB), Node("engine and system", M.saves_need(lim) + M.CARTS_BYTES + M.after_block(lim, chip))]
    if sum(n.size for n in inner[:5]) != M.arena_need(lim, 0):
        raise SystemExit(f"memory_map: the windows of {board_id} do not add up to boards/tools/board_memory.py arena_need")
    sram = internal_sram(board, chip, inner)
    sram.name = {"esp32c3": "ESP32-C3 SRAM", "esp32": "ESP32 SRAM for data"}[chip["id"]]
    return sram


# The layout is a squarified treemap (Bruls, Huizing, van Wijk).

def worst(row, side):
    s = sum(row)
    return max(max(side * side * r / (s * s), s * s / (side * side * r)) for r in row)


def squarify(items, x, y, w, h):
    """items: [(area, node)], the areas add up to w*h. Returns [(node, x, y, w, h)]."""
    out, items = [], sorted(items, key=lambda t: (-t[0], t[1].name))
    while items:
        side = min(w, h)
        row = [items[0]]
        while len(row) < len(items) and worst([a for a, _ in row + [items[len(row)]]], side) <= worst([a for a, _ in row], side):
            row.append(items[len(row)])
        items = items[len(row):]
        s = sum(a for a, _ in row)
        if w >= h:
            rw = s / h if h else 0
            yy = y
            for a, n in row:
                rh = a / rw if rw else 0
                out.append((n, x, yy, rw, rh)); yy += rh
            x, w = x + rw, w - rw
        else:
            rh = s / w if w else 0
            xx = x
            for a, n in row:
                rw = a / rh if rh else 0
                out.append((n, xx, y, rw, rh)); xx += rw
            y, h = y + rh, h - rh
    return out


GROUPS = {   # Fills differ by at least 25 in CIE76 delta E and 10 in L*, so the groups stay distinct in black and white print.
    "firmware": ("#5b84c4", "Firmware: code and its images"),
    "engine": ("#e08a5a", "Engine and system"),
    "games": ("#9ccf7a", "Games: carts, code and data of the running game"),
    "saves": ("#f5e27a", "Saves and settings"),
    "free": ("#ffffff", "Free"),
}
TAGS = {"flash": "written at flash time (esptool)", "game": "written by the game", "firmware": "written by the firmware", "start": "copied to PSRAM at start", "unused": "unused", None: ""}
WHAT = {   # name: (color group, who writes it, purpose). Terms as in the ESP-IDF Programming Guide, Partition Tables and Bootloader
    "factory": ("firmware", "flash", "factory app: the firmware that runs games"),
    "rx": ("firmware", "flash", "OTA app slot: the Wi-Fi receiver firmware"),
    "saves": ("saves", "game", "game saves"),
    "carts": ("games", "flash", "launcher, instruments, emulators, on 4 MB every game"),
    "user": ("games", "firmware", "games and files uploaded over Wi-Fi"),
    "hib": ("saves", "firmware", "RAM snapshot for resume after power off"),
    "bootloader": ("firmware", "flash", "2nd stage bootloader"),
    "partition table": ("firmware", "flash", "list of partitions with an MD5 checksum"),
    "nvs": ("engine", "firmware", "NVS: Wi-Fi data of the receiver"),
    "otadata": ("engine", "firmware", "OTA data: which app starts next"),
    "phy_init": ("engine", "unused", "PHY init data"),                                       # Unused: CONFIG_ESP_PHY_INIT_DATA_IN_PARTITION is not set.
    "settings": ("saves", "firmware", "volume, invert, difficulty"),
    "gap": ("free", None, "unused (partition alignment)"),
    "screen": ("games", "game", "frame buffers of the display"),
    "system and free": ("engine", "game", "system memory and free heap"),
    "firmware code": ("firmware", "start", "code and constants of the firmware"),
    "code pool": ("games", "game", "code of the running game"),
    "cart file": ("games", "game", "cart of the running game"),
    "game data": ("games", "game", "data files, read with data(name)"),
    "unpacking room": ("games", "game", "room to unpack a data file"),
    "save": ("saves", "game", "save of the running game"),
    "Lua heap": ("games", "game", "memory of Lua and WASM games, their music and the buffers of gridview(), planet() and particles"),
    "hibernation": ("saves", "game", "the save written before power off"),
    "engine and system": ("engine", "game", "engine stack and system buffers"),
    "free": ("free", None, "not allocated"),
}


def lab(hexcol):
    rgb = [int(hexcol[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    lin = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in rgb]
    xyz = [sum(m * c for m, c in zip(row, lin)) for row in ((0.4124, 0.3576, 0.1805), (0.2126, 0.7152, 0.0722), (0.0193, 0.1192, 0.9505))]
    f = [t ** (1 / 3) if t > 216 / 24389 else (24389 / 27 * t + 16) / 116 for t in (xyz[0] / 0.95047, xyz[1], xyz[2] / 1.08883)]
    return 116 * f[1] - 16, 500 * (f[0] - f[1]), 200 * (f[1] - f[2])


def check_colors():
    cols = [(k, lab(v[0])) for k, v in GROUPS.items()]
    for i, (a, la) in enumerate(cols):
        for b, lb in cols[i + 1:]:
            de = math.dist(la, lb)
            if de < 25 or abs(la[0] - lb[0]) < 10:
                raise SystemExit(f"memory_map: the colors of {a} and {b} are too close (delta E {de:.0f}, L* {la[0]:.0f} and {lb[0]:.0f})")


KINDS = {   # ESP32 and ESP32-C3 have no PSRAM (ESP32 Series Datasheet v5.3, ESP32-C3 Series Datasheet).
            # Memory data is from ESP32 TRM v5.9 section 3.3.2 and ESP32-S3 Series Datasheet v2.2 section 4.1.2.1.
    "volatile": ["SRAM and PSRAM are cleared at power off. PSRAM is bigger and slower.", "ESP32: 520 KB of SRAM, of which 328 KB can hold data. The ESP32-C3 and the ESP32 have no PSRAM.", "Everything here is written by the game, except the firmware code."],
    "flash": ["Flash keeps data without power. Games, saves and the firmware are here.", "ROM and eFuse are inside the chip, and Tiny9 does not write them."],
}
FLASH_RULE = [
    "factory and rx hold firmware and are about 2 MB on every table. On 8 MB saves, carts and hib are smaller, and user is 1 MB instead of 7.4 MB.",
    "The 4 MB table has no rx, user or hib, so a 4 MB board has no Wi-Fi upload and no resume after power off, and its games are in carts.",
]


LINE_H, HEAD_H, CHAR_W = 13, 15, 6.6


def f1(v):
    return f"{v:.1f}".rstrip("0").rstrip(".")


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def text(x, y, s, anchor="start", weight=None):
    w = f' font-weight="{weight}"' if weight else ""
    return f'<text x="{f1(x)}" y="{f1(y)}" text-anchor="{anchor}"{w}>{esc(s)}</text>'


def fill(name):
    return GROUPS[WHAT[name][0]][0]


class Canvas:
    def __init__(self, numbers):
        self.els, self.numbers, self.low = [], numbers, 0

    def rect(self, x, y, w, h, color, dash=False):
        d = ' stroke-dasharray="3 2"' if dash else ""
        self.els.append(f'<rect x="{f1(x)}" y="{f1(y)}" width="{f1(w)}" height="{f1(h)}" fill="{color}" stroke="{INK}" stroke-width="1"{d}/>')

    def leaf(self, n, x, y, w, h, calls, below=False):
        self.rect(x, y, w, h, fill(n.name), dash=WHAT[n.name][0] == "free")
        num, sz = str(self.numbers[n.name]), size_text(n.size)
        if max(len(num), len(sz)) * CHAR_W + 8 <= w and h >= 2 * LINE_H + 6:
            self.els.append(text(x + w / 2, y + h / 2 - 2, num, "middle", "bold"))
            self.els.append(text(x + w / 2, y + h / 2 + LINE_H - 2, sz, "middle"))
        elif (len(num) + len(sz) + 1) * CHAR_W + 8 <= w and h >= LINE_H + 4:
            self.els.append(text(x + w / 2, y + h / 2 + 4, f"{num} {sz}", "middle"))
        elif (len(num) + len(sz) + 1) * CHAR_W + 8 <= h and w >= 8:
            cx, cy = x + w / 2 + 4, y + h / 2
            self.els.append(f'<text x="{f1(cx)}" y="{f1(cy)}" text-anchor="middle" transform="rotate(-90 {f1(cx)} {f1(cy)})">{esc(num + " " + sz)}</text>')
        elif below:
            self.els.append(f'<path d="M{f1(x + w / 2)} {f1(y + h)} V{f1(y + h + 8)}" stroke="{INK}" stroke-width="1"/>')
            self.els.append(text(x + w / 2, y + h + 20, f"{num} {sz}", "middle"))
            self.low = max(self.low, y + h + 24)
        else:
            calls.append((f"{num} {sz}", x + w / 2, y + h / 2))

    def area(self, n, x, y, w, h, calls):
        if not n.children:
            return self.leaf(n, x, y, w, h, calls)
        self.rect(x, y, w, h, "none")
        label = f"{n.name}  {size_text(n.size)}"
        if len(label) * CHAR_W + 8 <= w and h > HEAD_H + 12:
            self.els.append(text(x + 4, y + 11, label, weight="bold"))
            y, h, x, w = y + HEAD_H, h - HEAD_H - 2, x + 2, w - 4
        else:
            calls.append((f"{n.name} {size_text(n.size)}", x + w / 2, y + 3))
        scale = w * h / n.size
        for c, cx, cy, cw, ch in squarify([(c.size * scale, c) for c in n.children], x, y, w, h):
            self.area(c, cx, cy, cw, ch, calls)

    def treemap(self, node, x, y, side):
        calls = []
        self.els.append(text(x, y - 5, title_of(node), weight="bold"))
        self.rect(x, y, side, side, "none")
        scale = side * side / node.size
        for c, cx, cy, cw, ch in squarify([(c.size * scale, c) for c in node.children], x, y, side, side):
            self.area(c, cx, cy, cw, ch, calls)
        return calls

    def columns(self, node, x, y, side):
        calls = []
        self.els.append(text(x, y - 5, title_of(node), weight="bold"))
        *main, system, gap = node.children
        for c in main:
            w = side * c.size / node.size
            self.leaf(c, x, y, w, side, calls, below=True)
            x += w
        w = side * (system.size + gap.size) / node.size
        hs = side * system.size / (system.size + gap.size)
        self.area(system, x, y, w, hs, calls)
        self.leaf(gap, x, y + hs, w, side - hs, calls)
        return calls

    def callouts(self, calls, x, top, bottom):
        if not calls:
            return 0
        calls = sorted(calls, key=lambda c: (c[2], c[1]))
        step = LINE_H + 2
        ys, prev = [], top - step
        for c in calls:
            prev = max(c[2] + 4, prev + step)
            ys.append(prev)
        over = min(ys[-1] - bottom, ys[0] - top)
        if over > 0:
            ys = [v - over for v in ys]
        self.low = max(self.low, ys[-1])
        for (t, ax, ay), ty in zip(calls, ys):
            self.els.append(f'<path d="M{f1(ax)} {f1(ay)} L{f1(x - 6)} {f1(ty - 4)} H{f1(x - 2)}" fill="none" stroke="{INK}" stroke-width="1"/>')
            self.els.append(f'<circle cx="{f1(ax)}" cy="{f1(ay)}" r="1.8" fill="{INK}"/>')
            self.els.append(text(x, ty, t))
        return max(len(t) for t, _, _ in calls) * CHAR_W + 8

    def svg(self, w, h, title):
        return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{f1(w)}" height="{f1(h)}" viewBox="0 0 {f1(w)} {f1(h)}" font-family="DejaVu Sans Mono, Menlo, Consolas, monospace" '
                f'font-size="11" fill="{INK}"><title>{esc(title)}</title><rect width="100%" height="100%" fill="{PAPER}"/>' + "".join(self.els) + "</svg>\n")


def title_of(node):
    return node.name if node.name.endswith(" flash") else f"{node.name}  {size_text(node.size)}"


def leaf_names(node):
    return [n for c in node.children for n in (leaf_names(c) if c.children else [c.name])]


def picture(maps, heading, kinds, unit_side, flash=False, notes=(), quiet=()):
    order = []
    for m in maps:
        for n in leaf_names(m):
            if n not in order:
                order.append(n)
    c = Canvas({n: i + 1 for i, n in enumerate(order)})
    c.els.append(text(12, 20, heading, weight="bold"))
    y = 40
    for k in kinds:
        c.els.append(text(12, y, k))
        y += LINE_H + 3
    top = y + 22
    x, big, height = 12, max(m.size for m in maps), 0
    for m in maps:
        side = unit_side * math.sqrt(m.size / big)
        calls = (c.columns if flash else c.treemap)(m, x, top, side)
        x += max(side + 14 + c.callouts(calls, x + side + 14, top + 6, top + side), len(title_of(m)) * CHAR_W) + 26
        height = max(height, side, c.low - top)
    def row(n):
        tag = "" if WHAT[n][1] in quiet else TAGS[WHAT[n][1]]
        return f"{n}: {WHAT[n][2]}" + (f", {tag}" if tag else "")
    lines = []
    for g, (color, head) in GROUPS.items():
        names = [n for n in order if WHAT[n][0] == g]
        if names:
            lines += [("head", g)] + [("item", n) for n in names]
    width = max(x - 14, 10 + max(len(k) for k in list(kinds) + list(notes)) * CHAR_W, 24 + 2 * (44 + max(len(row(n)) for n in order) * CHAR_W))
    y = top + height + 26
    for k in notes:
        c.els.append(text(12, y, k))
        y += LINE_H + 3
    y += 10 if notes else 0
    best = (len(lines) + 1) // 2
    heads = [i for i, (kind, _) in enumerate(lines) if kind == "head" and abs(i - best) <= 2]
    split = min(heads, key=lambda i: abs(i - best)) if heads else best
    if lines[split - 1][0] == "head":
        split -= 1
    second = lines[split:]
    if second and second[0][0] == "item":
        second = [("head", WHAT[second[0][1]][0])] + second
    columns = [lines[:split], second]
    col_w, step = (width - 24) / 2, LINE_H + 5
    for ci, col in enumerate(columns):
        cy = y
        for kind, v in col:
            cx = 12 + ci * col_w
            if kind == "head":
                c.rect(cx, cy - 10, 22, 13, GROUPS[v][0], dash=v == "free")
                c.els.append(text(cx + 30, cy, GROUPS[v][1], weight="bold"))
            else:
                c.els.append(text(cx + 38, cy, str(c.numbers[v]), "end", "bold"))
                c.els.append(text(cx + 46, cy, row(v)))
            cy += step
    half = max(len(col) for col in columns)
    return c.svg(width, y + half * step + 4, heading)


def build():
    check_colors()
    flash = [flash_map(mb) for mb in (16, 8, 4)]
    ram = psram_board(MAIN_BOARD) + [small_board(b) for b in SMALL_BOARDS]
    return {"memory-flash.svg": picture(flash, "Non-volatile memory", KINDS["flash"], 420, flash=True, notes=FLASH_RULE),
            "memory-ram.svg": picture(ram, "Volatile memory", KINDS["volatile"], 440, quiet=("game",))}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="fail when a committed picture differs from the one the sources give")
    args = ap.parse_args()
    out = build()
    bad = []
    for name, svg in out.items():
        path = OUT / name
        if args.check:
            if not path.exists() or path.read_text() != svg:
                bad.append(name)
        else:
            path.write_text(svg)
            print(f"memory_map: {path.relative_to(ROOT)}")
    if bad:
        sys.exit(f"memory_map: stale {', '.join(bad)} in docs/img: run python3 boards/tools/memory_map.py")


if __name__ == "__main__":
    main()
