#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# build.sh: build/micropolis.wasm from sim/, src/ and the generated src/gen/ (tools/gen_data.py, art/logo.py)
set -eu
cd "$(dirname "$0")"; mkdir -p build
sh tools/cc.sh src/main.cpp build/micropolis.wasm
