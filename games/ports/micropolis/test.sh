#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# test.sh: the simulation against the original's reports (a whole tick in one call and in pieces), then the game by its buttons
set -eu
cd "$(dirname "$0")"; mkdir -p build
[ -x "${T9:-../../../cli/dist/tiny9-linux-x86_64}" ] || { echo "SKIP: no tiny9 tool"; exit 0; }
sh tests/golden.sh 0 137; python3 tests/walk.py
