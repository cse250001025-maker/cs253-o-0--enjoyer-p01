# Project 01: Build ordering and critical paths

C3 checkpoint report, Team O(0) Enjoyers, CS 253 / MA 253.
This report documents the implementation and first C3 measurements. Final-only
REPORT.pdf and presentation deliverables are outside this checkpoint.
AI-assisted preparation is declared in [TOOLS.md](TOOLS.md).

## 1. Team and contributions

| Name             | Roll no.  | GitHub                   | Role                                  | Module folder             | Derivation |
| ---------------- | --------- | ------------------------ | ------------------------------------- | ------------------------- | ---------- |
| Veer Manawat     | 250041041 | @mc250041041-prog        | Team lead; Structure A owner          | `src/structA/`            | D1         |
| Kedar Hadnurkar  | 250001038 | @KedarH-250001038        | Structure B owner                     | `src/structB/`            | D2         |
| Darshik Ladhe    | 250001025 | @cse250001025-maker      | Architect                             | `include/`, `app/`        | D3         |
| Harshil Yadav    | 250001081 | @cse250001081-creator    | Oracle owner                          | `oracle/`, `tests/`       | D4         |
| Atharva Kulkarni | 250004008 | @Atharva-250004008       | Analyst; critical-path and heap owner | `src/critical/`, `bench/` | D6         |
| Abhishek Hadke   | 250001001 | @abhishekhadke-250001001 | Adversary; automation lead            | `adversary/`, `scripts/`  | D5         |


The roles describe module responsibility, not sole authorship. Existing history
records Veer's A implementation (`0ff3854`), Kedar's DFS and Pearce-Kelly work
(`023a1e6`, `453777b`), Darshik's shared graph/application work (`8f7b203`,
`756b5fb`), Harshil's oracle fixes (`6448e3d`), Atharva's indexed heap and
production benchmark calibration (`2afb5a0`, `a984bb6`), and Abhishek's adversarial
generators (`a1eeeb8`). These commits are accessible with `git show <hash>`.
C3 prediction/automation work is recorded in `8caf185` and `7739771` with the
existing local Git identity. Peer approvals and verified GitHub identities are
not inferred from these commits.

## 2. Problem

A task has a nonnegative duration. A dependency u -> v means u must finish before
v begins. The application must reject cycles and maintain a valid build order,
earliest finish times, a critical length/path and ranked finish-time queries
under insertions, deletions and duration changes. A and B implement one common
numeric API; an independent slow oracle provides a correctness reference.
C3 explores random DAGs up to 2048 tasks, static graphs at 10000 tasks/40000
edges, and adversarial graphs up to 3073 tasks. Many updates on a small graph
in differential tests are separate from large-graph capacity measurements.

## 3. Interface and invariants

[INTERFACE.md](INTERFACE.md) specifies the full API and provisional numeric
protocol. `include/buildGraph.hpp` defines factories and shared queries.
Vertex IDs are dense int32; durations and path sums use int64. Rejected updates
preserve graph and scheduling answers. Reset clears counters, not the graph.

Storage checks enforce reciprocal in/out adjacency, unique edges, degree totals
and nonnegative weights. Backend validators check a permutation order, forward
edges, B's inverse position map, EF recurrence, maximum EF and a valid critical
path of that duration. Heap tests check ordering, membership and indexed inverse
maps. Differential snapshots test rejected-operation preservation. These checks
are distributed across the maintained tests; no single storage checker proves
all graph, schedule and heap properties.

## 4. Structure A

`src/structA/struct_a.hpp` owns adjacency storage, an order and scheduling caches.
Accepted edge updates rebuild a topological order using Kahn's algorithm and a
custom minimum-ID heap. The min-ID policy gives reproducible choices; queue Kahn
is also available as a static measurement baseline. Heap Kahn is bounded by
O(V+E+V log V); queue Kahn is O(V+E). The production kernel scans edges to build
indegrees and again during relaxation: exactly 2E adjacency entries on a DAG.

