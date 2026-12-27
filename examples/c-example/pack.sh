#!/bin/sh
# Packs the C Example program as the cart <out> (default build/web-carts/c-example.t9) and the sample file sample.memo as a data cart
# next to it (<out dir>/c-example-file.t9). `tiny9 run <the data cart> --target <the program cart>` runs the viewer.
set -eu
cd "$(dirname "$0")/../../engine"
PY="${PY:-$PWD/../.venv/bin/python}"
OUT="${1:-build/web-carts/c-example.t9}"
D="$(dirname "$OUT")"
[ -f build/c-example/c-example.wasm ] || sh ../examples/c-example/build.sh
mkdir -p "$D"
"$PY" tools/pack.py --type wasm --id c-example --name "C Example" --hints --shelf Examples --opens memo \
    --how "Ⓑ dash: faster square
Best score is saved
Opens .memo files
Ⓐ viewer: text or hex" --controls "dpad=move B=dash A=start, again, text or hex" build/c-example/c-example.wasm "$OUT" > /dev/null
"$PY" tools/pack.py --type data --target c-example --file-ext memo --name "C Example File" ../examples/c-example/sample.memo "$D/c-example-file.t9" > /dev/null
