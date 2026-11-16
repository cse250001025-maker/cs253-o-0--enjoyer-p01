> Current engineering correction: the material below is an unfinished historical model, not verified performance results. The legacy bench/backend.hpp is still stand-in and must not supply report data. The new bin/real_updates calls actual A/B adapters; scripts/run_all.sh collects smoke data only under results/smoke. Counters remain enabled, so these are not counter-free timings. No prior-prediction/model-freeze claim is made.
>
> Actual costs: A uses custom-heap Kahn (O(E+V log V)) and full scheduling passes; B criticalLen scans EF in O(V), criticalPath costs O(V+L), and both top-k methods sort in O(V log V). The indexed-max-heap/c13 claims below are unimplemented historical assumptions and must be replaced before final analysis. Shared production CP engine claims also require revision: A and B currently maintain their own scheduling logic. Final report/template, calibrated predictions, larger declared experiments and owner-reviewed derivations remain unfinished.

# Predicted Cost Models: Build Ordering and Critical Paths

## 1. Model and assumptions

Build tasks are vertices in a directed acyclic graph (DAG). An edge `u -> v` means that task `u` must finish before task `v` starts. Each task has a nonnegative duration `w(v)`. The graph is stored as adjacency lists in both directions (`out(v)` and `in(v)`), shared by both structures (`DiGraph`, see `INTERFACE.md`).

Cost model conventions:

- Every time is written as a sum of terms with unknown machine constants `c_i`. The constants are fitted from measurements later; they are never chosen to make a prediction fit.
- Vertex access, `ef(v)` access and `ord(v)` access are constant time. Edge existence and removal are **not** constant time: they scan an adjacency list (see the degree terms below).
- Logarithms are base 2.
- A cycle-producing insertion is rejected and changes nothing; the work done to detect the cycle is counted.
- Query costs are listed separately in section 5 and are not part of the per-update costs.

### Parameters

| Parameter             | Meaning                                                                                                                                                                                                                      |
| --------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --- | --- | --- | ---------------------------------------------------- |
| `V`, `E`              | Number of tasks and dependencies in the whole graph.                                                                                                                                                                         |
| `w(v)`                | Duration of task `v`.                                                                                                                                                                                                        |
| `ef(v)`               | Earliest finish time: `w(v) + max(0, max over predecessors p of ef(p))`.                                                                                                                                                     |
| `d_out(v)`, `d_in(v)` | Out-degree and in-degree. `sum d_out = sum d_in = E`.                                                                                                                                                                        |
| `ord(x)`              | Position of `x` in the maintained topological order (Structure B).                                                                                                                                                           |
| `F`, `Bk`             | For an order-violating insertion `(u, v)` (`ord(u) > ord(v)`): the forward set (vertices reached from `v` with `ord <= ord(u)`) and the backward set (vertices that reach `u` with `ord >= ord(v)`) visited by Pearce-Kelly. |
| `delta_V`             | `                                                                                                                                                                                                                            | F   | +   | Bk  | `: vertices visited by the topological-order search. |
| `delta_E`             | Edges scanned by that search (out-edges of `F`, in-edges of `Bk`).                                                                                                                                                           |
| `sigma_V`             | Vertices processed (popped) by critical-path propagation after an update.                                                                                                                                                    |
| `sigma_E`             | In-edges and out-edges scanned while processing those vertices.                                                                                                                                                              |
| `L`                   | Number of vertices on the reported critical path.                                                                                                                                                                            |
| `K`                   | Number of updates in a batch.                                                                                                                                                                                                |

`delta_*` describe the order-maintenance region and `sigma_*` the critical-path region. They are different sets: a small reorder can still change finish times far downstream, and an insertion that respects the order has `delta_V = 0` but may still have a large `sigma_V`. These four quantities map to the counters `vertices_visited`, `edges_scanned` and `cp_vertices_updated` of `INTERFACE.md` section 7, so they can be measured and compared with the model.

Two terms appear in every insertion, for both structures:

```text
T_dup(u, v) = c0 * min(d_out(u), d_in(v))        (duplicate-edge check)
T_rem(u, v) = c0' * (d_out(u) + d_in(v))         (edge removal, swap-and-pop)
```

## 2. Structure A: static recomputation

Structure A recomputes the topological order and the critical-path values from scratch. Design decisions that the model depends on.

- An accepted or rejected edge insertion and every edge deletion trigger a full Kahn pass, and every accepted insertion or deletion also triggers a full critical-path pass.
- A duration change leaves the order valid, so it triggers only the critical-path pass.
- Adding an isolated task is `O(1)` amortised (it is appended to the order with `ef = w`).
- Structure A uses the plain dynamic-programming critical path with **no heap**.

Note on fairness: after a deletion the old order is still valid, so recomputing it is unnecessary work. Structure A is deliberately the naive baseline "recompute everything", and the report must say so when it presents deletion results.

### Topological sort

Kahn's algorithm visits each vertex once and scans each out-list once. DFS-based sorting has the same bound.

```text
T_topo(V, E) = c1 * V + c2 * E = Theta(V + E)
```

### Critical-path analysis

Given a topological order, one pass over the vertices computes `ef(v)` by scanning the in-edges of each vertex, stores the best predecessor, and records the maximum.

```text
T_critical(V, E) = c3 * V + c4 * E = Theta(V + E)
```

### Per-update cost

