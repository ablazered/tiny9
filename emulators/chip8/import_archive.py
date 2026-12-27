#!/usr/bin/env python3
"""Converts chip8Archive (CC0) ROMs into CHIP-8 type-3 cartridges for the Tiny9 console. Uses only the Python standard library.

  import_archive.py [--fetch] [--archive DIR] [--runner BIN] [--carts DIR] [--only KEY ...]

--fetch        fetches the archive at the pinned commit into ../../engine/build/chip8/archive (needs git and network access) and takes the
               ROMs from there. Without --fetch, the ROMs come from roms/*.ch8 or from a previous fetch. A missing ROM is
               skipped, with one warning at the end. Without network access there are no games, but the script does not fail.
--archive DIR  a checkout of github.com/JohnEarnest/chip8Archive: copies roms/*.ch8, programs.json and
               authors.json into ./roms/ (the Readme license text is kept in roms/LICENSE).
--runner BIN   build/chip8/runner (built by test.sh): runs every ROM headless and records in roms/keys.json which keypad keys
               the ROM tests. Without --runner, the existing roms/keys.json (or the default map) is used.
--carts DIR    output directory for the .t9 files (default ../../engine/build/chip8/carts).
Cart body = 20-byte header + ROM, see README.md."""
import argparse
import json
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent / "engine" / "tools"))
import fetch  # noqa: E402
ARCHIVE_URL = "https://github.com/JohnEarnest/chip8Archive"
ARCHIVE_COMMIT = "761e3ffc63f43e6a849e80714122feff2afca208"
ARCHIVE_DIR = HERE.parent.parent / "engine" / "build" / "chip8" / "archive"
PACK = HERE.parent.parent / "engine" / "tools" / "pack.py"
PLATFORMS = {"chip8": 0, "schip": 1, "xochip": 2}
QUIRKS = {"shiftQuirks": 1, "loadStoreQuirks": 2, "jumpQuirks": 4, "vBlankQuirks": 8, "clipQuirks": 16, "logicQuirks": 32}
BUTTONS = ["LEFT", "RIGHT", "UP", "DOWN", "A", "B"]
TEMPLATES = {
    "keypad-2468": [4, 6, 2, 8, 5, 0],
    "octo-wasd": [7, 9, 5, 8, 6, 4],
}
NO_KEY = 255
HEADER_VERSION = 1
PROBE_FRAMES = 900


def quirk_flags(options: dict) -> int:
    return sum(bit for name, bit in QUIRKS.items() if options.get(name))


def rom_tps(options: dict) -> int:
    return max(1, min(65535, int(options.get("tickrate", 20))))


def rom_file(key: str) -> Path:
    for d in (HERE / "roms", ARCHIVE_DIR / "roms"):
        if (d / f"{key}.ch8").exists():
            return d / f"{key}.ch8"
    return HERE / "roms" / f"{key}.ch8"


def fetch_archive() -> bool:
    try:
        fetch.git(ARCHIVE_DIR, ARCHIVE_URL, ARCHIVE_COMMIT)
        return True
    except fetch.Skip as e:
        fetch.skipped("the CHIP-8 ROMs", e)
        return False


def probe_keys(runner: str, rom: Path, platform: int, flags: int, tps: int) -> dict[int, int]:
    out = subprocess.run([runner, "--rom", str(rom), "--platform", str(platform), "--flags", str(flags),
                          "--tps", str(tps), "--frames", str(PROBE_FRAMES), "--probe"],
                         capture_output=True, text=True, check=True).stdout.split()
    return {int(k, 16): int(n) for k, n in (item.split(":") for item in out)}


def assign_keys(tested: dict[int, int], reach: dict[int, int]) -> tuple[list[int], str]:
    """reach: key -> number of start states where the key changes the screen.
tested: key -> number of polls (Ex9E/ExA1) in a run with random input."""
    live = {k for k, n in reach.items() if n}
    if not live:
        if not tested:
            return TEMPLATES["keypad-2468"][:], "default (no data)"
        live, reach = set(tested), tested
    name = max(TEMPLATES, key=lambda t: (sum(k in live for k in TEMPLATES[t]), sum(tested.get(k, 0) for k in TEMPLATES[t])))
    keys = TEMPLATES[name][:]
    spare = [i for i, k in enumerate(keys) if k not in live]
    for k in sorted((k for k in live if k not in keys), key=lambda k: (-reach[k], -tested.get(k, 0))):
        if not spare:
            break
        keys[spare.pop(0)] = k
    return keys, name


def load_overrides(reach: dict[str, dict[str, int]]) -> dict[str, tuple[list[int], str]]:
    """Format: {rom: {"keys": [6 hex digits or "-"], "must_reach": [hex digits], "why": text}}. The must_reach keys must be reachable."""
    path = HERE / "roms" / "keymap_overrides.json"
    out: dict[str, tuple[list[int], str]] = {}
    for rom, o in (json.loads(path.read_text()) if path.exists() else {}).items():
        keys = [NO_KEY if k == "-" else int(k, 16) for k in o["keys"]]
        assert len(keys) == len(BUTTONS), rom
        for k in o["must_reach"]:
            assert reach.get(rom, {}).get(k, 0) > 0, f"{rom}: key {k} is not reachable"
            assert int(k, 16) in keys, f"{rom}: key {k} is not on a button"
        out[rom] = (keys, "override")
    return out


CSS = {"navy": "000080", "hotpink": "ff69b4", "lightcyan": "e0ffff", "aquamarine": "7fffd4", "lavender": "e6e6fa", "deeppink": "ff1493", "lightgray": "d3d3d3", "gray": "808080", "powderblue": "b0e0e6",
       "black": "000000", "white": "ffffff", "red": "ff0000"}


