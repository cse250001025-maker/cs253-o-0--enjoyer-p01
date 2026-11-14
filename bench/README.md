# Atharva's module

C++17, standard library storage only. Run `make test` at the repository root.
It runs randomized/differential unit tests under ASan+UBSan with counters both
on and off, followed by runner/CSV smoke tests. `make timing` builds the
counter-free benchmark. `make sanitize` runs the sanitizers separately too.

## APIs

- `include/indexed_heap.hpp`: `bo::IndexedMaxHeap`, task-id -> int64 key.
  `push(id,key)`, `update(id,key)` (increase or decrease), `erase(id)`,
  `pop()` returning `{id,key}`, `top()`, `contains(id)`, `key(id)`.
  Highest key wins; smaller id breaks ties. Use duration as key for duration
  ranking or earliest finish as key for criticality ranking. Updates do not
  update a graph's durations automatically. Ids should be dense: the index map
  uses storage proportional to the largest id. Invalid operations throw.
- `bench/binary_heap.hpp`: generic comparator-based binary heap; Floyd build
  O(V), push/pop O(log V). Used by Kahn min-heap and reporting max-heaps.
- `bench/critical_path.hpp`: `critical_path(graph, topo_order)` validates the
  graph and order; returns `ok`, `error`, project duration, ES, EF, LS, slack,
  all critical tasks, and a deterministic representative source-to-sink path.
  Invalid input or int64 path-sum overflow returns `ok=false`. Results should
  only be used when `ok=true`. The unchecked entry point requires a validated
  graph/order, but still checks overflow.
- `top_k_critical(result,k)` ranks **all** tasks by EF descending, as required
  by INTERFACE.md. `top_k_bottlenecks(graph,result,k)` instead ranks only
  zero-slack tasks by duration. Both use a custom heap and break ties by id.

Critical-path passes take O(V+E) time and O(V) working storage; checked graph
validation additionally uses O(V+E) storage. Longest paths use topological
relaxation, not heap extraction or negated shortest paths. Zero durations,
empty/disconnected graphs, and multiple critical paths are supported. Heap
updates alone do not maintain longest paths after dependency changes: call
critical_path again with the newly maintained valid order.

## Measurement

`bin/bench --exp all --n 100000 --sizes 1000,10000,100000 --reps 5
--inserts 1000 --seed 7 --out /tmp/build-bench` (one shell command).
CSV records seed, backend, counter mode and operation counts. Warm-up is
excluded from counters. Validation occurs outside measured regions, including
validation of the incremental order after every insertion. This additional
work can warm caches; timings measure kernels, not end-to-end application
latency. Full recomputation is timed every insertion by default.

`BENCH_NO_COUNTERS` removes instrumentation. Indexed heaps also count pushes,
pops, updates, explicit removals and comparisons in `bench::global()`; these
are available for custom measurements but are not extra columns in the
existing skew/insertion CSV schemas. Invariant checks do not change counters.

## Integration status

The repository's shared `types.hpp`/`graph.hpp` currently have compilation
errors, and real Structure A/B modules are absent. This module therefore uses
`bench::Graph`; no working application integration is claimed. Teammates can
use the heap independently. Connect their implementations through
`bench/backend.hpp` before using measurements in the project report. All
current benchmark rows remain explicitly tagged `standin`.

The team's README assigns Atharva the cost-model derivation D5; the assignment
excerpt calls that D6. The existing `docs/derivations/D5_250004008.tex` follows
the team naming. Confirm numbering with the team before submission; its
predictions remain unmeasured and no empirical results were fabricated.
