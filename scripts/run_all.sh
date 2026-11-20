#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
mode=${1:-quick}
case "$mode" in
 quick) ops=1000 ;;
 full) ops=100000 ;;
 c3) exec python3 scripts/run_c3.py ;;
 figures) exec python3 scripts/plot_c3.py ;;
 *) echo "usage: scripts/run_all.sh [quick|full|c3|figures]" >&2; exit 2 ;;
esac
out="results/smoke/$mode"
mkdir -p "$out"
make test OPS="$ops" SEED=20260928 > "$out/tests.log" 2>&1
make real-bench > "$out/build.log" 2>&1
./bin/real_updates 128 500 5 253 > "$out/updates.csv"
python3 scripts/summarize_real.py "$out"
