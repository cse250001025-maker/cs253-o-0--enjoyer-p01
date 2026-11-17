# Working application and presentation guide

This is an engineering demo, not an official course submission. Run commands from the repository root.

## Before presenting

```bash
cd /home/darshik/Lab-Projects/cs253-o-0--enjoyer-p01
make verify
```

This rebuilds and checks the app and tests: one million generated updates per differential mode with oracle/A/B; additional mixed seeds 7 and 253; UBSan and ASan (leak detection disabled); deterministic demonstration outputs; actual A/B benchmark and plot. Logs: results/verification/latest/. It restores the optimized application at the demo step. The checks stop at the first error. This is evidence for these workloads, not a proof that every possible input is correct. Use nonnegative durations whose path sums fit int64.

## What to say (about five minutes)

1. **Problem (30 seconds):** We model tasks with durations and prerequisite edges. After dependencies change, we keep a valid topological order and calculate the earliest possible finish times and longest dependency chain. We model work; we do not execute build tools.
2. **Architecture (45 seconds):** include/ defines shared types, storage and the BuildGraph contract. app/ parses commands and dispatches to a selected backend. A recomputes broadly; B repairs order/finish times incrementally. Oracle is the independent reference used by tests.
3. **Live behavior (two minutes):** Show the commands below. A/B/oracle produce the same demonstrated results. Explain cycle rejection, duration decreases and edge deletion.
4. **Correctness (45 seconds):** Show PASS lines from saved verification logs and run a short repeatable differential example. Explain that alternative valid orders/paths are validated, not blindly compared as strings in general. The small demo has unique critical paths and deliberately exact expected output.
5. **Measurement (one minute):** Show the actual A/B SVG. Explain that shorter bars mean less measured time for this workload; whiskers show one sample standard deviation. Do not claim B is always faster.

## One-command verified presentation

```bash
make demo
```

This builds the app/real benchmark, runs demo/operations.txt separately with A, B and oracle, compares each output to demo/expected.txt, generates five benchmark repetitions and writes results/demo/updates.svg. It prints a PASS line only if all comparisons succeed. Compiler output is in results/demo/build.log; counters are in each backend's .counters.txt file.

Open **results/demo/updates.svg** in the IDE's image preview or a browser. No Python package installation is needed for this plot.

## Show the commands yourself

```bash
cat demo/operations.txt
./bin/run_ops --structure B --check --counters < demo/operations.txt
```

Example: tasks 0/1/2/3 have durations 3/2/4/1 and dependencies 0->1, 0->2, 1->3, 2->3.

| Stage                         | Length              | Critical path |
| ----------------------------- | ------------------- | ------------- |
| Initial graph                 | 8                   | 0->2->3       |
| W 2 1: reduce task 2 duration | 6                   | 0->1->3       |
| E 3 0: attempt a cycle        | 6, unchanged; CYCLE | 0->1->3       |
| E 0 1: duplicate              | 6, unchanged; DUP   | 0->1->3       |
| D 0 1: remove dependency      | 5                   | 0->2->3       |
| W 2 -1: invalid duration      | 5, unchanged; BAD   | 0->2->3       |

For a live typing demo:

```bash
./bin/run_ops --structure B --check --counters
```

Paste commands from demo/operations.txt. Replies appear immediately after Enter. Ctrl+D on an empty line finishes input and prints counters. Start another process to get a new empty graph.

## Show repeatable correctness

```bash
make difftest OPS=1000 SEED=253
```

It runs insertion-only and mixed operations, with **backends=oracle,A,B**. Reported operation count includes initial task creation. Before presenting, open results/verification/latest/million.log, seed7.log, seed253.log, ubsan.log and asan.log to show the actual larger completed runs without waiting for compilation during the talk.

## Benchmark separately

```bash
make real-bench
mkdir -p results/manual
./bin/real_updates 128 500 5 253 > results/manual/updates.csv
python3 scripts/summarize_real.py results/manual
```

Arguments: vertices, generated updates per repetition, repetitions, seed. The summarizer requires at least five matching repetitions per backend. Same stream and fresh state per repetition; execution order alternates. Timing includes real update calls, counters and clock overhead; excludes setup, answer checking and output. Validation can affect cache state between updates. The graph starts with isolated tasks, and some random updates may be rejected/duplicates; results apply to this generated mixed workload.

Raw CSV, mean/sample-standard-deviation CSV, SVG and summary-time metadata are retained. Collection flags/compiler/source evidence is in build and verification logs; summary metadata alone is not collection provenance.

**Use bin/real_updates for the paired update demo.** This checkout also has production benchmark adapters in bin/bench (backend=real_structures), calibration tools, and an indexed EF heap; those newer files have been preserved.

## Scope

This runbook does not assert official assignment compliance, student approvals, complete derivation PDFs or final report readiness. This checkout includes shared_heap_cp.cpp, verify_cp.cpp, the shared critical-path engine and indexed heap. include/binary_heap.hpp is required by those tests and shared CP code; it must remain present. No unsupported common-interface ES/LS/slack commands are presented. adversary/ is unchanged by this work.
