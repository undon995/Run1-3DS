#!/bin/bash
# usage: run_compare.sh Run.swf [steps]
set -e
cd "$(dirname "$0")/.."
gcc -O2 -Wall -Wextra -shared -fPIC -Iinclude source/run_core.c -o /tmp/librun.so -lm
exec timeout 85 python3 tests/compare_with_swf.py "$1" /tmp/librun.so "${2:-600}"
