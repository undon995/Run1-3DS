#!/bin/bash
# Proves that levels can be finished: run_plan.sh FIRST LAST SPEED SKATER IDLE [LOADS]; routes go to tests/routes/
cd "$(dirname "$0")/.."; mkdir -p tests/routes; gcc -O2 -DW=${WIDTH:-400} -Iinclude tests/plan.c source/run_core.c source/original_maps.c -lm -o /tmp/plan || exit 1
seq $1 $2 | xargs -P 5 -I{} sh -c "timeout 50 /tmp/plan {} $3 $4 $5 ${6:-2} > tests/routes/{}_$3.txt || echo level {} failed" 2>&1 | sort -V
