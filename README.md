# Project 01: Build ordering and critical paths

Team O(0) Enjoyers — CS 253 / MA 253

## Team and roles

| Name             | Roll no.  | GitHub                   | Role                                  | Module folder             | Derivation |
| ---------------- | --------- | ------------------------ | ------------------------------------- | ------------------------- | ---------- |
| Veer Manawat     | 250041041 | @mc250041041-prog        | Team lead; Structure A owner          | `src/structA/`            | D1         |
| Kedar Hadnurkar  | 250001038 | @KedarH-250001038        | Structure B owner                     | `src/structB/`            | D2         |
| Darshik Ladhe    | 250001025 | @cse250001025-maker      | Architect                             | `include/`, `app/`        | D3         |
| Harshil Yadav    | 250001081 | @cse250001081-creator    | Oracle owner                          | `oracle/`, `tests/`       | D4         |
| Atharva Kulkarni | 250004008 | @Atharva-250004008       | Analyst; critical-path and heap owner | `src/critical/`, `bench/` | D6         |
| Abhishek Hadke   | 250001001 | @abhishekhadke-250001001 | Adversary; automation lead            | `adversary/`, `scripts/`  | D5         |

## Summary

This project models build targets as a directed graph with nonnegative durations. Structure A uses queue/min-heap Kahn ordering and full scheduling passes; Structure B uses iterative DFS initialization and Pearce–Kelly incremental ordering with finish-time propagation. An independent oracle and validators check statuses, topology, scheduling and rejected-operation preservation. At c2, correctness is the checkpoint result; performance measurements and final submission artifacts are separate requirements.

## Requirements

- C++17 compiler, Make, Bash and Python 3. No external graph/heap library is used in the implementations.
- Current c2 verification environment is recorded in results/checkpoints/c2/latest/environment.json. The inspected machine has Linux x86_64, g++ 15.2.0, GNU Make 4.4.1 and Python 3.14.4.
- Ubuntu 22.04/g++ 11 compatibility is not claimed as tested. Core correctness tests and the real-update SVG summarizer require no third-party Python packages. Optional calibration uses NumPy/SciPy; PNG plots use matplotlib.

## Build

```bash
make
```

Builds bin/run_ops, bin/app and production benchmark executables. No existing bin/ files are needed. Compiler temporary files stay under bin/tmp.

## Quick start

```bash
printf 'T 3\nT 2\nT 4\nE 0 1\nE 1 2\nE 2 0\nQ LEN\n' | ./bin/run_ops --structure B --check
```

Expected stdout:

```text
OK
OK
OK
OK
OK
CYCLE
LEN 9
```

For interactive use run `./bin/run_ops --structure B --check --counters`, enter commands, and finish with Ctrl+D. Replies appear after Enter; counters go to stderr at exit.

## Tests

```bash
make test OPS=100000 SEED=20260928
```

Runs storage, shared heap/CP, CLI, oracle/B unit, deterministic regression/reset, production benchmark smoke and differential checks. Differential runs include oracle,A,B in insertion-only AND mixed modes. Each mode performs 100,000 generated updates plus 24 initial task creations, reporting operations=100024. Success ends with `ALL ROOT TESTS PASSED`.

```bash
make c2
```

This is the checkpoint acceptance command: build and test a fresh source-only working-copy snapshot, record source hashes/environment/exit codes, and require both differential PASS records. Logs go to results/checkpoints/c2/latest/. It does not commit, tag, push or certify GitHub review. The fresh snapshot verifies independence from build artifacts; it is not a clone of an already-published c2 tag.

For a smaller check: `make test OPS=1000 SEED=7`. For final-scale operation testing: `make test OPS=1000000 SEED=20260928`. UBSan: `make sanitize OPS=1000`; ASan: `make sanitize SANITIZER=address OPS=1000`. Under tracing, LeakSanitizer may require ASAN_OPTIONS=detect_leaks=0, which excludes leak checking.

## Evaluation interface (hidden tests)

```bash
./bin/run_ops --structure A < ops.txt > out.txt
./bin/run_ops --structure B < ops.txt > out.txt
```

The repository implements the provisional numeric protocol in INTERFACE.md. The instructor's separately published evaluation format has not been provided; compliance with an unknown format is not asserted. Commands: T duration; E u v; D u v; W v duration; Q LEN/PATH/ORDER/EF/TOPK/CHECK. The quick-start is a complete example. Exit 0 means processed input (individual BAD/CYCLE responses allowed), 2 usage/I/O error, 3 invariant failure.

## Benchmarks and figures

`./scripts/run_all.sh quick` builds/tests and generates paired production-update smoke CSVs, summaries and an SVG under results/smoke/quick/. Runtime is machine-dependent and is recorded when measured; it is not a full c3/final experiment run. `make bench` builds production ordering/update experiments; `python3 bench/summarize.py results/final` summarizes retained data. Prior measurements and their machine provenance are discussed in REPORT.md; they are not new c2 measurements.

## Repository map

| Path | Purpose |
| --- | --- |
| include/ | Shared types, graph/interface, custom plain/indexed heaps and CP declarations |
| src/structA/ | Production Kahn and full scheduling implementation |
| src/structB/ | DFS/Pearce–Kelly engine and incremental scheduling adapter |
| src/critical/ | Shared full/incremental CP routines, separately tested |
| app/ | Numeric protocol parser and executable entry point |
| oracle/ | Independent reference graph and validation algorithms |
| tests/ | Differential driver, unit/invariant checks, CLI and benchmark smoke tests |
| adversary/ | Existing generators; c3 work, not a new c2 claim |
| bench/ | Production experiment adapters, paired update runner and calibration/plot scripts |
| scripts/ | Build, checkpoint verification, demo and measurement automation |
| results/ | Raw data, figures and checkpoint evidence; never compiler binaries |
| demo/ | Deterministic application example and expected replies |
| docs/ | Existing derivations and preserved c1 prediction draft; final artifacts are later scope |
| bin/ | Ignored build/temp output |

## Results at a glance

| Checkpoint requirement | Reproduction/evidence |
| --- | --- |
| A, B and independent oracle | make all; source paths above |
| Differential test at 10^5 updates | make c2; insertion and mixed modes, seed 20260928 |
| Invariants and reset | Included in make test, with dedicated shared heap/CP checks |
| c1 predicted model retained | docs/checkpoints/c1_predicted_cost.md, exported verbatim from tag c1 |

See C2_STATUS.md for the acceptance result and REPORT.md for later analysis.

## Known limitations

Path sums must fit signed int64; cross-backend overflow behavior outside that domain is not specified. The current numeric CLI does not implement the full named Makefile-like application or expose ES/LS/slack/cycle-witness commands; those remain project-completion work beyond c2's listed algorithm/test gate. Large-graph performance is different from many updates on a small correctness graph. Shared CP routines are tested, but A/B also have their own scheduling paths; do not describe every backend as using one identical engine. No c2 remote tag, collaborator settings, PR approval or student attribution is established by local tests.

## Tools and references

See TOOLS.md for actual AI/tool assistance and review limits. Algorithm references: A. B. Kahn, “Topological sorting of large networks” (1962); D. J. Pearce and P. H. Kelly, “A dynamic topological sort algorithm for directed acyclic graphs” (2006); Cormen et al., Introduction to Algorithms, topological sorting and DAG paths. REPORT.md retains prediction history and measurement references.
