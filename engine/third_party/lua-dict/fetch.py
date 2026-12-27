#!/usr/bin/env python3
"""Collect the training corpus for the cartridge dictionary: foreign, permissively licensed Lua only (stdlib only, needs git and network).
Clones repositories with allow-listed licenses into CORPUS_DIR (in build/, not committed) and writes SOURCES.md (URL, license, commit, files used).
Run once, then with --pico8, then with --more. The corpus is reproducible from SOURCES.md by commit.  Usage: fetch.py [--max-repos 90]"""
import argparse, hashlib, json, os, subprocess, sys, time, urllib.request, urllib.parse

CORPUS_DIR = os.environ.get("LUA_DICT_CORPUS") or os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../build/lua-dict-src"))
ALLOWED = {"MIT", "Apache-2.0", "BSD-2-Clause", "BSD-3-Clause", "Zlib", "Unlicense", "CC0-1.0", "ISC", "0BSD"}
QUERIES = [
    "topic:love2d", "topic:love2d-library", "topic:love2d-game", "topic:lua-library topic:game", "topic:pico-8", "topic:tic-80", "topic:gamedev",
    "topic:game-engine", "topic:lovr", "topic:solar2d", "topic:defold", "topic:roguelike", "topic:lua-game", "topic:game-development",
]
MORE_QUERIES = ["pico-8 in:name,description", "pico8 in:name,description", "pico-8 cart in:name,description,readme", "pico-8 game jam in:description", "tic-80 in:name,description",
                "love2d game in:name,description language:lua", "lua game in:description language:lua", "arcade game in:description language:lua",
                "puzzle game in:description language:lua", "platformer in:description language:lua", "roguelike in:description language:lua", "tetris in:name,description language:lua"]
P8_QUERIES = ["topic:pico-8", "topic:pico8", "topic:pico-8-game", "topic:pico8-games", "topic:tic80", "topic:fantasy-console"]   # PICO-8 carts (.p8) are not detected as Lua by GitHub
HEADERS = {"User-Agent": "tiny9-dict-corpus", "Accept": "application/vnd.github+json"}


def api(url):
    for attempt in range(5):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=HEADERS), timeout=40) as r:
                return json.load(r)
        except Exception as e:
            print("api retry", url[:90], e, file=sys.stderr)
            time.sleep(20 * (attempt + 1))
    return {}


def candidates(limit, queries):
    seen = {}
    for q in queries:
        for page in (1, 2, 3):
            url = "https://api.github.com/search/repositories?" + urllib.parse.urlencode(
                {"q": f"{q if q in P8_QUERIES + MORE_QUERIES else 'language:lua ' + q} size:<30000 fork:false archived:false", "sort": "stars", "per_page": 50, "page": page})
            for r in api(url).get("items", []):
                if (r.get("license") or {}).get("spdx_id") in ALLOWED:
                    seen.setdefault(r["full_name"], r)
            time.sleep(7)  # search API: 10 requests/minute unauthenticated
        if len(seen) >= limit * 3:
            break
    return sorted(seen.values(), key=lambda r: -r["stargazers_count"])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--max-repos", type=int, default=90)
    ap.add_argument("--pico8", action="store_true", help="add the PICO-8 / TIC-80 topics to the repositories already in repos.json")
    ap.add_argument("--more", action="store_true", help="add free-text searches (pico-8, tic-80, small Lua games) to the repositories already in repos.json")
    a = ap.parse_args()
    os.makedirs(CORPUS_DIR, exist_ok=True)
    listing = os.path.join(CORPUS_DIR, "repos.json")
    rows = json.load(open(listing)) if a.pico8 or a.more else []
    have = {r["repo"] for r in rows}
    for r in candidates(a.max_repos, MORE_QUERIES if a.more else P8_QUERIES if a.pico8 else QUERIES):
        if r["full_name"] in have:
            continue
        spdx = (r.get("license") or {}).get("spdx_id")
        if spdx not in ALLOWED or len(rows) >= a.max_repos:
            continue
        dest = os.path.join(CORPUS_DIR, r["full_name"].replace("/", "__"))
        if not os.path.isdir(dest):
            if subprocess.run(["git", "clone", "-q", "--depth", "1", r["clone_url"], dest], stdin=subprocess.DEVNULL).returncode:
                continue
        sha = subprocess.run(["git", "-C", dest, "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
        rows.append({"repo": r["full_name"], "url": r["html_url"], "license": spdx, "commit": sha, "stars": r["stargazers_count"]})
        print(len(rows), r["full_name"], spdx, flush=True)
    json.dump(rows, open(listing, "w"), indent=1)


if __name__ == "__main__":
    main()