def rom_colors(opts: dict) -> list[int]:
    out = []
    for name, default in (("backgroundColor", "#996600"), ("fillColor", "#FFCC00"), ("fillColor2", "#FF6600"), ("blendColor", "#662200")):
        v = opts.get(name, default)
        v = CSS[v.lower()] if v.lower() in CSS else v.lstrip("#")
        v = "".join(c * 2 for c in v) if len(v) == 3 else v
        r, g, b = (int(v[i:i + 2], 16) for i in (0, 2, 4))
        out.append(r >> 3 << 11 | g >> 2 << 5 | b >> 3)
    return out


def build_body(rom: bytes, platform: int, flags: int, tps: int, keys: list[int], colors: list[int]) -> bytes:
    head = struct.pack("<BBHH6B4H", HEADER_VERSION, platform, flags, tps, *keys, *colors)
    assert len(head) == 20
    return head + rom


def copy_archive(archive: Path) -> None:
    (HERE / "roms").mkdir(exist_ok=True)
    for rom in sorted((archive / "roms").glob("*.ch8")):
        shutil.copy(rom, HERE / "roms" / rom.name)
    for name in ("programs.json", "authors.json"):
        shutil.copy(archive / name, HERE / "roms" / name)
    commit = subprocess.run(["git", "-C", str(archive), "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
    readme = (archive / "Readme.md").read_text()
    lic = re.search(r"Licensing\n-+\n(.*?)\n\n", readme, re.S)
    text = (lic.group(1) if lic else "").strip()
    (HERE / "roms" / "LICENSE").write_text(
        "chip8Archive by John Earnest and contributors, https://github.com/JohnEarnest/chip8Archive\n"
        f"commit {commit}\n\nUpstream Readme, section \"Licensing\":\n\n{text}\n")


def clip_text(text: str, limit: int) -> str:
    text = " ".join(text.split())
    if len(text.encode()) <= limit:
        return text
    cut = text.encode()[:limit].decode(errors="ignore")
    return cut.rsplit(" ", 1)[0] if " " in cut else cut


def help_flags(meta: dict, keys: list[int]) -> list[str]:
    names = ["left", "right", "up", "down", "A", "B"]
    pad = [f"{n}=key {k:X}" for n, k in zip(names, keys) if k != NO_KEY]
    controls = " ".join(pad + ["start=pause", "select=start again"])
    return ["--how", clip_text(meta.get("howto") or "A CHIP-8 game; the buttons stand for the keys of the original.", 480),
            "--controls", controls]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--fetch", action="store_true")
    ap.add_argument("--archive", type=Path)
    ap.add_argument("--runner")
    ap.add_argument("--carts", type=Path, default=HERE.parent.parent / "engine" / "build" / "chip8" / "carts")
    ap.add_argument("--only", nargs="*", default=[])
    args = ap.parse_args()
    if args.archive:
        copy_archive(args.archive)
    roms = HERE / "roms"
    programs = json.loads((roms / "programs.json").read_text())
    if args.fetch and not all(rom_file(k).exists() for k in programs):
        fetch_archive()
    keys_file = roms / "keys.json"
    known: dict[str, dict[str, int]] = json.loads(keys_file.read_text()) if keys_file.exists() else {}
    reach_file = roms / "reach.json"
    reach: dict[str, dict[str, int]] = json.loads(reach_file.read_text()) if reach_file.exists() else {}
    overrides = load_overrides(reach)
    table = ["| ROM | LEFT RIGHT UP DOWN A B | how |", "|---|---|---|"]
    args.carts.mkdir(parents=True, exist_ok=True)
    made = over6 = 0
    missing: list[str] = []
    for key, meta in programs.items():
        if args.only and key not in args.only:
            continue
        rom_path = rom_file(key)
        if not rom_path.exists():
            missing.append(key)
            continue
        opts = meta.get("options", {})
        platform = PLATFORMS[meta.get("platform", "chip8")]
        flags = quirk_flags(opts)
        tps = rom_tps(opts)
        if args.runner:
            known[key] = {f"{k:X}": n for k, n in probe_keys(args.runner, rom_path, platform, flags, tps).items()}
        tested = {int(k, 16): n for k, n in known.get(key, {}).items()}
        over6 += len(tested) > len(BUTTONS)
        live = {int(k, 16): n for k, n in reach.get(key, {}).items()}
        keys, how = overrides.get(key) or assign_keys(tested, live)
        table.append(f"| {key} | {' '.join('-' if k == NO_KEY else f'{k:X}' for k in keys)} | {how} |")
        body = build_body(rom_path.read_bytes(), platform, flags, tps, keys, rom_colors(opts))
        raw = args.carts / f"{key}.body"
        raw.write_bytes(body)
        title = meta["title"].encode()[:64].decode(errors="ignore")
        subprocess.run([sys.executable, str(PACK), "--type", "data", "--target", "chip8", "--name", title, "--shelf", "CHIP-8",
                        *help_flags(meta, keys), str(raw), str(args.carts / f"{key}.t9")], check=True, capture_output=True)
        raw.unlink()
        made += 1
    if not args.only and not missing:
        (roms / "keymaps.md").write_text("\n".join(table) + "\n")
    if args.runner:
        keys_file.write_text(json.dumps(known, indent=1, sort_keys=True) + "\n")
    if missing:
        print(f"warning: {len(missing)} of {len(programs)} CHIP-8 ROMs are not available (no fetch yet or no network; run with --fetch): their carts are not made", file=sys.stderr)
    print(f"{made} carts in {args.carts}; {over6} ROMs test more than {len(BUTTONS)} keys (extra keys unreachable)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
