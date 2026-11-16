#!/usr/bin/env bash
# tests/smoke_bench.sh -- end-to-end checks of bin/bench on tiny inputs. NOT a benchmark: the
# output goes to a temporary directory that is deleted afterwards and no timing is evaluated.
#
# Checks: command-line validation and exit codes; CSV shape (every row has as many fields as the
# header, expected row counts); production ordering counter values; component timings and A
# sampling; and agreement on non-timing columns for builds and runs with the same seed.
#   Usage: tests/smoke_bench.sh        (from anywhere; builds what it needs)
set -u
cd "$(dirname "$0")/.."
make -s -C bench all timing || { echo "build failed"; exit 1; }
TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
fails=0
ok()   { echo "ok   $1"; }
bad()  { echo "FAIL $1"; fails=$((fails + 1)); }
expect_exit() {  # expected-code description args...
    local want=$1 what=$2; shift 2
    python3 - "$TMP" "$@" <<'PY_CMD' >/dev/null 2>&1
import subprocess
import sys
try:
    sys.exit(subprocess.run(["bin/bench", "--out", *sys.argv[1:]], timeout=60).returncode)
except subprocess.TimeoutExpired:
    sys.exit(124)
PY_CMD
    local got=$?
    [ "$got" -eq "$want" ] && ok "$what (exit $got)" || bad "$what: expected exit $want, got $got"
}

# ---- command line ---------------------------------------------------------------------------
expect_exit 0 "--help"                    --help
expect_exit 2 "non-numeric --n"           --n abc
expect_exit 2 "--n 0"                     --n 0
expect_exit 2 "--n 12x (trailing junk)"   --n 12x
expect_exit 2 "--reps 0"                  --reps 0
expect_exit 2 "--inserts 0"               --inserts 0
expect_exit 2 "--full-every 0 (was SIGFPE)" --full-every 0
expect_exit 2 "--sizes with empty entry"  --sizes 10,,20
expect_exit 2 "--sizes with non-number"   --sizes 10,x
expect_exit 2 "negative --seed"           --seed -1
expect_exit 2 "seed beyond 64 bits"       --seed 18446744073709551616
expect_exit 2 "unknown --exp"             --exp nope
expect_exit 2 "unknown option"            --bogus
expect_exit 2 "option missing its value"  --n
expect_exit 2 "--inserts beyond the edges left" --exp incr --sizes 5 --inserts 100 --reps 1
expect_exit 1 "unwritable --out directory" --exp incr --sizes 20 --inserts 2 --reps 1 --out /nonexistent_dir_for_bench_smoke

# ---- tiny runs, counted and counter-free builds --------------------------------------------
ARGS="--exp all --n 300 --sizes 50,100 --reps 2 --inserts 20 --full-every 5 --seed 7"
mkdir -p "$TMP/a" "$TMP/b" "$TMP/timing"
bin/bench $ARGS --out "$TMP/a"  >/dev/null 2>&1 || bad "counted run failed"
bin/bench $ARGS --out "$TMP/b"  >/dev/null 2>&1 || bad "second counted run failed"
bin/bench_timing $ARGS --out "$TMP/timing" >/dev/null 2>&1 || bad "timing entry point failed"

python3 - "$TMP" <<'EOF' || fails=$((fails + 1))
import csv, sys
tmp = sys.argv[1]
errors = []
def check(cond, msg):
    print(("ok   " if cond else "FAIL ") + msg)
    if not cond: errors.append(msg)

def load(d, name):
    with open(f"{tmp}/{d}/{name}.csv", newline="") as f:
        raw = list(csv.reader(f))
    return raw[0], raw[1:]

for d in ("a", "b", "timing"):
    for name, nrows in (("skew", 5 * 2 * 3), ("incr", 2 * 2 * 20)):
        head, rows = load(d, name)
        check(all(len(r) == len(head) for r in rows), f"{d}/{name}.csv: every row has {len(head)} fields")
        check(len(rows) == nrows, f"{d}/{name}.csv: {len(rows)} rows (expected {nrows})")
        check({r[head.index("backend")] for r in rows} == {"real_structures"},
              f"{d}/{name}.csv: production backend label")
        check({r[head.index("counters_on")] for r in rows} == {"1"},
              f"{d}/{name}.csv: production counters enabled")
        check({r[head.index("seed")] for r in rows} == {"7", "8"},
              f"{d}/{name}.csv: seeds are base seed + rep (7, 8)")

head, rows = load("a", "skew")
expected_edges = {"A_kahn_queue": 2, "A_kahn_heap": 2, "B_dfs": 1}
exact = True
for values in rows:
    r = dict(zip(head, values))
    n, m = int(r["n"]), int(r["m"])
    algo = r["algo"]
    exact &= int(r["vertices"]) == n
    exact &= int(r["edges_scanned"]) == expected_edges[algo] * m
    exact &= int(r["heap_ops"]) == (2 * n if algo == "A_kahn_heap" else 0)
check(exact and {r[head.index("algo")] for r in rows} == set(expected_edges),
      "skew reports the expected operation counts for all three production kernels")

head, rows = load("a", "incr")
exact = True
for values in rows:
    r = dict(zip(head, values))
    for backend in ("a", "b"):
        order_only, complete, order_phase, cp = (
            int(r[f"{backend}_{field}_ns"])
            for field in ("order_only", "complete", "order_phase", "critical_path")
        )
        if backend == "a" and int(r["step"]) % 5 != 0:
            exact &= (order_only, complete, order_phase, cp) == (-1, -1, -1, -1)
        else:
            exact &= min(order_only, order_phase, cp) >= 0 and complete == order_phase + cp
check(exact, "complete updates include both measured phases and A follows --full-every")

for name in ("skew", "incr"):
    ha, ra = load("a", name)
    keep = [i for i, h in enumerate(ha) if not h.endswith("_ns")]
    strip = lambda rows: [[r[i] for i in keep] for r in rows]
    for d in ("b", "timing"):
        hb, rb = load(d, name)
        check(ha == hb and strip(ra) == strip(rb),
              f"{d}/{name}.csv agrees on every non-timing column")
sys.exit(1 if errors else 0)
EOF

if [ "$fails" -eq 0 ]; then echo "SMOKE TESTS PASSED"; else echo "$fails SMOKE CHECK GROUP(S) FAILED"; exit 1; fi
