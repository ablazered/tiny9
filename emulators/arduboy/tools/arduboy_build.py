#!/usr/bin/env python3
"""Builds open-source Arduboy games into cartridges (emulators/arduboy/README.md).

Usage: arduboy_build.py [ID ...] [--out DIR] [--jobs N] [--games FILE]

Games are listed in emulators/arduboy/games.json. A game entry has these fields: id, name, genre, url, commit, subdir, ino, license, how/controls.
Optional fields: repo (the clone directory, when several games share a repository), srcdirs (more directories with .cpp files to compile),
includes (more -I directories), cflags, ino_only (the other .ino files of the directory are other versions).
--games FILE reads the entries from another list. The IDs on the command line select the games to build.
Outputs: DIR/wasm/<id>.wasm (before asyncify), DIR/carts/ab-<id>.t9, DIR/sizes.txt. The default DIR is build/arduboy.
Requires git and the zig compiler ($PY: a Python with the ziglang package). wasm-opt comes from build/tools/binaryen (downloaded once, release 134)."""
import json, os, platform, shutil, subprocess, sys, tarfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "engine" / "tools"))
import fetch  # noqa: E402

ENGINE = Path(__file__).resolve().parents[3] / "engine"
AB = Path(__file__).resolve().parents[1]
_venv = ENGINE.parent / ".venv/bin/python"
PY = os.environ.get("PY") or (str(_venv) if _venv.exists() else sys.executable)
BINARYEN = ENGINE / "build/tools/binaryen"
BINARYEN_VERSION = "version_134.a"   # The tag and the asset names of release 134 have the suffix ".a".
BINARYEN_URL = f"https://github.com/WebAssembly/binaryen/releases/download/{BINARYEN_VERSION}/binaryen-{BINARYEN_VERSION}-{platform.machine()}-linux.tar.gz"
BINARYEN_SHA256 = {"x86_64": "1d36402f83ccef82f7d53ed5cc4a1f55b73b4e9e141e469397cdcdc33d46f6dd", "aarch64": "9dee1c7735f4aaff2a18bd62b6087147f49dff66e709de436ffa7560a208c4df"}
ENV = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(ENGINE / ".zig-cache"), ZIG_LOCAL_CACHE_DIR=str(ENGINE / ".zig-cache"))
CXX = [PY, "-W", "ignore", "-m", "ziglang", "c++"]
CC = [PY, "-W", "ignore", "-m", "ziglang", "cc"]
TARGET = ["--target=wasm32-freestanding", "-mcpu=mvp", "-mbulk-memory", "-fno-builtin", "-ffunction-sections", "-fdata-sections"]
INCLUDES = [f"-I{AB}/shim/libc", f"-I{AB}/shim", f"-I{AB}/vendor/arduboy2", f"-I{AB}/vendor/arduboytones", f"-I{ENGINE}/include"]
CXXFLAGS = ["-std=gnu++17", "-Oz", "-w", "-fpermissive", "-fno-strict-return", "-fno-exceptions", "-fno-rtti", "-Wno-c++11-narrowing", "-Wno-invalid-constexpr", "-fms-extensions"] + TARGET + INCLUDES


class BuildError(Exception):
    pass


def run(cmd, **kw):
    r = subprocess.run(cmd, env=ENV, capture_output=True, text=True, **kw)
    if r.returncode:
        raise BuildError(f"{' '.join(map(str, cmd[:6]))} ...\n{(r.stdout + r.stderr)[:3000]}")
    return r.stdout


def wasm_opt():
    exe = BINARYEN / "bin/wasm-opt"
    if not exe.exists():
        BINARYEN.parent.mkdir(parents=True, exist_ok=True)
        tgz = BINARYEN.parent / "binaryen.tar.gz"
        fetch.http(BINARYEN_URL, BINARYEN_SHA256[platform.machine()], tgz)
        with tarfile.open(tgz) as t:
            t.extractall(BINARYEN.parent)
        (BINARYEN.parent / f"binaryen-{BINARYEN_VERSION}").rename(BINARYEN)
        tgz.unlink()
    return str(exe)


def fetched(g, src):
    try:
        fetch.git(src / g.get("repo", g["id"]), g["url"], g["commit"])
        return True
    except fetch.Skip as e:
        fetch.skipped(g["id"], e)
        return False


def newer(out, srcs):
    return out.exists() and all(out.stat().st_mtime >= Path(s).stat().st_mtime for s in srcs)


def compile_one(cmd, srcs, out):
    if newer(out, srcs):
        return
    out.parent.mkdir(parents=True, exist_ok=True)
    run(cmd + ["-c", str(srcs[0]), "-o", str(out)])


