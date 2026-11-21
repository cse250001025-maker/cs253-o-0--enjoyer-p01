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

This project models build targets as a directed graph with nonnegative durations. Structure A uses queue/min-heap Kahn ordering and full scheduling passes; Structure B uses iterative DFS initialization and Pearce–Kelly incremental ordering with finish-time propagation. An independent oracle and validators check statuses, topology, scheduling and rejected-operation preservation. Through C3, correctness is checked against the oracle and performance is measured on random DAGs and three adversarial families. The first measurements show B faster on sampled random insertions and A faster on full diamond propagation. Raw measurements and figures are reproducible with `make c3`; details are in REPORT.md.

## Requirements

- C++17 compiler, Make, Bash and Python 3. No external graph/heap library is used in the implementations.
- Current checkpoint verification environment is recorded in results/checkpoints/c2/latest/environment.json. Exact local compiler, OS, CPU/cache information and Python versions for C3 are recorded in results/checkpoints/c3/latest/environment.json.
- Ubuntu 22.04/g++ 11 compatibility is not claimed as tested. Core correctness tests and the real-update SVG summarizer require no third-party Python packages. The C3 pipeline and SVG figures use only the Python standard library. Historical optional calibration uses NumPy/SciPy; the older PNG plotter uses matplotlib.

## Build

```bash
make
```

Builds bin/run_ops, bin/app, production benchmarks, and all adversarial generators. No existing bin/ files are needed. Compiler temporary files stay under bin/tmp.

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

```bash
make c3                          # fresh-source C2 tests, C3 experiments, figures
./scripts/run_all.sh              # defaults to the complete C3 pipeline
./scripts/run_all.sh c3           # equivalent
./scripts/run_all.sh figures      # regenerate figures from retained raw CSVs
```

C3 runs five repetitions/seeds (20260928–20260932), three adversarial families
at k=64,256,1024, random insertions at V=128,512,2048, and static ordering at
V=10000 with five skew exponents. Outputs: results/raw/*.csv,
results/figures/*.svg plus summary/prediction checks, and machine/source/run
provenance in results/checkpoints/c3/latest/. Setup and validation are outside
measured intervals; production counters and clock overhead are included.
This run took 54.342 seconds (recorded in that environment file). Allow several minutes
for the source-only build/tests and experiments; host load affects runtime.

```bash
./bin/adversary chain_reorder 8 > /tmp/reorder.ops
./bin/run_ops --structure B --check < /tmp/reorder.ops
./bin/adversary long_chain_cycle 8 > /tmp/cycle.ops
./bin/adversary diamond 8 > /tmp/diamond.ops
make adversary-test
```

`bin/adversary FAMILY k` emits the three assignment targets: chain reordering,
diamonds, and a cycle after a long chain. `bin/chain_satellite k s`
also emits operations; `bin/diamond_graph k` prints the diamond diagram and
checks the exact topological-order count for small k. Adversarial arguments are
validated and generators are deterministic. See [adversary/README.md](adversary/README.md)
for examples and D5 proof arguments. Historical C3 duration-update workloads are
retained in `bench/c3_workloads.hpp` for the existing benchmark and figures.
`./scripts/run_all.sh quick` retains
the smaller paired mixed-update smoke workflow. Historical calibration commands
are retained in REPORT.md.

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
| adversary/ | Required chain reordering, diamond DAG and long-chain-cycle generators |
| bench/ | Production experiment adapters, paired update runner and calibration/plot scripts |
| scripts/ | Build, checkpoint verification, demo and measurement automation |
| results/ | Raw data, figures and checkpoint evidence; never compiler binaries |
| demo/ | Deterministic application example and expected replies |
| docs/ | Derivations, preserved c1 draft and preregistered C3 prediction plan; slides are final scope |
| bin/ | Ignored build/temp output |

## Results at a glance

| Checkpoint requirement | Reproduction/evidence |
| --- | --- |
| A, B and independent oracle | make all; source paths above |
| Differential test at 10^5 updates | make c2; insertion and mixed modes, seed 20260928 |
| Invariants and reset | Included in make test, with dedicated shared heap/CP checks |
| Prediction history | Original c1 draft plus C3 predictions committed at 8caf185 before collection |
| Adversarial measurements and first figures | make c3; results/raw/, results/figures/ and C3_STATUS.md |
| Random insertion, V=2048 | A 59.294 us/update; B 1.016 us/update (five-run means) |
| Diamond toggles, k=1024 | A 25.104 us/update; B 40.354 us/update (five-run means) |
| C3 counter predictions | 165/165 per-run checks supported; exact data in results/figures/prediction_checks.csv |

See C2_STATUS.md and C3_STATUS.md for acceptance evidence and REPORT.md for measured numbers and figure captions.

## Known limitations

Path sums must fit signed int64; cross-backend overflow behavior outside that domain is not specified. The current numeric CLI does not implement the full named Makefile-like application or expose ES/LS/slack/cycle-witness commands; those remain project-completion work beyond c2's listed algorithm/test gate. Large-graph performance is different from many updates on a small correctness graph. Shared CP routines are tested, but A/B also have their own scheduling paths; do not describe every backend as using one identical engine. Local tests do not establish remote collaborator settings, PR approval or verified student attribution. See C3_STATUS.md for the actual tag/publication state. REPORT.pdf and presentation slides belong to the final checkpoint and are outside this C3 submission.

## Tools and references

See TOOLS.md for actual AI/tool assistance and review limits. Algorithm references: A. B. Kahn, “Topological sorting of large networks” (1962); D. J. Pearce and P. H. Kelly, “A dynamic topological sort algorithm for directed acyclic graphs” (2006); Cormen et al., Introduction to Algorithms, topological sorting and DAG paths. REPORT.md retains prediction history and measurement references.
