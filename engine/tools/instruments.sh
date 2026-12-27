#!/bin/sh
# instruments.sh OUT.t9 - the shared instruments (instruments/*.xmi, tools/instruments.def) as the data cart of blobs that every host keeps under the key `instruments` (core/store.h TC_STORE_INSTRUMENTS)
set -eu
cd "$(dirname "$0")/.."
mkdir -p "$(dirname "$1")"
"${PY:-python3}" tools/pack.py --type data --target instruments --name Instruments --blob-dir instruments "$1" > /dev/null