def shared_objects(obj, pool):
    deps = [p for p in (AB / "shim").rglob("*") if p.is_file()] + [p for p in (AB / "vendor").rglob("*") if p.is_file()] + [ENGINE / "include/tc_api.h"]
    jobs = []
    for f in sorted((AB / "vendor/arduboy2").glob("*.cpp")) + sorted((AB / "shim").glob("*.cpp")):
        jobs.append(pool.submit(compile_one, CXX + CXXFLAGS, [f] + deps, obj / (f.stem + ".o")))
    for f in sorted((AB / "shim").glob("*.c")):
        jobs.append(pool.submit(compile_one, CC + ["-std=c11", "-Oz", "-w"] + TARGET + INCLUDES, [f] + deps, obj / (f.stem + ".o")))
    for j in jobs:
        j.result()
    return sorted(obj.glob("*.o"))


def build(g, out, shared, pool):
    gid = g["id"]
    gd = out / "src" / g.get("repo", gid) / g["subdir"]
    sk = out / "obj" / gid
    sk.mkdir(parents=True, exist_ok=True)
    cpp = sk / "sketch.cpp"
    run([sys.executable, str(AB / "tools/ino2cpp.py"), str(gd), str(cpp), g["ino"]] + (["only"] if g.get("ino_only") else []))
    flags = [f"-I{gd}"] + [f"-I{gd / d}" for d in g.get("includes", [])] + CXXFLAGS + g.get("cflags", [])
    objs = []
    extra = sorted(gd.glob("*.cpp")) + [f for d in g.get("srcdirs", []) for f in sorted((gd / d).rglob("*.cpp"))]
    for i, f in enumerate([cpp] + extra):
        o = sk / f"{i}.o"
        run(CXX + flags + ["-c", str(f), "-o", str(o)])
        objs.append(str(o))
    raw = out / "wasm" / f"{gid}.wasm"
    raw.parent.mkdir(parents=True, exist_ok=True)
    run(CXX + TARGET + ["-nostdlib", "-Wl,--no-entry", "-Wl,--gc-sections", "-Wl,-z,stack-size=16384"] + objs + [str(s) for s in shared] + ["-o", str(raw)])
    opt = wasm_opt()
    tmp = out / "wasm" / f"{gid}.opt.wasm"
    final = out / "wasm" / f"{gid}.async.wasm"
    run([opt, "--enable-bulk-memory", "-Oz", str(raw), "-o", str(tmp)])
    run([opt, "--enable-bulk-memory", "--asyncify", "--pass-arg=asyncify-imports@env.flip", "-Oz", str(tmp), "-o", str(final)])
    tmp.unlink()
    carts = out / "carts"
    carts.mkdir(exist_ok=True)
    cart = carts / f"ab-{gid}.t9"
    run([PY, str(ENGINE / "tools/pack.py"), "--type", "wasm", "--id", f"ab-{gid}", "--name", g["name"], "--screen", "128x64", "--shelf", "Arduboy",
         "--how", g["how"], "--controls", g["controls"], str(final), str(cart)])
    return gid, raw.stat().st_size, final.stat().st_size, cart.stat().st_size


def main():
    args = sys.argv[1:]
    out, jobs, ids, games_file = ENGINE / "build/arduboy", os.cpu_count() or 4, [], AB / "games.json"
    while args:
        a = args.pop(0)
        if a == "--out": out = Path(args.pop(0)).resolve()
        elif a == "--games": games_file = Path(args.pop(0)).resolve()
        elif a == "--jobs": jobs = int(args.pop(0))
        else: ids.append(a)
    games = json.loads(games_file.read_text())
    if ids:
        games = [g for g in games if g["id"] in ids]
    out.mkdir(parents=True, exist_ok=True)
    try:
        wasm_opt()
    except fetch.Skip as e:
        fetch.skipped("the Arduboy games (no wasm optimizer)", e)
        return
    with ThreadPoolExecutor(jobs) as pool:
        shared = shared_objects(out / "obj/shared", pool)
        repos = {g.get("repo", g["id"]): g for g in games}
        gone = set(r for r, ok in zip(repos, pool.map(lambda g: fetched(g, out / "src"), repos.values())) if not ok)
        games = [g for g in games if g.get("repo", g["id"]) not in gone]
        def one(g):
            try:
                return build(g, out, shared, pool)
            except BuildError as e:
                return g["id"], str(e)
        rows = list(pool.map(one, games))
    ok = [r for r in rows if len(r) == 4]
    lines = [f"{gid} wasm {raw} asyncify {asy} cart {cart}" for gid, raw, asy, cart in ok]
    (out / "sizes.txt").write_text("\n".join(lines) + "\n")
    print("\n".join(lines))
    for gid, why in (r for r in rows if len(r) == 2):
        print(f"FAILED {gid}: {why}", file=sys.stderr)
    if len(ok) != len(rows):
        sys.exit(1)


if __name__ == "__main__":
    main()
