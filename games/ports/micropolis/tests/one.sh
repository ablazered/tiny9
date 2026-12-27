#!/bin/sh
# one.sh NAME CITY SEED TICKS EVERY TOOLS BUDGET: one run of cases.txt in the module, compared with golden/NAME.txt
set -eu
cd "$(dirname "$0")/.."; N=$1; C=$2; B=build/g_$N
case $C in S*) K=S; I=$((${C#S} - 1));; G*) K=G; I=${C#G};; c_haight) K=c; I=0;; c_kobe) K=c; I=1;; c_bruce) K=c; I=2;; esac
sh tools/cc.sh tests/golden.cpp $B.wasm -DCITY_KIND="'$K'" -DCITY_NO=$I -DSEED=$3 -DTICKS=$4 -DEVERY=$5 -DTOOLS=$6 -DBUDGET=$7
${T9:-../../../cli/dist/tiny9-linux-x86_64} run $B.wasm --frames ${FRAMES:-60000} --out $B > $B.json || true
sed -n 's/.*@\([0-9]* t=.*\)/\1/p' $B/engine.log > $B.txt
if cmp -s $B.txt tests/golden/$N.txt; then echo "ok   $N (work per call: $7)"; else echo "FAIL $N (work per call: $7)"; diff $B.txt tests/golden/$N.txt | head -4; exit 1; fi
