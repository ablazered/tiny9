#!/bin/sh
# golden.sh [BUDGET ...]: the 17 runs of cases.txt against the original's recorded reports, for each amount of work per call (0: a tick is done in one call)
set -eu
cd "$(dirname "$0")/.."; rc=0; mkdir -p build
for b in ${*:-0 150}; do
    while read -r n c s t e tools; do case $n in ''|\#*) continue;; esac; sh tests/one.sh "$n" "$c" "$s" "$t" "$e" $([ -n "$tools" ] && echo 1 || echo 0) "$b" < /dev/null || rc=1; done < tests/cases.txt
done
exit $rc
