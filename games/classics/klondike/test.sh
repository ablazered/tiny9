#!/bin/sh
# the scenarios of test.py on six boards, both 128x64 boards included
set -e
cd "$(dirname "$0")"
python3 test.py
