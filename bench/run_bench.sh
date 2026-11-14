#!/usr/bin/env bash
# bench/run_bench.sh -- rerun every experiment and regenerate every figure.
# To be called from scripts/run_all.sh. Usage: bench/run_bench.sh [quick]
set -euo pipefail
cd "$(dirname "$0")/.."
SEED=20260928
make -C bench all
mkdir -p results/raw results/figures
if [ "${1:-}" = "quick" ]; then
    bin/bench --exp all --n 20000 --sizes 1000,10000 --reps 5 --inserts 200 --seed $SEED --out results/raw
else
    bin/bench --exp all --n 100000 --sizes 1000,10000,100000 --reps 5 --inserts 1000 --seed $SEED --out results/raw
fi
python3 bench/plot.py --raw results/raw --out results/figures