Scheduling performs forward EF and backward latest-time passes, then constructs
a critical path. A duration change preserves topology and recomputes scheduling.
Accepted updates visit V vertices in the forward CP pass. Path/length queries
use caches; top-k currently sorts all vertices in O(V log V). Rebuilding after
a deletion is deliberately conservative even though a valid order survives.
This baseline favors simple full passes and is expected to lose when B touches
only a small region. Narrow graph frontiers can keep actual heap occupancy much
smaller than V, so the heap upper bound need not describe measured time tightly.

## 5. Structure B

`src/structB/` initializes a topological order using iterative DFS. An inserted
edge that already points forward needs no reorder. For a backward edge,
Pearce-Kelly bounded searches visit forward and backward affected regions. If
a cycle is found the insertion is rejected; otherwise affected vertices are
sorted by old positions and reassigned to pooled slots. This preserves the
unaffected order and the inverse position map.

`structure_b_graph.hpp` maintains EF, predecessor links and an indexed max-heap
of EF values. A position-keyed min-heap processes propagation vertices in order;
an epoch marker deduplicates the queue. An unchanged EF stops downstream
propagation, but the best predecessor is still refreshed to repair ties after
removals. Decreases update the indexed heap as well as increases. Deletions do
not require topological reordering. A length query reads the heap maximum in
O(1), path materialization takes O(L), and top-k currently sorts in O(V log V).
Latest-time/slack concrete accessors run a separate O(V+E) pass.

## 6. Requirement beyond the lecture

B implements dynamic topological ordering following the affected-region idea of
Pearce and Kelly (2006). Its implementation uses iterative searches and sorts
visited sets/positions; this report does not claim all optimizations or every
complexity result of other dynamic-order algorithms. Incremental EF propagation
and the custom indexed EF heap extend the ordering engine to build scheduling.
The shared heap/CP module is tested independently; A and B also retain their own
production scheduling paths. No standard library graph or heap container stands
in for the structures under study. STL vectors hold adjacency/arrays and sorting
orders affected sets; random generation uses standard random engines.

## 7. Correctness and bug log

The oracle independently recomputes topology and schedules without importing the
production algorithm helpers. Its topological routine repeatedly chooses a
zero-indegree remaining vertex, which is valid for a DAG; failure to choose one
implies a cycle. The EF recurrence in topological order is correct by induction:
all predecessors have final EFs when a vertex is evaluated. The critical length
is the maximum EF and a predecessor chain supplies a witness path.

`make c2` builds a fresh source-only snapshot and runs unit, storage, heap/CP,
protocol, oracle, B, reset/regression, adversary and benchmark smoke checks.
Both insertion-only and mixed differential modes execute 100000 generated
updates plus 24 task creations, seed 20260928, against oracle/A/B. The logs and
hashes are in `results/checkpoints/c2/latest/`. Alternative valid paths/orders
are validated semantically rather than compared literally. The generated C3
small cases (k=1,2,8; seeds 7,253) replay through all three backends; those queries
only print uniquely determined lengths/statuses. Diamond order counts are
independently enumerated for k=0 through 6.

The measured harness checks status and all EFs after every update, followed by
backend invariant checks. These validations are outside timing and establish
agreement on measured cases, not correctness for all possible inputs.

| Date | Module | Real symptom | How found | Fix commit |
| --- | --- | --- | --- | --- |
| 2026-11-20 | scripts | `make c2` referenced absent scripts/check_c2.py | README/Makefile audit | 7739771 |
| 2026-11-20 | adversary/build | Existing diamond tool printed a diagram, with no replayable stream or root build/test integration | C3 requirement audit | 7739771 |
| 2026-11-20 | new adversary test | Test expected OK but Q CHECK correctly emitted CHECK OK | First oracle replay test | 7739771 |
| 2026-11-20 | new benchmark counters | Subtracting only A's forward CP count left backward scheduling visits labelled as ordering search work | Counter/source inspection | 7739771 |

