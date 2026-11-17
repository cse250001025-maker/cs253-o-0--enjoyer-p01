> Presentation: `make demo`; comprehensive checks: `make verify`. See [DEMO_GUIDE.md](DEMO_GUIDE.md). Commands refer to this cs253-o-0--enjoyer-p01 checkout.

# Project 01: Build ordering and Critical Paths

Team O(0) Enjoyers, CS253/MA253, 3

## Team and roles

| Name             | Roll no.  | GitHub                   | Role                                  | Module folder             | Derivation |
| ---------------- | --------- | ------------------------ | ------------------------------------- | ------------------------- | ---------- |
| Veer Manawat     | 250041041 | @mc250041041-prog        | Team lead; Structure A owner          | `src/structA/`            | D1         |
| Kedar Hadnurkar  | 250001038 | @KedarH-250001038        | Structure B owner                     | `src/structB/`            | D2         |
| Darshik Ladhe    | 250001025 | @cse250001025-maker      | Architect                             | `include/`, `app/`        | D3         |
| Harshil Yadav    | 250001081 | @cse250001081-creator    | Oracle owner                          | `oracle/`, `tests/`       | D4         |
| Atharva Kulkarni | 250004008 | @Atharva-250004008       | Analyst; critical-path and heap owner | `src/critical/`, `bench/` | D5         |
| Abhishek Hadke   | 250001001 | @abhishekhadke-250001001 | Adversary; automation lead            | `adversary/`, `scripts/`  | D6         |

## Summary

A build system has tasks with durations and dependencies between them. It must keep a valid build order and the critical path (the longest chain of dependent tasks, which sets the minimum build time) up to date while dependencies change. Structure A recomputes a topological order (Kahn / DFS) and the critical path from scratch after every change. Structure B maintains the order incrementally with the Pearce-Kelly algorithm and updates the critical path only in the affected region. Both are checked against a simple BFS/DFS oracle.

## Requirements

- OS: Ubuntu 22.04
- Compiler: g++ 11 or newer with C++17, `-O2`
- Libraries: standard library only in the structures. Python 3 with matplotlib and pandas are used only for data generation and figures.

## Build

```bash
make            # builds bin/run_ops (A/B/oracle), bin/app and the production A/B benchmarks
```

## Quick start

```bash
printf 'T 3\nT 2\nT 4\nE 0 1\nE 1 2\nE 2 0\nQ LEN\n' | ./bin/run_ops --structure A
```

Expected output (the last edge would create a cycle, so it is rejected):

```text
OK
OK
OK
OK
OK
CYCLE
LEN 9
```

## Tests

Run these commands from the project root (the folder containing Makefile).
They compile the current sources and return a nonzero exit status on failure.

| Command                                    | What it runs                                                                                            |
| ------------------------------------------ | ------------------------------------------------------------------------------------------------------- |
| `make check`                               | Shared graph, all-backend CLI, B/oracle unit tests, regressions and reset checks                        |
| `make test`                                | Everything in check, A/B/oracle differential tests in insertion and mixed modes, benchmark smoke checks |
| `make test OPS=1000000 SEED=20260928`      | Same suite with one million generated updates **per differential mode**                                 |
| `make difftest OPS=1000 SEED=7`            | Both differential modes with chosen operation count/seed                                                |
| `make regression-test`                     | Deterministic regressions and counters-only reset for every backend                                     |
| `make sanitize OPS=1000`                   | Correctness and differential tests under UBSan                                                          |
| `make sanitize SANITIZER=address OPS=1000` | Same checks under ASan                                                                                  |
| `make bench-test`                          | Smoke checks for the production benchmark and its CSV output                                    |

`OPS` counts generated updates in each mode; reported totals also include initial task creation. Default is 100,000 updates, seed 20260928. Builds define HAVE_STRUCT_A and HAVE_STRUCT_B, so differential testing includes oracle,A,B. Assertions stay enabled in C++ tests even when user flags contain NDEBUG. Full checks require the default WITH_B=1 WITH_ORACLE=1.

ASan normally includes leak detection. In environments where LeakSanitizer cannot work under process tracing, use `ASAN_OPTIONS=detect_leaks=0 make sanitize SANITIZER=address OPS=1000`; this checks memory access but does not check leaks. Sanitizer tests rebuild their binaries to avoid using stale optimized executables. Use `make app` afterward to restore the optimized application.

The deleted historical test_bench.cpp, test_worker2.cpp and test_integration.cpp are not prerequisites. Their old W2 entry point delegates to the maintained regression suite; `integration-test` runs check plus differential tests. This does not claim that every assertion in the deleted suites has been reproduced. Use the supported root `make bench-test` smoke target.

Verification of these entry points: `make test` passed with 100,000 generated updates in each mode (100,024 operations including setup), seed 20260928, backends oracle/A/B. UBSan and ASan commands passed with OPS=1000; ASan used detect_leaks=0. The optimized app was rebuilt afterward. Exact commands and exit codes are in `bin/root-test-evidence/checks.json`, with separate logs in the same directory. These are root-command verification results, not million-operation or production-benchmark claims.

## Evaluation interface (hidden tests)

```bash
./bin/run_ops --structure A < ops.txt > out.txt
./bin/run_ops --structure B < ops.txt > out.txt
```

