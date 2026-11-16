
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
make            # builds ./bin/run_ops, ./bin/app and the test and benchmark binaries
```

## Quick start

For the application integration only (without the benchmark suite), on Linux:

```bash
make app integration-test
./bin/run_ops --structure B --check --counters < tests/integration_ops.txt
```

Or use the shell script on Linux or WSL, with `g++` and `make` installed:

```bash
bash scripts/build.sh --test
./bin/run_ops --structure B --check --counters < tests/integration_ops.txt
```

Use `A`, `B`, or `oracle` for `--structure`. `bin/app` runs the same protocol
as `bin/run_ops` (`.exe` on Windows). `--check` verifies invariants after updates;
`--counters` writes counters to stderr. The integration tests include 5,000 seeded
updates comparing A/B with the oracle, plus the existing Structure B and oracle tests.
The example file prints five `OK` lines, then `CYCLE`, `LEN 9`, `PATH 0 1 2`,
and `CHECK OK`.

The B application adapter preserves the incremental topological-order engine and
uses the existing full critical-path engine in `bench/critical_path.hpp` for cached
queries. Incremental critical-path propagation and replacing the benchmark's
placeholder backends remain separate work.

```bash
printf 'T 3\nT 2\nT 4\nE 0 1\nE 1 2\nE 2 0\nQ LEN\n' | ./bin/run_ops --structure B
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
make test       # differential test of A and B against the oracle, plus invariant checks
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
./scripts/run_all.sh    # builds, tests, runs all experiments, regenerates figures (~TODO min)
                        # writes results/raw/ and results/figures/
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
