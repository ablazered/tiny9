#!/usr/bin/env python3
"""Builds open-source Playdate games into cartridges (emulators/playdate/README.md).

Usage: playdate_build.py [ID ...] [--out DIR] [--list FILE]

Games are listed in emulators/playdate/games.json. Without network access, a game that cannot be fetched is skipped (SKIP line).
Output: DIR/carts/pd-<id>.t9 (DIR defaults to build/playdate)."""
import json
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "engine" / "tools"))
import cover_cart  # noqa: E402
import fetch  # noqa: E402
from pd_assets import Atlas, AssetError, font_lua, font_record, lua_str, parse_fnt, wav_to_sfx  # noqa: E402
from pd_ops import floor_assign  # noqa: E402
from pd_png import PngError, read_png  # noqa: E402
import base64  # noqa: E402

ENGINE = Path(__file__).resolve().parents[3] / "engine"
PD = Path(__file__).resolve().parents[1]
PACK = ENGINE / "tools" / "pack.py"
SKIP_DIRS = {"SystemAssets", "launchImages", ".git"}


def part_name(rel):
    return "g." + re.sub(r"[^a-z0-9_.\-]", "_", rel.lower().replace("/", ".")).strip(".")


def source(g):
    if "path" in g:
        return (ENGINE / g["path"]).resolve()
    dest = ENGINE / "build/playdate/src" / g.get("repo", g["id"])
    fetch.git(dest, g["url"], g["commit"])
    return dest


def collect(src, g, cfg):
    root = src / g.get("subdir", "source")
    PD_ROOT[0] = root
    skip = set(g.get("exclude", []))
    parts, atlas, images, tables, fonts, sounds, files, blobs = {}, Atlas(), {}, {}, {}, {}, {}, {}
    font_jobs = []
    for f in sorted(root.rglob("*")):
        if not f.is_file() or SKIP_DIRS & set(f.relative_to(root).parts):
            continue
        rel = f.relative_to(root).as_posix()
        if rel in skip or any(rel.startswith(s) for s in skip):
            continue
        ext = f.suffix.lower()
        stem = rel[:-len(f.suffix)] if f.suffix else rel
        if ext == ".lua":
            parts[part_name(stem)] = floor_assign(f.read_text(encoding="utf-8", errors="replace").lstrip("\ufeff"))
        elif ext == ".png":
            if re.search(r"-table-\d+-\d+$", stem):
                m = re.match(r"^(.*)-table-(\d+)-(\d+)$", stem)
                font_jobs.append((m.group(1), f, int(m.group(2)), int(m.group(3))))
            else:
                try:
                    w, h, rows = read_png(f.read_bytes())
                except (PngError, Exception) as e:
                    print("  warning: %s: %s" % (rel, e)); continue
                atlas.add("i:" + stem, w, h, rows); images[stem] = "i:" + stem
        elif ext == ".wav":
            s = wav_to_sfx(f.read_bytes())
            if s:
                sounds[stem] = s
        elif ext == ".fnt":
            font_jobs.append((stem, f, None, None))
        elif ext in (".json", ".txt", ".csv", ".tmj", ".lvl", ".dat", ".bin"):
            name = "f." + re.sub(r"[^A-Za-z0-9_.\-]", "_", rel.replace("/", "."))
            blobs[name] = f.read_bytes(); files[rel] = name
    fonts_recs = {}
    fnts = {stem: f for stem, f, cw, ch in font_jobs if cw is None}
    for stem, f, cw, ch in font_jobs:
        if cw is not None:
            if stem in fnts and stem not in fonts_recs:
                props, glyphs, kern = parse_fnt(fnts[stem].read_text(encoding="utf-8", errors="replace"))
                w, h, rows = read_png(f.read_bytes(), keep_white=False)
                fonts_recs[stem] = font_record(f, stem, rows, w, cw, ch, "f:" + stem, atlas, props, glyphs, kern)
            elif stem not in fnts:
                w, h, rows = read_png(f.read_bytes()); atlas.add("i:" + stem, w, h, rows)
                tables[stem] = ("i:" + stem, cw, ch, w, h)
    for stem, f, cw, ch in font_jobs:
        if cw is None and stem not in fonts_recs:
            props, glyphs, kern = parse_fnt(f.read_text(encoding="utf-8", errors="replace"))
            if "data" in props:
                import zlib  # noqa
                png = base64.b64decode(props["data"])
                w, h, rows = read_png(png, keep_white=False)
                fonts_recs[stem] = font_record(f, stem, rows, w, int(props["width"]), int(props["height"]), "f:" + stem, atlas, props, glyphs, kern)
    return parts, atlas, images, tables, fonts_recs, sounds, files, blobs


