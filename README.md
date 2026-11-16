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
make            # builds bin/run_ops (A), bin/app and the existing stand-in benchmark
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

```bash
make check      # shared-storage, A CLI and existing B order-engine checks
make test       # all groups; currently blocked on oracle/B adapter and W3 harnesses
#   operations: 10^5 at c2, 10^6 at final
# a passing run ends with: ALL TESTS PASSED
```

## Evaluation interface (hidden tests)

```bash
./bin/run_ops --structure A < ops.txt > out.txt
./bin/run_ops --structure B < ops.txt > out.txt
```

Input and output follow the format published for Project 01 (until it is published, the provisional protocol in `INTERFACE.md` section 10 is used). One example is shown in Quick start above.

## Benchmarks and figures

```bash
./scripts/build.sh     # builds the application and existing benchmark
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

| Quantity | Structure A | Structure B | Notes                      |
| -------- | ----------- | ----------- | -------------------------- |
|          |             |             | See `REPORT.md` section 11 |

## Known limitations

## Tools and references (see TOOLS.md and REPORT.md §References)

- D. J. Pearce and P. H. J. Kelly, "A dynamic topological sort algorithm for directed acyclic graphs", ACM Journal of Experimental Algorithmics 11, Article 1.7.
- A. B. Kahn, "Topological sorting of large networks", Communications of the ACM 5(11), 1962.
- T. H. Cormen, C. E. Leiserson, R. L. Rivest, C. Stein, _Introduction to Algorithms_ (topological sort, longest paths in DAGs, heaps).
- AI and other tools: see `TOOLS.md`.

## Current W1 implementation status (16 November 2026)

W1 fixes are applied directly to this project at the user's explicit request; the old integration_output copy was removed. Use `./scripts/build.sh` and `make check`. `bin/app` remains compatible with `bin/run_ops`. Build temporary files stay in `bin/tmp`. See [handoffs/STATUS.md](handoffs/STATUS.md) for actual results and [INTERFACE.md](INTERFACE.md) for the provisional protocol.

The default application supports the real existing A implementation. B's order engine is tested, but its BuildGraph adapter is missing. Oracle has a `critical_path`/`criticalPath` override mismatch. Full-backend builds require reviewed owner fixes, then `make app WITH_B=1 WITH_ORACLE=1`. Full correctness requires `make test WITH_B=1 WITH_ORACLE=1 OPS=100000 SEED=20260928`; this is a future gate, not a passing result. The requested W3 differential CLI is `--ops N --seed S`.

The bootstrap A factory lives in app/structure_a_entry.cpp and is excluded when src/structA/struct_a.cpp becomes available. All compile commands force the canonical types header ahead of the oracle's old duplicate-type shim; W3 must remove that shim. A/oracle reset migration and eager update-time CP are still owner work. A may defer CP until queries; do not use these timings for full-update claims. Individually valid int64 durations can overflow a path sum; backend arithmetic handling is unresolved. B/oracle, independent differential tests and official submission requirements are not declared complete.