The legacy unit-duration satellites do not repeatedly raise chain EF after the
first insertion. The new increasing-duration workload makes full propagation a
valid claim on every update; the old generator is retained without that claim.

## 8. Adversarial inputs

[adversary/README.md](adversary/README.md) documents replay commands and targets.
`workloads.hpp` is shared between the generator and measured harness.

**Chain reorder.** A k-vertex chain and k satellites start from B's reverse DFS
order. Inserting tail -> satellites in ascending ID order moves each next
satellite behind the chain. The chain lies in the bounded backward search
window, giving at least k+1 visited vertices per update. This depends on the
specified initialization. CLI replay uses the same graph/updates but builds
through the public API, whose valid initial order may differ from bulk DFS;
CLI timing therefore does not reproduce the exact affected region.

**Chain propagation.** Insert satellites -> chain head with increasing satellite
durations. Every update increases all k chain EFs. Exactly k propagation pops
per update are predicted for B, compared with A's 2k forward CP vertices. This
separates schedule work from order work, since DFS initially puts satellites
before the chain.

**Serial diamonds.** Each diamond has two independent middle vertices and a
merge; all diamonds share consecutive boundary vertices. V=3k+1 and E=4k.
Each middle pair has two relative orders, independently, giving 2^k orders.
A path chooses one middle vertex per diamond, so the critical length is 2k+w(0).
Alternating source duration forces every EF to change, testing propagation
through merges in both directions without enumerating all orders.

## 9. Predicted cost model and history

The original c1 model is preserved verbatim in
[docs/checkpoints/c1_predicted_cost.md](docs/checkpoints/c1_predicted_cost.md).
It overstates some current query performance and models queue-style A; current
production A uses a heap. The final C3 model and exact counter predictions were
committed in `8caf18505e6d3b78e90e6e8022258a259081d6d8` before collecting the
new raw CSVs: [C3 predictions](docs/checkpoints/c3_predictions.md).

A insertion costs O(D+V+E+V log V). B insertion costs
O(D+delta_E+delta_V log(1+delta_V)+sigma_E+
sigma_V log(1+sigma_V)+U log(1+V)). D is duplicate lookup work,
delta is ordering search, sigma is propagation work, and U counts changed EFs.
These are upper bounds, not fitted numerical time curves. Exact predicted
CP/search counts are plotted alongside measured counts. We do not manufacture
time coefficients after seeing timings and call them predictions. Historical
fits below retain their original provenance and are not evidence for C3
prediction-before-measurement credit.

## 10. Experimental setup and reproduction

```bash
make c3
# equivalently: ./scripts/run_all.sh c3
make figures  # regenerate from retained raw CSVs without collecting new timings
```

The machine is an AMD Ryzen 7 7840HS, 8 cores/16 logical CPUs, Linux x86_64;
L1d/L1i each total 256 KiB over 8 instances, L2 total 8 MiB, L3 16 MiB.
C3 uses g++ 13.3.0, C++17, -O2, -Wall, -Wextra (root adds -Wpedantic),
GNU Make 4.3 and Python 3.12.3. Full CPU/OS/flags, commands, elapsed runtime,
source/data SHA-256 values and prediction commit are retained in
`results/checkpoints/c3/latest/environment.json` and status/log files.

Five runs use seeds 20260928 through 20260932. Adversaries use k=64,256,1024;
chains have k updates and diamonds 32 updates. Random insertion runs use
V=128,512,2048, initial E=4V, 128 new acyclic edges and every A sample.
Static ordering uses V=10000, E=40000, alpha=0,0.5,1,1.5,2. Static kernels
warm up once; the paired adversarial harness has no separate warm-up.
Each graph is reconstructed for each run. Setup, query validation and invariant
checks are outside the measured intervals. Counters and clock reads are inside.
Backend execution order alternates by repetition for update experiments.

