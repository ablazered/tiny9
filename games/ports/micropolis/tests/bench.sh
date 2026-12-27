#!/bin/sh
# bench.sh [CITY_NO]: milliseconds of each part of the simulation on the chip model (esp32s3-ls027b7dh01, the WASM interpreter) and the units of work it counts
set -e; cd "$(dirname "$0")/.."; T=${T9:-../../../cli/dist/tiny9-linux-x86_64}; ms() { sed -n 's/.*"avg_ms":\([0-9.]*\).*/\1/p' build/bench.json; }
i=0; for w in nothing mapScan power pollution crime population fire decTraffic smooth1 smoothTerrain sprites census evaluation animate generate clearCensus; do
    sh tools/cc.sh tests/bench.cpp build/bench.wasm -DCITY_NO=${1:-2} -DWHAT=$i
    $T run build/bench.wasm --frames 99 --out build/bench > build/bench.json; a=$(ms); $T run build/bench.wasm --frames 119 --out build/bench > build/bench.json; b=$(ms)
    python3 -c "print('%-14s %7.2f ms  units %s' % ('$w', ($b * 119 - $a * 99) / 20, '$(sed -n 's/.*@//p' build/bench/engine.log)'))"; i=$((i + 1))
done