Input and output follow the format published for Project 01 (until it is published, the provisional protocol in `INTERFACE.md` section 10 is used). One example is shown in Quick start above.

## Benchmarks and figures

```bash
./scripts/build.sh     # builds the application and production benchmarks
# scripts/run_all.sh is empty and awaits W4 implementation.
```

## Repository map

| Folder / file                           | Contents                                                             |
| --------------------------------------- | -------------------------------------------------------------------- |
| `include/`                              | Shared interface: types, `DiGraph`, `BuildGraph`, `BinaryHeap`       |
| `src/structA/`                          | Structure A: static topological sort and critical path recomputation |
| `src/structB/`                          | Structure B: Pearce-Kelly incremental order                          |
| `src/critical/`                         | Critical-path engine (full and incremental)                          |
| `app/`                                  | `run_ops` evaluation binary and application                          |
| `oracle/`                               | Simple reference implementation and the differential test driver     |
| `adversary/`                            | Adversarial input generators                                         |
| `bench/`                                | Benchmark harness and operation counters                             |
| `tests/`                                | Unit tests and invariant checks                                      |
| `scripts/`                              | `run_all.sh` and plotting scripts                                    |
| `results/raw/`, `results/figures/`      | Raw CSV logs (seeds recorded) and generated figures                  |
| `docs/derivations/`, `docs/slides/`     | Derivations `D1` to `D6` and the slides                              |
| `INTERFACE.md`, `REPORT.md`, `TOOLS.md` | Interface and invariants, report, tool declaration                   |

## Results at a glance

[REPORT.md](REPORT.md) gives the Task 4 calibration, measured prediction outcomes, and final audit.

## Known limitations

## Tools and references (see TOOLS.md and REPORT.md §References)

- D. J. Pearce and P. H. J. Kelly, "A dynamic topological sort algorithm for directed acyclic graphs", ACM Journal of Experimental Algorithmics 11, Article 1.7.
- A. B. Kahn, "Topological sorting of large networks", Communications of the ACM 5(11), 1962.
- T. H. Cormen, C. E. Leiserson, R. L. Rivest, C. Stein, _Introduction to Algorithms_ (topological sort, longest paths in DAGs, heaps).
- AI and other tools: see `TOOLS.md`.

## Current integrated status

Worker 2 changes from fixes_D2.zip are integrated. Default builds now link actual A, B and oracle. Run:

```bash
./scripts/build.sh
make worker2-test check oracle-test integration-test
./bin/run_ops --structure B --check < tests/integration_ops.txt
```

A has eager scheduling, queue/custom-heap Kahn kernels and counters-only reset. B has incremental EF propagation (including decreases), counters-only reset, and latest-start and slack queries on its concrete class. B criticalLen reads the indexed maximum in O(1), criticalPath walks maintained predecessors in O(L), and top-k sorts in O(V log V). Concrete ES/LS/slack/cycle accessors are not new text commands or common-interface requirements yet.

Existing earliestFinish() naming is preserved; earliest_finish() forwards to it for compatibility. Shared graph storage keeps its existing implementation and ordinary error helper. The oracle's API mismatch and duplicate type shim are fixed. Oracle reset now clears counters only; root regressions check reset preservation for A/B/oracle. Integration tests create fresh graphs when they need empty state.

The focused W2 suite and 5,000-update integration run pass; exact sanitizer results are in handoffs/evidence/worker2-import/. The maintained differential harness is now wired into root make test; only locally recorded operation counts are verified, not an automatic million-operation claim. Path sums must fit signed int64. See handoffs/WORKER2_IMPORT.md for merge details and handoffs/WORKER2_REVIEW.md for the friend's original report (historical paths/results, not current commands).

## Current reproduction entry point

Run `./scripts/run_all.sh quick` for root correctness tests (1,000 updates per differential mode), actual A/B update benchmark smoke (five repetitions), CSV summaries and source/machine provenance. `full` increases correctness testing to 100,000 updates per mode; benchmark remains deliberately smoke-sized. Output is results/smoke/<mode>/. Any failure stops the script. This supersedes earlier statements that run_all.sh is empty.

`make bench` builds `bin/bench`. Run `mkdir -p results/raw && bin/bench --out results/raw` for both experiments. `skew.csv` measures the production A queue and heap Kahn kernels and the production B DFS kernel. `incr.csv` replays the same seeded acyclic insertions on separate ordering-only and complete A/B instances. Ordering-only time includes edge validation and storage. Complete time includes the same ordering work followed by eager critical-path maintenance. The phase boundary is sampled inside the complete operation, and its two durations add to the complete time. A uses its default min-heap Kahn order. B maintains earliest finish, critical predecessors, and an indexed maximum during the update. Its path query materializes the maintained predecessor chain. B's separate latest-start and slack queries are outside the benchmark.

The harness measures B on every insertion. `--full-every F` records A timings on steps divisible by F, with -1 elsewhere. Both A instances still apply every insertion. Production counters are enabled for both `make bench` and the compatibility target `make timing`. Setup, validation, and CSV writes are outside the timed regions. Run `python3 bench/summarize.py results/raw` to print the tables.

`make real-bench` builds `bin/real_updates`, a separate mixed production-update smoke benchmark. Its optional arguments are vertices, updates, repetitions, and seed.