def assets_lua(g, cfg, atlas_out, images, tables, fonts, sounds, files):
    sheets, place = atlas_out
    L = ["return {", " config = {crank=%s}," % lua_str(cfg.get("crank", "none")), " sheets = {"]
    for i, (w, h, _) in enumerate(sheets):
        L.append("  {w=%d,h=%d,blob=\"pd_sheet%d\"}," % (w, h, i))
    L.append(" }, images = {")
    for stem, key in sorted(images.items()):
        sh, x, y = place[key]; w, h = ATLAS_SIZES[key]
        L.append("  [%s]={%d,%d,%d,%d,%d}," % (lua_str(stem), sh, x, y, w, h))
    L.append(" }, tables = {")
    for stem, (key, cw, ch, w, h) in sorted(tables.items()):
        sh, x, y = place[key]
        L.append("  [%s]={sh=%d,x=%d,y=%d,cw=%d,ch=%d,cols=%d,rows=%d}," % (lua_str(stem), sh, x, y, cw, ch, w // cw, h // ch))
    L.append(" }, fonts = {")
    for stem, rec in sorted(fonts.items()):
        L.append("  [%s]=%s," % (lua_str(stem), font_lua(rec, place)))
    L.append(" }, sounds = {")
    for stem, s in sorted(sounds.items()):
        L.append("  [%s]=%s," % (lua_str(stem), s))
    L.append(" }, files = {")
    for rel, name in sorted(files.items()):
        L.append("  [%s]=%s," % (lua_str(rel), lua_str(name)))
    L.append(" }, info = {")
    px = (PD_ROOT[0] / "pdxinfo")
    if px.exists():
        for line in px.read_text(errors="replace").splitlines():
            if "=" in line and not line.startswith("#"):
                k, v = line.split("=", 1); L.append("  [%s]=%s," % (lua_str(k.strip()), lua_str(v.strip())))
    L.append(" }, about = {name=%s,author=%s,license=%s,source=%s}," % tuple(lua_str(g.get(k, "")) for k in ("name", "author", "license", "url")))
    L.append("}")
    return "\n".join(L) + "\n"


ATLAS_SIZES = {}
PD_ROOT = [None]


def build(g, out):
    cfg = g
    src = source(g)
    parts, atlas, images, tables, fonts, sounds, files, blobs = collect(src, g, cfg)
    for key, w, h, rows in atlas.items:
        ATLAS_SIZES[key] = (w, h)
    if "g.main" not in parts:
        raise RuntimeError("no main.lua in " + g.get("subdir", "source"))
    atlas_out = atlas.build()
    work = out / "work" / g["id"]
    work.mkdir(parents=True, exist_ok=True)
    args = ["python3", str(PACK), "--type", "lua", "--id", "pd-" + g["id"], "--name", g["name"], "--screen", "400x240", "--shelf", "Playdate",
            "--how", g["how"], "--controls", g["controls"], "--made-with", ("%s, %s" % (g["author"], g["license"]))[:48]]
    for p in sorted((PD / "lib").glob("pd_*.lua")):
        (work / p.name).write_text(p.read_text())
        args += ["--module", "%s=%s" % (p.stem, work / p.name)]
    (work / "pd_assets.lua").write_text(assets_lua(g, cfg, atlas_out, images, tables, fonts, sounds, files))
    args += ["--module", "pd_assets=%s" % (work / "pd_assets.lua")]
    for name, text in parts.items():
        (work / (name + ".lua")).write_text(text)
        args += ["--module", "%s=%s" % (name, work / (name + ".lua"))]
    for i, (w, h, data) in enumerate(atlas_out[0]):
        (work / ("pd_sheet%d" % i)).write_bytes(data); args += ["--blob", "pd_sheet%d=%s" % (i, work / ("pd_sheet%d" % i))]
    for name, data in blobs.items():
        (work / name).write_bytes(data); args += ["--blob", "%s=%s" % (name, work / name)]
    lic = next((p for p in src.glob("*") if p.name.lower().startswith(("licen", "unlicen", "copying"))), None)
    notices = g.get("notices", "")
    (work / "pd_license").write_text((lic.read_text(errors="replace") if lic else g["license"]) + ("\n\n" + notices if notices else ""))
    args += ["--blob", "pd_license=%s" % (work / "pd_license")]
    (work / "main.lua").write_text('-- name: %s\n-- id: pd-%s\nrequire("pd_boot")\n' % (g["name"], g["id"]))
    carts = out / "carts"
    carts.mkdir(parents=True, exist_ok=True)
    r = subprocess.run(args + [str(work / "main.lua"), str(carts / ("pd-%s.t9" % g["id"]))], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError("pack.py: " + (r.stdout + r.stderr)[-600:])
    if "cover" in g:   # Set "cover" (keys, at, method) only for a title picture that shows the game name. Without "cover", the launcher shows the name as text.
        cover_cart.add("pd-" + g["id"], carts / ("pd-%s.t9" % g["id"]), **g["cover"])
    return carts / ("pd-%s.t9" % g["id"])


def main(argv):
    out, ids, lst = ENGINE / "build/playdate", [], PD / "games.json"
    it = iter(argv)
    for a in it:
        if a == "--out": out = Path(next(it))
        elif a == "--list": lst = Path(next(it))
        else: ids.append(a)
    games = [g for g in json.load(open(lst)) if not ids or g["id"] in ids]
    for g in games:
        try:
            p = build(g, out)
        except fetch.Skip as e:
            fetch.skipped(g["id"], e)
            continue
        print("%-12s %7d bytes  %s" % (g["id"], p.stat().st_size, p))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
