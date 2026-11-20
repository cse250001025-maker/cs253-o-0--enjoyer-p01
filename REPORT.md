# Build ordering and critical paths

## C3 predictions before measurement

The new C3 experiment plan and finalized cost model are in
[docs/checkpoints/c3_predictions.md](docs/checkpoints/c3_predictions.md).
That file is committed before collecting the new `results/raw/` measurements.
It predicts exact propagation counts and a search lower bound, and specifies
sizes, repetitions, seeds and timing boundaries. The historical calibrated
models below remain labelled as fits rather than prior predictions.

> c2 checkpoint note: A/B/oracle acceptance is reproduced by `make c2`; see C2_STATUS.md. The original predicted-cost draft from tag c1 is preserved verbatim at [docs/checkpoints/c1_predicted_cost.md](docs/checkpoints/c1_predicted_cost.md). The historical calibration discussion below is separate from new c2 correctness evidence and is not relabeled as a prior prediction. Final report completeness remains later-checkpoint scope.

Structure A uses Kahn with a minimum-ID heap for production edge updates and recomputes its critical-path schedule. Structure B uses **Pearce–Kelly** for incremental topological ordering and propagates critical-path changes. Its static DFS initializer is also timed as an independent baseline.

[Analyst derivation D6](docs/derivations/D6_250004008.pdf) contains the revised derivation and the original prediction history in its appendix. The original sources remain in Git history at commit `b405bd5` (12 November 2026). The revised predictions follow Task 4. The seed 20260932 holdout was excluded from the numerical fits.

## Cost models

| Operation | Structure A | Structure B |
|---|---|---|
| Ordering for a fresh insertion | Heap Kahn scans all edges twice and pushes and pops each task once. Cost is `O(V + E + H)`, where `H` sums the log of the heap size at each push or pop. | With the order already valid, only graph checks and storage are needed. An order violation adds two bounded searches and sorts affected vertices and slots. Cost is `O(1 + D + k + e + k log k)`. |
| Eager scheduling for an accepted update | `Θ(V + E)` for the forward and backward passes, slack, and construction of a critical path. | `O(P + S + P log(1 + h) + U log(1 + V))`. A position-keyed min-heap processes each queued task once. A separate indexed max-heap updates exactly the `U` changed finish times. |
| Critical length and path queries | `O(1)` for the cached length, `O(L)` to copy the cached path. | `O(1)` to read the maintained maximum, `O(L)` to assemble the path from maintained predecessor links. |
| Top-k query | `O(V log V)` to sort. | `O(V log V)` to sort. |

`D` is the shorter of the source out-list and destination in-list before insertion. `k` and `e` are the vertices visited and adjacency entries scanned by Pearce–Kelly. `P` is the number of propagation pops, `S` the adjacency entries scanned by propagation, `h` its peak queue size, and `U` the number of changed earliest-finish values. `L` is the critical path length in vertices. A popped task refreshes its best predecessor even when its finish time is unchanged. On deletion or a shorter duration, the indexed heap can sift down. Its inverse map finds a task's heap slot in constant time and is repaired at every move. Each key change traverses at most the heap height and the heap uses `Θ(V)` space. B's latest-start and slack queries each run a separate `O(V + E)` pass.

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