A plotted point averages updates within a run, then averages those five run
means. Whiskers are +/-1 sample standard deviation across runs, clipped at zero
or the lower log-axis limit. Static points average five whole-kernel runs.
Seeds alter random graphs and satellite duration increments; diamond repetitions
repeat one deterministic graph. This measures run variation, not five different
diamond topologies. The host is shared, frequency scaling enabled, without CPU
pinning or cache-miss measurements. Small timings include clock overhead.

## 11. Results and figures

<!-- C3_TABLE_START -->
| Workload | Size | A mean +/- SD (us/update) | B mean +/- SD (us/update) | A/B mean-time ratio |
| --- | ---: | ---: | ---: | ---: |
| Random insertion | 128 | 3.404 +/- 0.137 | 0.316 +/- 0.063 | 10.78 |
| Random insertion | 512 | 13.284 +/- 0.465 | 0.464 +/- 0.141 | 28.64 |
| Random insertion | 2048 | 59.294 +/- 3.371 | 1.016 +/- 0.630 | 58.34 |
| Chain reorder | 64 | 2.482 +/- 0.244 | 1.071 +/- 0.025 | 2.32 |
| Chain reorder | 256 | 11.054 +/- 0.137 | 5.778 +/- 0.023 | 1.91 |
| Chain reorder | 1024 | 51.197 +/- 0.425 | 28.212 +/- 0.617 | 1.81 |
| Chain propagation | 64 | 2.079 +/- 0.042 | 0.794 +/- 0.065 | 2.62 |
| Chain propagation | 256 | 8.595 +/- 0.137 | 2.881 +/- 0.430 | 2.98 |
| Chain propagation | 1024 | 36.605 +/- 0.523 | 10.833 +/- 0.610 | 3.38 |
| Diamond toggle | 64 | 1.499 +/- 0.010 | 2.378 +/- 0.097 | 0.63 |
| Diamond toggle | 256 | 5.993 +/- 0.045 | 9.176 +/- 0.127 | 0.65 |
| Diamond toggle | 1024 | 25.104 +/- 0.812 | 40.354 +/- 1.372 | 0.62 |

Sizes are V for random insertions and k for adversaries. Ratios above 1 favor B;
ratios below 1 favor A. These are ratios of means, not uncertainty estimates.
All 165 registered per-run counter checks are supported on these data. The
largest random case favors B by 58.3x, while the largest diamond case favors A
by 1.61x. Full raw precision is retained in CSV; rounded table values do not
replace the data. No numerical time constants were predicted for these cases.
<!-- C3_TABLE_END -->

All figures are generated by `scripts/plot_c3.py`. Every caption below names
the raw input. SVGs embed the same provenance and axis descriptions.

![Random complete updates](results/figures/random_complete.svg)

Figure 1. Complete insertion time, including ordering and scheduling. Raw:
`results/raw/incr.csv`; script: `scripts/plot_c3.py`. Both axes are logarithmic.
Each point is the mean of five run means with sample-SD whiskers. B's smaller
local regions explain its advantage on these sampled rank-consistent insertions.

![Random ordering](results/figures/random_ordering.svg)

Figure 2. Ordering-only time for the same insertions. Raw:
`results/raw/incr.csv`; script: `scripts/plot_c3.py`. Both axes logarithmic;
five runs and SD. Edge checking/storage are included, scheduling is excluded.

![Random search region](results/figures/random_region.svg)

Figure 3. Mean B search visits per insertion, from `results/raw/incr.csv` via
`scripts/plot_c3.py`; logarithmic task-count axis, five runs and SD. This is a
search-visit metric rather than the exact number of vertices whose slots change.

![Static skew](results/figures/static_skew.svg)

Figure 4. Static ordering at fixed V,E. Raw: `results/raw/skew.csv`; script:
`scripts/plot_c3.py`; linear axes, five runs and SD. Heap Kahn performs extra
heap work; queue/DFS scans stay fixed as predicted but runtime varies with skew.
The study does not measure caches, so locality is a plausible explanation,
not a demonstrated cause of the timing variation.

