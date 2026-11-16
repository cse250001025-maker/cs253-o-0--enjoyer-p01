# Worker 2 integration notes

These notes describe the staged A/B changes in `non_git`, not changes to the original Project repository.

## Production entry points

- `StructureA` remains header-defined; `struct_a.cpp` retains its single factory.
- `StructureA()` defaults to the min-heap Kahn variant. `StructureA(KahnMode::Queue)` selects FIFO Kahn.
- `StructureA(const DiGraph&, KahnMode)` loads a complete static DAG in one pass; use this instead of 100,000 individual recomputing additions.
- `kahn_queue` and `kahn_heap` in `src/structA/kahn.hpp` take a const DiGraph, output order/cycle vectors and caller-owned Counters. They report a closed simple cycle on failure, including when Kahn's residual contains non-cycle tail vertices.
- `dfs_order` in `src/structB/struct_b.hpp`, implemented in `dfs.cpp`, exposes the actual iterative DFS kernel used by IncrementalTopo. No benchmark stand-in is needed.
- `StructureB` is now public in `src/structB/structure_b_graph.hpp`; `build_graph.cpp` keeps the existing single factory. It also accepts a complete initial DAG.

## Behavior changes

- A/B `reset()` clears counters only. To get an empty graph construct a fresh instance. Worker 3 must migrate existing tests and oracle semantics together.
- A completes full forward/backward critical-path passes during successful updates. Duration-only changes do not rerun Kahn; edge deletion does, retaining lexicographic ordering in heap mode.
- B completes earliest-finish propagation during updates, processing affected vertices by topological position using the custom production heap. It handles decreases/deletions and repairs predecessor pointers even when deleting a tied maximum leaves EF unchanged.
- Earliest-start, latest-start and slack are exposed on both concrete classes as `earliestStart(v)`, `latestStart(v)`, `slack(v)`; invalid ids return -1. `lastCycleVertices()` returns a closed simple cycle after a cyclic insertion, including its proposed closing edge. A retains the old formatted `lastCycle()` for compatibility.
- These extra queries are not yet virtual methods on BuildGraph. Worker 1 owns that shared interface and the Makefile-like/interactive application integration. No app completion is claimed here.
- B's initial DP relaxes outgoing edges in topological order. Incremental updates re-relax predecessor EF values in topological order, then schedule successors only when EF changes. No path recursion or negated-weight shortest paths are used.

## Costs and measurement boundaries

- Queue Kahn: O(V+E); heap Kahn: O(E+V log V). Full A scheduling: O(V+E).
- B's existing Pearce-Kelly order algorithm is retained. Propagation scans affected incoming edges and changed outgoing edges with a heap of pending affected vertices. Epoch stamps avoid an O(V) clear on each update.
- A critical length is cached O(1); B critical length scans EF in O(V). There is no global indexed max-heap. B critical path costs O(V+L) to select an endpoint and follow predecessors; A copies its cached path in O(L).
- Top-k currently sorts all vertices: O(V log V), not O(k log V).
- B latest-start/slack queries rebuild latest times in O(V+E) after a successful mutation and then use the cache. A already maintains these values. They are explicitly query work, excluded from cumulative update counters; report this distinction when measuring full scheduling applications.
- Graph weights/path sums must fit signed 64-bit arithmetic, matching the existing code's numeric assumption. A shared overflow/status policy remains an architect decision.
- Validation queries do not increment update counters. The inherited shared graph invariant checker is not guaranteed linear time at high degree; do not include it in timed update intervals.

## Verification and remaining integration

Run `make -f tests/worker2.mk worker2-test` from the staged repository root. The external `run_worker2_checks.py` also runs existing B/oracle unit tests and application quick-start cases, with separate sanitizer options.

The focused tests cover queue versus lexicographic heap output, actual simple cycles, rollback, ES/EF/LS/slack, zero durations, 64-bit weights, tied predecessor deletion, counter-only reset, random updates, 100,000-target chains, and large reorders. They remain active under NDEBUG.

Root `make integration-test` still runs the old test that uses reset as graph clearing. A separate proposed W3 test migration patch is supplied under the handoff directory. The full million-operation differential harness, shrinker and oracle reset migration remain Worker 3's work. Root build wiring for the new focused test remains Worker 1's work; use the standalone target meanwhile.

The supplied official project text assigns D5 to the Adversary and D6 to the Analyst; current README/guide material maps those roles differently. Resolve this with the relevant humans before packaging derivations.