```text
edge insertion, accepted : T_dup + T_topo + T_critical
edge insertion, rejected : T_dup + (at most) T_topo          (Kahn stops short, then rollback is O(1))
edge deletion            : T_rem + T_topo + T_critical
duration change          : T_critical
```

### Batch of K updates

When the graph keeps roughly the same size:

```text
T_static_total = K_ins_ok * (T_dup + T_topo + T_critical)
               + K_ins_rej * (T_dup + T_topo)
               + K_del * (T_rem + T_topo + T_critical)
               + K_dur * T_critical
```

When the size changes materially, sum the per-update costs with the actual `V_i`, `E_i`.

## 3. Structure B: incremental order and incremental critical path

Structure B maintains `ord` with the Pearce-Kelly algorithm and maintains `ef` incrementally. It uses two heaps (both our own `BinaryHeap`):

1. a **min-heap keyed by `ord`** to propagate changed `ef` values in topological order, so each vertex is processed once per update;
2. an **indexed max-heap keyed by `ef(v)`** over all `V` vertices, with an update-key operation, so that `critical_length()` is the top of the heap and `top_k_critical` can be answered without scanning every vertex.

### Insertion that respects the order

If `ord(u) < ord(v)` the order stays valid and no search is needed:

```text
T_order_ok = T_dup + c6                                            (c6 = O(1))
```

### Insertion that violates the order

If `ord(u) > ord(v)`, Pearce-Kelly searches forward from `v` and backward from `u` inside the affected window. If `u` is reached from `v`, the insertion is rejected as a cycle. Otherwise the two sets are sorted by old position and reassigned to their pooled positions.

```text
T_order_viol(delta_V, delta_E) = T_dup + c7 * delta_V + c8 * delta_E + c9 * delta_V * log(delta_V)
```

A rejected (cycle) insertion costs at most the two search terms and no reordering, and changes nothing.

### Critical-path propagation

After any accepted update, propagation is seeded at the vertex whose `ef` may change: the head `v` of an inserted or deleted edge, or the vertex whose duration changed. Pop the smallest `ord`, recompute `ef(x) = w(x) + max(0, max over in-neighbours)`, and if it changed, update the max-heap and push the out-neighbours. Because vertices leave in topological order, each is processed at most once.

```text
T_critical_inc(sigma_V, sigma_E) =
      c10 * sigma_V + c11 * sigma_E               (recomputing ef, scanning incident edges)
    + c12 * sigma_V * log(sigma_V)                (propagation min-heap)
    + c13 * sigma_V * log(V)                      (update-key on the max-heap of all V vertices)
```

The last term is an upper bound: only vertices whose `ef` actually changed update the max-heap. It uses `log(V)` and not `log(sigma_V)` because that heap holds every vertex.

### Per-update cost

```text
insertion, order respected : T_order_ok + T_critical_inc
insertion, order violated  : T_order_viol + T_critical_inc
insertion, rejected        : T_dup + c7 * delta_V + c8 * delta_E
edge deletion              : T_rem + T_critical_inc          (the old order stays valid, no reorder)
duration change            : T_critical_inc
add isolated task          : O(log V) (one insertion into the max-heap)
```

After a deletion, finish times can only decrease, and a vertex's new value needs all its in-neighbours, so `sigma_E` counts in-edges as well as out-edges. The insertion bounds must not be quoted as a deletion bound.

### Batch of K updates

```text
T_inc_total = sum over the K updates of the matching per-update cost above
```

## 4. Crossover prediction

For one update, incremental maintenance wins when

```text
T_incremental < T_static, that is

  c7*delta_V + c8*delta_E + c9*delta_V*log(delta_V)
+ c10*sigma_V + c11*sigma_E + c12*sigma_V*log(sigma_V) + c13*sigma_V*log(V)
  <  (c1 + c3) * V + (c2 + c4) * E
```

(the common `T_dup` or `T_rem` term appears on both sides and cancels). Ignoring constants and logarithms this reads `delta + sigma << V + E`, and the rough speedup is

```text
speedup ~ (V + E) / (delta_V + delta_E + sigma_V + sigma_E)
```

The cost of static recomputation does not depend on how large the affected region is, while the incremental cost grows with it, so the two curves cross:

```text
cost
  ^
  |  ------------------------------  Static recomputation: about (c1+c3)V + (c2+c4)E,
  |                         /        flat in the affected size
  |                       /
  |                     /   <- Incremental: grows with delta + sigma
  |        _____------/
  |  _---""            crossover
  +----------------------------------------------> affected size (delta + sigma)
```

The incremental curve starts above zero because of fixed bookkeeping (heap setup, duplicate check) and has an `n log n` term, so it may bend upward and cross the static line before the affected region equals the whole graph.

## 5. Query costs (not included in the per-update costs above)

| Query                | Structure A                                    | Structure B                                                   |
| -------------------- | ---------------------------------------------- | ------------------------------------------------------------- |
| `critical_length()`  | `O(1)` (maximum stored by the pass)            | `O(1)` (top of the max-heap)                                  |
| `earliest_finish(v)` | `O(1)`                                         | `O(1)`                                                        |
| `topo_order()`       | `O(V)` (copy)                                  | `O(V)` (copy, built from `ord`)                               |
| `critical_path()`    | `O(L)` (walk back through stored predecessors) | `O(L)`                                                        |
| `top_k_critical(k)`  | `O(V log k)`                                   | `O(k log V)` (pop `k` from a copy of the heap, or equivalent) |