![Chain reorder time](results/figures/chain_reorder_time.svg)

Figure 5. Chain reorder update times, from `results/raw/adversarial.csv` via
`scripts/plot_c3.py`; both axes logarithmic, five runs and SD. A large affected
region reduces B's random-workload advantage but does not force A to win.

![Chain reorder search](results/figures/chain_reorder_search.svg)

Figure 6. B search visits with the prior k+1 lower bound on the same axes. Raw:
`results/raw/adversarial.csv`; script: `scripts/plot_c3.py`; logarithmic k axis,
five runs and SD. The measured curve coincides with this lower bound.

![Chain reorder CP](results/figures/chain_reorder_cp.svg)

Figure 7. Chain reorder CP vertices per update, from `results/raw/adversarial.csv`
via `scripts/plot_c3.py`; logarithmic k axis, five runs and SD. A's predicted 2k
curve overlaps its measurements; B propagates only at the inserted satellite.

![Chain propagation time](results/figures/chain_propagate_time.svg)

Figure 8. Chain propagation update time. Raw: `results/raw/adversarial.csv`;
script: `scripts/plot_c3.py`; both axes logarithmic, five runs and SD. Full
chain propagation still leaves B with fewer CP vertices than A and only one
chain successor in its propagation frontier, limiting queue size.

![Chain propagation work](results/figures/chain_propagate_cp.svg)

Figure 9. Prior A=2k and B=k CP counts overlap measured curves. Raw:
`results/raw/adversarial.csv`; script: `scripts/plot_c3.py`; logarithmic k axis,
five runs and SD. Bounds involving log V do not mean every heap key update
traverses the heap height; operation counts do not determine time constants.

![Diamond update time](results/figures/diamond_toggle_time.svg)

Figure 10. Source-duration toggles through all diamonds. Raw:
`results/raw/adversarial.csv`; script: `scripts/plot_c3.py`; both axes logarithmic,
five runs and SD. Here B loses: both process every vertex and B pays for queue
and indexed-heap maintenance. This is the measured adversarial reversal; the
exponential number of valid orders does not cause exponential update time.

![Diamond propagation work](results/figures/diamond_toggle_cp.svg)

Figure 11. Both backends match the prior 3k+1 CP vertices per toggle. Raw:
`results/raw/adversarial.csv`; script: `scripts/plot_c3.py`; logarithmic k axis,
five runs and SD. All four curves overlap; zero counter variation makes SD zero.
The tabulated per-run checks are in `results/figures/prediction_checks.csv`.

## 12. Limitations and remaining final-checkpoint work

This C3 checkpoint does not implement a named Makefile-like parser or extend the
common CLI to ES/LS/slack/cycle-witness commands. The instructor's project
specification/evaluator format was not supplied, so compatibility with an
unknown hidden format cannot be certified. Durations/path sums must fit int64.
Current C3 sizes are first measurements, not million-vertex capacity evidence.
C3 does not freshly rerun historical fitted models; their numeric constants
are tied to their original measurement machine. No universal runtime ranking or
batch crossover is established by the new data. Future work should vary graph
density/size and measure cache behavior or controlled CPU frequency.

The repository contains existing derivation PDFs but this work does not certify
individual authorship or fidelity to the unavailable project-specific derivation
statements. REPORT.pdf, presentation slides, final-scale acceptance, an official
evaluator-format check, and human peer review belong to the final submission.
Repository privacy, instructor access and peer approvals require actual GitHub
account evidence; local test success is not evidence of those actions.

## 13. References

- A. B. Kahn, "Topological sorting of large networks", Communications of the ACM,
  5(11), 1962, pp. 558-562.
- D. J. Pearce and P. H. Kelly, "A dynamic topological sort algorithm for directed
  acyclic graphs", Journal of Experimental Algorithmics, 11, article 1.7, 2006.
