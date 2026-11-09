# Predicted Cost Models: Build Ordering and Critical Paths

## 1. Model and assumptions

Build tasks are vertices in a directed acyclic graph (DAG). An edge `u -> v` means that task `u` must finish before task `v` starts. Each task has a nonnegative execution duration. The models below assume adjacency lists and constant-time vertex/edge access unless a heap operation is stated.

### Parameters

| Parameter  | Meaning                                                       |
| ---------- | ------------------------------------------------------------- |
| `V`        | Number of build targets/tasks (vertices).                     |
| `E`        | Number of build dependencies (directed edges).                |
| `w(v)`     | Execution/build duration of task `v`.                         |
| `delta_V`  | Number of vertices in the affected subgraph for an update.    |
| `delta_E`  | Number of edges in the affected subgraph for an update.       |
| `d_out(v)` | Out-degree of `v`: number of tasks directly dependent on `v`. |
| `d_in(v)`  | In-degree of `v`: number of direct prerequisites of `v`.      |
| `K`        | Number of dependency updates in a batch.                      |

For any directed graph, `sum(d_out(v)) = sum(d_in(v)) = E`. The values `delta_V` and `delta_E` describe the region actually examined or recomputed by an incremental update; they need not include the whole graph.

Analysis assumes the graph is a DAG after each accepted update. A cycle-producing insertion is rejected, and its detection work is included in the incremental search cost.

## 2. Structure A: Static ordering and critical-path recomputation

Structure A recomputes a topological ordering and recalculates critical-path values from scratch whenever a dependency changes.

### Topological sort

Kahn's algorithm processes each vertex once and scans each adjacency list once. DFS-based topological sorting has the same asymptotic bound.

```text
T_topo(V, E) = c1 * V + c2 * E = Theta(V + E)
```

Here, `c1` accounts primarily for vertex initialization and queue/stack operations. `c2` accounts for adjacency-list scans and in-degree updates.

### Critical-path analysis

Given a topological order, a dynamic-programming pass computes earliest start and finish times by relaxing each edge once. This takes linear time. If an implementation additionally uses a priority queue or max-heap to select or report critical nodes, the heap work adds `O(V * log(V))`:

```text
T_critical(V, E) = c3 * V + c4 * E + c5 * V * log(V)
```

For a plain DAG longest-path dynamic program without heap operations, `c5 = 0` and the critical-path calculation is `Theta(V + E)`. The heap term is implementation-dependent; it is not required by the dynamic program.

### Batch of K updates

If the graph has approximately the same size after each update and both analyses are run from scratch after every update, the predicted total is:

```text
T_static_total(K, V, E) =
    K * (T_topo(V, E) + T_critical(V, E))
```

When graph size changes materially during the batch, use the more precise sum:

```text
sum over i = 1..K of:
    T_topo(V_i, E_i) + T_critical(V_i, E_i)
```

## 3. Structure B: Incremental topological order

Structure B maintains a valid order using the Pearce-Kelly approach when dependencies are inserted. Let `ord(x)` be the current position of vertex `x`.

### Insertion that respects the current order

For an inserted edge `(u, v)`, if `ord(u) < ord(v)`, the existing order remains valid. After checking endpoints and whether the edge already exists, topological-order maintenance requires no search or reorder:

```text
T_inc_no_change = c6 = O(1)
```

This excludes any separately required critical-path update.

### Insertion that violates the current order

If `ord(u) > ord(v)`, the algorithm searches a bounded region between the endpoints. It checks for a cycle and, if the insertion is valid, reorders the affected vertices:

```text
T_inc_update(delta_V, delta_E) =
    c7 * delta_V + c8 * delta_E + c9 * delta_V * log(delta_V)
```

The first two terms model the bounded graph search. The last models an implementation that uses comparison-based sorting or heap work while reordering. If reordering is implemented without such a structure, that term may be omitted. In the worst case the affected region is the whole graph, so the update can approach or exceed a static pass because of incremental bookkeeping constants.

### Incremental critical-path update

After a dependency change, critical-path values may need to be propagated through affected tasks. A localized update is modeled as:

```text
T_critical_inc(delta_V) = c10 * delta_V
```

This linear model assumes each affected task is processed a bounded number of times and its relevant incident edges are accounted for. If the implementation must rescan all incident edges of affected tasks, a more explicit bound is `O(delta_V + delta_E)`. The affected region can extend beyond the vertices whose order changes, since changed predecessor finish times may propagate to downstream tasks.

For an order-violating insertion, the combined incremental cost is:

```text
T_inc_total =
    T_inc_update(delta_V, delta_E) + T_critical_inc(delta_V)
```

For an insertion that respects the order, replace `T_inc_update` with `c6`.

### Deletions

Pearce-Kelly is an insertion-oriented topological-order maintenance method. Deleting an existing edge does not invalidate a previously valid topological order, so the order can be retained without recomputation. The edge removal itself is constant time when the graph representation supports constant-time removal; otherwise, its cost depends on the adjacency-list lookup.

Critical-path values may still change after a deletion and must be updated for affected downstream tasks. The insertion bounds above should not be presented as a deletion bound for critical-path maintenance.

For a batch with insertions and deletions, sum the applicable per-update costs. For `K` similarly sized, order-violating insertions, for example:

```text
sum over i = 1..K of:
    T_inc_update(delta_V_i, delta_E_i) + T_critical_inc(delta_V_i)
```

## 4. Crossover prediction

The crossover is determined by comparing per-update work, including critical-path maintenance:

```text
T_static_update = T_topo(V, E) + T_critical(V, E)

T_incremental_update =
    T_inc_update(delta_V, delta_E) + T_critical_inc(delta_V)
```

Ignoring constant factors and the optional heap term, incremental maintenance is expected to be faster when the affected subgraph is small compared with the whole graph:

```text
delta_V + delta_E << V + E
```

Its rough speedup is:

```text
(V + E) / (delta_V + delta_E)
```

This estimate is subject to search/reordering overhead and the cost of critical-path propagation.

```text
Execution time
      ^
      |  Static recomputation: approximately O(V + E)
      |  /
      |  /       Incremental update: approximately
      | /        O(delta_V + delta_E), plus reordering/propagation
      |/     ___/
      +--------------------------------------------> Affected subgraph size
                            (delta_V + delta_E)
```

### Predictions

1. **Local updates:** When the graph is sparse or an update affects only a small region, Pearce-Kelly maintenance should outperform static recomputation. The advantage grows as the affected subgraph shrinks relative to the full graph.
2. **Large or adversarial updates:** An insertion may force a search and reorder across a large portion of the current order (`delta_V` is close to `V`). Incremental bookkeeping can then erase the benefit and may make the update slower than a simple static Kahn pass. Whether it is slower, and by how much, depends on constants, data structures, and memory behavior; a particular reallocation penalty is not implied by the asymptotic model.
3. **Critical-path sensitivity:** A small topological reorder does not guarantee a small critical-path update. If changed finish times propagate far downstream, `delta_V` for critical-path maintenance may be larger than the set of reordered vertices, reducing the incremental advantage.
