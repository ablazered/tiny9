#!/usr/bin/env python3
"""Downloads pinned files and Git commits for the builds.

Offline: a fetch raises Skip, the item is left out and the exit code is 0.
HTTP 404 or 410, a missing commit or repository, or a different hash: the exit code is 1.
A busy server (HTTP 429 or 5xx) is asked again, 5 times in about a minute.
After the first network failure, the process skips every later fetch.
TINY9_FETCH_REQUIRED=1 (CI and releases): network failures are retried too, and a fetch that still fails ends with exit code 1, so no game is left out.
TINY9_FETCH_CACHE=DIR: downloads are kept in DIR by their hash and taken from it later (CI keeps this folder between runs).

module:   http(url, sha256, cache) -> bytes     git(dest, url, commit)     skipped(what, skip)
command:  fetch.py http URL SHA256 OUT          fetch.py git DIR URL COMMIT"""
import hashlib
import os
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

GONE = ("not our ref", "couldn't find remote ref", "repository not found", "not found", "does not exist", "404")
_offline = ""
REQUIRED = os.environ.get("TINY9_FETCH_REQUIRED") == "1"
STORE = Path(os.environ["TINY9_FETCH_CACHE"]).expanduser() if os.environ.get("TINY9_FETCH_CACHE") else None
WAITS = (2, 5, 15, 40)                                       # seconds before the next try


class Skip(Exception):
    """The network cannot be reached: leave the item out."""


def _give_up(why: str) -> None:
    if REQUIRED:
        sys.exit(f"fetch: {why}")
    raise Skip(why)


def _go_offline(why: str) -> None:
    global _offline
    _offline = _offline or why
    _give_up(why)


def _read(url: str) -> bytes:
    for wait in (*WAITS, None):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "tiny9-build"}), timeout=60) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if wait is None or not (e.code == 429 or e.code >= 500):
                raise
        except OSError:
            if wait is None or not REQUIRED:
                raise
        time.sleep(wait)


def http(url: str, sha256: str, cache: Path | None) -> bytes:
    if cache is not None:
        cache = Path(cache)
    if cache is not None and cache.exists() and hashlib.sha256(cache.read_bytes()).hexdigest() == sha256:
        return cache.read_bytes()
    kept = STORE and STORE / sha256
    if kept and kept.exists() and hashlib.sha256(kept.read_bytes()).hexdigest() == sha256:
        data = kept.read_bytes()
        if cache is not None:
            cache.parent.mkdir(parents=True, exist_ok=True)
            cache.write_bytes(data)
        return data
    if _offline:
        raise Skip(f"cannot fetch {url}: {_offline}")
    try:
        data = _read(url)
    except urllib.error.HTTPError as e:
        if e.code in (404, 410):
            sys.exit(f"fetch: {url}: HTTP {e.code}: the pinned file is gone")
        _give_up(f"cannot fetch {url}: {e}")
    except OSError as e:
        _go_offline(f"cannot fetch {url}: {e}")
    got = hashlib.sha256(data).hexdigest()
    if got != sha256:
        sys.exit(f"fetch: {url}: SHA-256 {got} is not the pinned {sha256}")
    for path in filter(None, (cache, kept)):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return data


def git(dest: Path, url: str, commit: str) -> None:
    dest = Path(dest)

    def run(*a: str) -> subprocess.CompletedProcess:
        return subprocess.run(["git", "-C", str(dest), *a], capture_output=True, text=True, timeout=300, env={**os.environ, "GIT_TERMINAL_PROMPT": "0"})
    if (dest / ".git").exists() and run("rev-parse", "HEAD").stdout.strip() == commit:
        return
    kept = STORE and STORE / f"git-{commit}"
    if kept and kept.exists():
        shutil.copytree(kept, dest, symlinks=True, dirs_exist_ok=True)
        if run("rev-parse", "HEAD").stdout.strip() == commit:
            return
    if _offline:
        raise Skip(f"cannot fetch {url}: {_offline}")
    dest.mkdir(parents=True, exist_ok=True)
    try:
        steps = [run("init", "-q"), run("fetch", "-q", "--depth", "1", url, commit)]
        for wait in WAITS if REQUIRED else ():
            if steps[1].returncode == 0 or any(g in steps[1].stderr.lower() for g in GONE):
                break
            time.sleep(wait)
            steps[1] = run("fetch", "-q", "--depth", "1", url, commit)
        steps.append(run("checkout", "-q", "FETCH_HEAD"))
    except (OSError, subprocess.SubprocessError) as e:
        _go_offline(f"cannot fetch {url}: {e}")
    for r in steps:
        if r.returncode:
            err = (r.stderr or "").strip()
            if any(g in err.lower() for g in GONE):
                sys.exit(f"fetch: {url} @ {commit[:12]}: {err.splitlines()[-1][:160] if err else 'gone'}")
            _go_offline(f"cannot fetch {url}: {err.splitlines()[-1][:160] if err else 'git failed'}")
    if kept and not kept.exists():
        shutil.copytree(dest, kept, symlinks=True)


def skipped(what: str, skip: Skip) -> None:
    print(f"SKIP {what}: {skip}", file=sys.stderr)


def main(argv: list) -> int:
    try:
        if len(argv) == 5 and argv[1] == "http":
            http(argv[2], argv[3], Path(argv[4]))
        elif len(argv) == 5 and argv[1] == "git":
            git(Path(argv[2]), argv[3], argv[4])
        else:
            raise SystemExit(__doc__)
    except Skip as e:
        skipped(argv[2], e)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