- Cormen et al., Introduction to Algorithms, topological sorting and DAG paths.
- Supplied CS253_MA253_Submission_Guidelines.pdf, checkpoint table and figure,
  prediction, README and tool-declaration rules. This defines submission
  requirements; it is separate from the unavailable project-description document.
- [TOOLS.md](TOOLS.md), AI assistance and representative prompts.

## Historical calibration archive (pre-C3, retained)

The following prior analysis is preserved for provenance. Its Task 4/final
folders are historical data labels, not a claim that this C3 submission satisfies
the final checkpoint. Its coefficients and error rates apply to those data.

## Task 4 calibration

Metric 1 measures static ordering kernels or edge insertion with only ordering maintenance. Metric 2 times ordering and eager critical-path maintenance in the same operation, with an internal timestamp marking the phase boundary. Each fit uses the matching Task 4 timings. Update-phase models use the Metric 2 component times so comparisons add up within an operation. Task 4 used five consecutive seeds starting at 20260928. The static experiment measured five skews at 100,000 tasks and 400,000 edges. The incremental experiment replayed 1,000 insertions per seed at 1,000, 10,000, and 100,000 tasks. The timings include production counters and clock reads.

The [raw Task 4 measurements](results/task4/) are bundled. [The replay collector](bench/calibration_features.cpp) reconstructs the same graph and edge stream, validates the Task 4 Pearce–Kelly counters against production counter differences, and recovers heap occupancy, lookup degree, and propagation counters. A separate measured sweep crosses 2,000, 8,000 and 32,000 tasks with target `E/V` ratios of 1, 4 and 12, skew 0 and 1.5, and three seeds per cell. Task 4's fixed static size and density alone cannot separate vertex and edge coefficients.

[The fitter](bench/calibrate.py) uses nonnegative least squares, normalizes columns for numerical conditioning, and reports [full-precision coefficients and diagnostics](results/calibration/model.json). Static models each used 20 Task 4 rows and 54 sweep rows for training, then five Task 4 rows for validation. Update models each used 12,000 Task 4 rows and 2,160 sweep rows for training, then 3,000 Task 4 rows for validation. WAPE divides total absolute holdout error by total measured holdout time. Coefficients are machine-specific ns per indicated feature unit.

| Model | Individual coefficients in feature order | Holdout WAPE |
|---|---|---:|
| A static queue | intercept 0, `V` 26.590, `2E` 0.601 | 22.2% |
| A static heap | intercept 0, `V` 50.936, `2E` 0.436, `H` 0 | 14.5% |
| Static DFS | intercept 0, `V` 24.510, `E` 1.989 | 34.8% |
| A update ordering | intercept 0, `V` 0, `E` 0.865, `V log V` 3.288 | 2.7% |
| A scheduling | intercept 0, `V` 34.277, `E` 3.691 | 3.7% |
| B update ordering | intercept 866.925, `D` 50.703, `k` 0, `e` 36.899, `k log k` 0 | 31.6% |
| B scheduling | intercept 481.059, `P` 91.181, `S` 1.549, `P log P` 15.989, `U log V` 0 | 79.5% |
| B indexed-heap key update, controlled | intercept 5.690, levels traversed 3.446 | mean absolute error 9.458 ns |

A zero is a fitted boundary value. Covariation and unmeasured variation in locality and sift depth limit attribution. The B scheduling fit has high per-update error. It cannot separately resolve a coefficient for the upper-bound proxy `U log V`. The controlled heap fit exercises the production indexed heap in 49 batches of 400,000 alternating key increases/decreases through known depths 0 to 18. The intercept is the measured depth-zero mean. The slope fits the remaining cost across the measured depths. Mean cost grows from 31.8 ns at depth 12 to 89.7 ns at depth 18. The fitted slope averages across these depths. B's end-to-end phase uses varied depths and includes graph propagation.

## Original predictions and measured support

