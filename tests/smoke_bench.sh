#!/usr/bin/env bash
# tests/smoke_bench.sh -- end-to-end checks of bin/bench on tiny inputs. NOT a benchmark: the
# output goes to a temporary directory that is deleted afterwards and no timing is evaluated.
#
# Checks: command-line validation and exit codes; CSV shape (every row has as many fields as the
# header, expected row counts); seed / backend / counters_on columns; exact operation counts in
# the counted build and all-zero counts in the -DBENCH_NO_COUNTERS build; and that two runs with
# the same seed agree on every column except the timings.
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
    bin/bench --out "$TMP" "$@" >/dev/null 2>&1; local got=$?  # a later --out in "$@" wins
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
expect_exit 2 "--sizes trailing comma"      --sizes 10,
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
mkdir -p "$TMP/a" "$TMP/b" "$TMP/nc"
bin/bench $ARGS --out "$TMP/a"  >/dev/null 2>&1 || bad "counted run failed"
bin/bench $ARGS --out "$TMP/b"  >/dev/null 2>&1 || bad "second counted run failed"
bin/bench_timing $ARGS --out "$TMP/nc" >/dev/null 2>&1 || bad "counter-free run failed"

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

for d in ("a", "nc"):
    for name, nrows in (("skew", 5 * 2 * 4), ("incr", 2 * 2 * 20)):
        head, rows = load(d, name)
        check(all(len(r) == len(head) for r in rows), f"{d}/{name}.csv: every row has {len(head)} fields")
        check(len(rows) == nrows, f"{d}/{name}.csv: {len(rows)} rows (expected {nrows})")
        check(head[-1] == "backend" and {r[-1] for r in rows} == {"standin"}, f"{d}/{name}.csv: backend column says standin")

head, rows = load("a", "skew")
col = {h: i for i, h in enumerate(head)}
check({r[col["seed"]] for r in rows} == {"7", "8"}, "skew seeds are base seed + rep (7, 8)")
check({r[col["counters_on"]] for r in rows} == {"1"}, "counted build records counters_on=1")
exact = True
for r in rows:
    n, m = int(r[col["n"]]), int(r[col["m"]])
    v, es, er = int(r[col["vertices"]]), int(r[col["edges_scanned"]]), int(r[col["edges_relaxed"]])
    hp, hq, hc = int(r[col["heap_push"]]), int(r[col["heap_pop"]]), int(r[col["heap_compare"]])
    algo = r[col["algo"]]
    if algo == "A_kahn_queue":   exact &= (v, es, er, hp, hq, hc) == (n, m, 0, 0, 0, 0)
    elif algo == "A_kahn_heap":  exact &= (v, es, er, hp, hq) == (n, m, 0, n, n) and hc > 0
    elif algo == "B_dfs":        exact &= (v, es, er, hp, hq, hc) == (n, m, 0, 0, 0, 0)
    elif algo == "critical_path": exact &= (v, es, er, hp, hq, hc) == (2 * n, 0, 2 * m, 0, 0, 0)
    else: exact = False
check(exact, "skew operation counts match V, E, 2V, 2E exactly for all 40 rows")

head, rows = load("nc", "skew")
col = {h: i for i, h in enumerate(head)}
zero_cols = ["vertices", "edges_scanned", "edges_relaxed", "heap_push", "heap_pop", "heap_compare"]
check(all(int(r[col[c]]) == 0 for r in rows for c in zero_cols) and {r[col["counters_on"]] for r in rows} == {"0"},
      "counter-free build: every counter column is 0 and counters_on=0")
# affected_vertices / affected_edges come from IncrementalOrder::Stats (a return value that is
# always maintained), not from BENCH_COUNT, so they survive -DBENCH_NO_COUNTERS: the counted and
# the counter-free build must report identical values for the same seed.
ha, ra = load("a", "incr"); hn, rn = load("nc", "incr")
keep = [i for i, h in enumerate(ha) if h not in {"inc_ns", "full_ns", "counters_on"}]
strip = lambda rows: [[r[i] for i in keep] for r in rows]
check(ha == hn and strip(ra) == strip(rn), "incr.csv: counted and counter-free builds agree on every non-timing column")

# Same seed, same everything except timings.
for name, timing in (("skew", {"time_ns"}), ("incr", {"inc_ns", "full_ns"})):
    ha, ra = load("a", name); hb, rb = load("b", name)
    keep = [i for i, h in enumerate(ha) if h not in timing]
    strip = lambda rows: [[r[i] for i in keep] for r in rows]
    check(ha == hb and strip(ra) == strip(rb), f"{name}.csv: two runs with seed 7 agree on every non-timing column")
head, rows = load("a", "incr")
col = {h: i for i, h in enumerate(head)}
check({r[col["seed"]] for r in rows} == {"7", "8"}, "incr seeds are base seed + rep (7, 8)")
timed = [int(r[col["full_ns"]]) >= 0 for r in rows]
check(all(t == (int(r[col["step"]]) % 5 == 0) for t, r in zip(timed, rows)), "full_ns is timed exactly on every 5th step (else -1)")
sys.exit(1 if errors else 0)
EOF

if [ "$fails" -eq 0 ]; then echo "SMOKE TESTS PASSED"; else echo "$fails SMOKE CHECK GROUP(S) FAILED"; exit 1; fi
