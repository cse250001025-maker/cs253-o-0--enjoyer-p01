#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
mkdir -p results/demo
make app real-bench > results/demo/build.log 2>&1
for backend in A B oracle; do
    echo "=== $backend: dependency updates and critical paths ==="
    ./bin/run_ops --structure "$backend" --check --counters < demo/operations.txt > "results/demo/$backend.txt" 2> "results/demo/$backend.counters.txt"
    diff -u demo/expected.txt "results/demo/$backend.txt"
    cat "results/demo/$backend.txt"
done
./bin/real_updates 128 500 5 253 > results/demo/updates.csv
python3 scripts/summarize_real.py results/demo
echo 'PASS: all three implementations match the demonstration; open results/demo/updates.svg'