| Original | Revised prediction | Task 4 evidence |
|---|---|---|
| P1. Queue Kahn and DFS each scan `E` edges. Heap has `V` pushes and pops. | Production Kahn scans `2E`, DFS scans `E`, both visit `V`, and heap Kahn records `2V` combined heap operations. | **Revised prediction supported** in all 75 rows. The original Kahn edge-count prediction fails. The heap counter combines pushes and pops. |
| P2. Heap Kahn is slower than queue Kahn at every skew. | Extra heap work should increase runtime for this static workload. | **Supported** in all 25 paired runs. The separate comparison-count bound was untested. |
| P3. A vs B stays within 0.5×–2× and has the same growth rate. | Compare queue Kahn with static DFS at matched sizes. Compare production A with Pearce–Kelly separately. | **Partially supported.** Matched DFS/queue ratios range 0.790–1.467. Task 4's static comparison has one graph size. |
| P4. With fixed `V,E`, counts are flat and both static queue and DFS times decline with skew. | Counts are flat at fixed graph size. Runtime can vary with adjacency locality. | **Timing prediction fails.** Queue mean rises from 3.762 to 4.050 ms at the first skew step. DFS mean declines. The counter claim holds and cache misses were unmeasured. |
| P5. At most half of random insertions reorder, mean affected size grows sublinearly, and incremental maintenance wins. | The size and speed trends should hold on the sampled random DAG workload. | **Supported for the measured range.** Reorders were 18.56%, 24.18%, and 25.42%. Mean `k` was 3.480, 18.352, and 79.445, giving a log–log slope of 0.679. A/B mean ordering-only speedups were 69.4×, 189.0×, and 397.4×. Complete-update speedups were 77.6×, 206.0×, and 636.0×. |
| P6. The adversarial sequence makes recomputation cheaper. | The comparison depends on actual affected work, the initial order, and propagation. A worst-case bound is an envelope. | **Untested.** Task 4 used random rank-consistent insertions. |

### Revised per-update and batch predictions

For per-edge comparisons, sum the ordering and critical-path phase estimates for each backend. The conditional ordering-only and complete batch projections compare `m I` to `A(V,E) + b_E m`, with `I` the mean modeled B cost, `b_E` A's fitted marginal edge coefficient, and initial `E = 4V`. The threshold is `A(V,E)/(I-b_E)` when `I>b_E`. This treats edge ingestion as common and uses the A measured update phase as a full-recompute proxy. It assumes known acyclic batches, a stable mean affected-region cost, and deferrable queries. The measured holdout ratios below use partitioned Metric 2 timings. The predictions use the holdout graph and replayed work counters but do not use its timing measurements to fit coefficients.

| Tasks | Predicted order phase speedup | Measured holdout | Predicted complete speedup | Measured holdout | Batch threshold ordering | Batch threshold complete |
|---:|---:|---:|---:|---:|---:|---:|
| 1,000 | 23.3× | 90.9× | 33.7× | 85.8× | 23.3 | 33.7 |
| 10,000 | 109.3× | 130.1× | 174.8× | 170.5× | 109.3 | 174.9 |
| 100,000 | 375.4× | 332.5× | 654.5× | 579.4× | 375.4 | 654.7 |

The fits predict the observed winner at each size. The smallest case shows a substantial quantitative miss. The conditional batch threshold increases with size. Neither run measured batch ingestion followed by one recomputation.

## Reproduction

```sh
make integration-test
make bench
mkdir -p results/final
bin/bench --out results/final
python3 bench/summarize.py results/final

make -C bench calibration
mkdir -p results/calibration
bin/calibration_features results/task4 results/calibration
bin/calibration_features --heap results/calibration
python3 bench/calibrate.py results/calibration > results/calibration/model.json
```

The fit requires NumPy and SciPy. The bundled [calibration data](results/calibration/) permits reproducing the fit without rerunning timings. The [final audit](results/final/AUDIT.md) records the integration and repeated benchmark checks.
