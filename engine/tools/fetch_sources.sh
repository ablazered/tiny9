#!/bin/sh
# fetch_sources.sh [NAME ...]: downloads the original game sources the ports' converters and oracles read into
# sources/<name>/ (next to engine/) (git-ignored, never committed), each at the commit pinned below, with tools/fetch.py
# (a clone already at its commit is left alone; no network = one SKIP line per source). SOURCES_DIR overrides the target directory.
# Pins: the commits listed below.
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
DEST="${SOURCES_DIR:-$HERE/../../sources}"
PY="${PY:-python3}"
LIST="rogue Davidslv/rogue f4653c2a2ee6981a73abe9dfda055134285e1e79
liero gliptic/liero a2ed03cbbabc4fd0af0ed6f1e4f37aa4b69e45fa
openliero openliero/openliero 86f2fae43380447db9a5b1ceb181cbe5e25b3f61
micropolis SimHacker/micropolis c98f6b08519887b450d9be198bfca5237aab6d0c"
printf '%s\n' "$LIST" | while read -r name repo sha; do
    if [ $# -gt 0 ]; then case " $* " in *" $name "*) ;; *) continue;; esac; fi
    "$PY" "$HERE/fetch.py" git "$DEST/$name" "https://github.com/$repo.git" "$sha"
done
