> Worker 2 import update (16 November 2026): actual A/B/oracle now link by default. A/B reset is counters-only; oracle reset still clears graph and remains a migration dependency. A scheduling is eager; B propagates EF incrementally. Current canonical query spelling is earliestFinish(), with earliest_finish() forwarding for compatibility. name() returns const char*. B criticalLen is O(V), criticalPath O(V+L); both top-k methods sort in O(V log V). Concrete ES/LS/slack/cycle accessors exist in A/B, but the common API/text protocol does not expose new commands. These facts supersede older missing-adapter/lazy-A/API-mismatch statements below. See handoffs/WORKER2_IMPORT.md.

# Common interface and invariants

Project 01: Build ordering and Critical Paths. Team O(0) Enjoyers.

## 1. Conventions

| Item                 | Decision                                                                                                                                                                                           |
| -------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Language / standard  | C++17                                                                                                                                                                                              |
| Namespace            | `bo`                                                                                                                                                                                               |
| Headers              | `include/` (shared by every module)                                                                                                                                                                |
| Vertex id (`NodeId`) | `int32_t`, dense, `0 .. V-1`, assigned in the order tasks are added                                                                                                                                |
| Duration (`Weight`)  | `int64_t`, nonnegative (zero okay)                                                                                                                                                                 |
| External names       | The application layer (`app/`) maps any external task names to dense ids. Structures only ever see dense ids.                                                                                      |
| Library containers   | `std::vector` and `std::string` may be used as plain storage. No library heap, priority queue, ordered set or graph library may stand in for a structure under study (heap: our own `BinaryHeap`). |

## 2. Data model

A build is a directed acyclic graph (DAG) with a duration on every vertex.

- An edge `u -> v` means task `u` must finish before task `v` starts.
- Self-loops and duplicate edges are never allowed.
- The graph is acyclic after every accepted operation. An operation that would create a cycle is rejected and changes nothing.

Critical-path definitions (vertex-weighted longest path):

```text
ef(v)            = w(v) + max(0, max over predecessors p of ef(p))     (earliest finish)
critical_length  = max over all v of ef(v)                             (0 for an empty graph)
critical path    = a path v1 -> ... -> vk with ef(v1) = w(v1),
                   ef(v(i+1)) = ef(v(i)) + w(v(i+1)),  ef(vk) = critical_length
```

Several critical paths and several valid topological orders can exist. See section 6 for how that is handled.

## 3. Operation semantics

The oracle (`oracle/`) implements the same `BuildGraph` interface, so the differential test can drive A, B and the oracle with the same operation sequence. The oracle must not include any code from `src/`.

Checks are made in the order listed. The first failing check decides the status, and a non-`Ok` status leaves the structure observably unchanged (counters may still increase).

| Operation           | Checks in order                                                                                                                 | Effect on success                                                          |
| ------------------- | ------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| `add_task(w)`       | `w < 0` returns -1                                                                                                              | New vertex with id `V`, no edges, `ef = w`                                 |
| `add_edge(u,v)`     | 1. `u` or `v` not in `[0,V)`: `Invalid`. 2. `u == v`: `Cycle`. 3. edge exists: `Duplicate`. 4. `v` already reaches `u`: `Cycle` | Edge stored, order and critical path updated                               |
| `remove_edge(u,v)`  | `u` or `v` out of range, or edge absent: `Invalid`                                                                              | Edge removed, critical path updated; a valid topological order stays valid |
| `set_duration(v,w)` | `v` out of range or `w < 0`: `Invalid`                                                                                          | Weight changed, critical path updated                                      |

Precedence matters. For example `add_edge(3,3)` is `Cycle`, not `Duplicate` or `Invalid`, so A, B and the oracle must agree on it.

Structure A rolls back a rejected insertion after its Kahn run detects a cycle. Structure B tests for a cycle before mutating anything.

## 4. Query semantics

- All queries reflect the state after the most recent accepted update.
- `topo_order()` returns a permutation of `0..V-1`.
- `critical_path()` returns an empty vector for an empty graph.
- `top_k_critical(k)` returns `min(k, V)` vertices sorted by `ef` descending; ties may be in any order, so the test compares the multiset of `ef` values, not the ids.

## 5. Determinism and what tests compare

Because several answers can be correct, the differential test never compares orders or paths literally.

| Quantity                         | Comparison against the oracle                    |
| -------------------------------- | ------------------------------------------------ |
| Status of every update           | Exact equality                                   |
| `num_tasks`, `num_edges`         | Exact equality                                   |
| `earliest_finish(v)` for every v | Exact equality (value is unique)                 |
| `critical_length()`              | Exact equality                                   |
| `topo_order()`                   | Validity check (invariants T1, T2), not equality |
| `critical_path()`                | Validity check (invariants C3, C4), not equality |
| `top_k_critical(k)`              | Equal multiset of `ef` values                    |

Determinism: given the same operation sequence, a structure produces the same outputs on every run (no unseeded randomness, no dependence on pointer values or hash order).

## 6. Counters (used by `bench/`)

Counters are cumulative; the benchmark harness records the difference around each operation.

| Counter               | Meaning                                                                                        | Model symbol                          |
| --------------------- | ---------------------------------------------------------------------------------------------- | ------------------------------------- |
| `vertices_visited`    | vertices dequeued or visited by a topological search, cycle check or critical-path propagation | `delta_V`                             |
| `edges_scanned`       | adjacency entries examined by those same steps                                                 | `delta_E`                             |
| `vertices_reordered`  | vertices whose topological position changed (A: V per recomputation)                           | affected set of Structure B           |
| `cp_vertices_updated` | vertices whose `ef` was recomputed                                                             | `delta_V` of the critical-path update |
| `heap_ops`            | pushes, pops and key updates on `BinaryHeap`                                                   | heap terms in the model               |

## 7. Structural invariants

Each invariant has an id, so reports, bug logs and checkers can refer to it. `check_invariants` in each structure and the validators in `tests/` test all of them.

### Graph (checked for every structure)

| Id  | Invariant                                                               |
| --- | ----------------------------------------------------------------------- |
| G1  | For every vertex `v`, `u` is in `out(v)` exactly when `v` is in `in(u)` |
| G2  | No self-loops and no duplicate edges                                    |
| G3  | `sum d_out = sum d_in = E` and equals `num_edges()`                     |
| G4  | Every weight is nonnegative                                             |
| G5  | The graph is acyclic                                                    |

### Topological order

| Id  | Invariant                                                                                                   | Applies to |
| --- | ----------------------------------------------------------------------------------------------------------- | ---------- |
| T1  | `topo_order()` is a permutation of `0..V-1`                                                                 | A, B       |
| T2  | For every edge `u -> v`, `u` appears before `v`                                                             | A, B       |
| T3  | `pos` and `order` are inverse bijections: `order[pos[v]] = v`                                               | B          |
| T4  | After every accepted update, T2 holds for the maintained `pos`; after a rejected update, `pos` is unchanged | B          |
| T5  | A rejected insertion leaves graph and order exactly as before                                               | A, B       |

### Critical path

| Id  | Invariant                                                                                                                                                   |
| --- | ----------------------------------------------------------------------------------------------------------------------------------------------------------- |
| C1  | For every `v`: `ef(v) = w(v) + max(0, max over in-neighbours of ef)`                                                                                        |
| C2  | `critical_length() = max over v of ef(v)`, and 0 for an empty graph                                                                                         |
| C3  | The path returned by `critical_path()` follows existing edges, starts at a vertex with no tighter predecessor and satisfies `ef(next) = ef(prev) + w(next)` |
| C4  | The sum of the weights on the returned path equals `critical_length()`                                                                                      |

### Heap (Analyst)

| Id  | Invariant                                                                                |
| --- | ---------------------------------------------------------------------------------------- |
| H1  | Heap order: every node's key is not smaller (max-heap) than its children's               |
| H2  | Index map: `index_of[id]` points at the heap slot holding `id`, for every id in the heap |
| H3  | `size()` equals the number of pushes minus pops and removals                             |

## 8. Ownership of shared components

| Component                                               | File(s)                                             | Owner    | Used by                        |
| ------------------------------------------------------- | --------------------------------------------------- | -------- | ------------------------------ |
| Types, `DiGraph`, `BuildGraph`                          | `include/types.hpp`, `graph.hpp`, `buildGraph.hpp` | Darshik  | everyone                       |
| Structure A                                             | `src/structA/`                                      | Veer     | app, tests, bench              |
| Structure B                                             | `src/structB/`                                      | Kedar    | app, tests, bench              |
| `BinaryHeap` (indexed max-heap and plain heap, our own) | `include/binary_heap.hpp`                           | Atharva  | critical path, B, bench        |
| Critical-path engine (full and incremental)             | `include/critical_path.hpp`, `src/critical/`        | Atharva  | A (full pass), B (incremental) |
| Oracle                                                  | `oracle/`                                           | Harshil  | tests                          |
| Evaluation binary `run_ops`                             | `app/`                                              | Darshik  | hidden tests                   |
| Benchmark harness                                       | `bench/`                                            | Atharva  | scripts                        |
| Adversarial generators                                  | `adversary/`                                        | Abhishek | bench, scripts                 |

Target design: reuse shared graph/CP helpers where appropriate. Current A has local CP passes; B has no BuildGraph adapter. Shared-engine integration is pending and must not be claimed as implemented.

## 9. Evaluation I/O (provisional)

The instructor will publish the required format for Project 01. Until then `app/` implements the following text protocol, one command per line, and the parser is isolated so it can be replaced.

```text
T <w>            add task (id = next integer, from 0)       -> OK | BAD
E <u> <v>        add edge u -> v                           -> OK | DUP | CYCLE | BAD
D <u> <v>        delete edge u -> v                        -> OK | BAD
W <v> <w>        set duration of v                         -> OK | BAD
Q LEN            critical-path length                      -> LEN <x>
Q PATH           one critical path                         -> PATH <v1> <v2> ...
Q ORDER          one topological order                     -> ORDER <v1> <v2> ...
```

Invocation: `./bin/run_ops --structure A|B < ops.txt > out.txt`

Example (`T 3`, `T 2`, `T 4`, `E 0 1`, `E 1 2`, `E 2 0`, `Q LEN`) produces `OK OK OK OK OK CYCLE LEN 9`, one item per line.

## 10. Implemented W1 protocol and integration corrections

This section supersedes outdated naming/build claims above. Canonical API is include/buildGraph.hpp: addTask, addEdge, removeEdge, setDuration, noTasks, noEdges, topo_order, earliest_finish, criticalLen, criticalPath, top_k_critical, counters, reset and checkInvariants. Factories return unique_ptr<BuildGraph>: make_structA, make_structB, make_oracle. Existing char* name() is retained for ABI compatibility; callers must not modify it.

Counters are uint64_t: v_visited maps to vertices_visited; edge_scan to edges_scanned; v_reordered to vertices_reordered; cp_v_updated to cp_vertices_updated; heap_ops retains its name. These are aggregate counts, not independent topology/CP regions.

Target reset is counters-only and preserves graph/order/queries. **A and oracle have not yet migrated**; use new factories when empty graphs are required. Target A update includes full recomputation and B includes incremental EF propagation; current A is partly lazy and B adapter is absent. A top-k currently copies/sorts V ids, O(V log V). B criticalLen target is O(V) over maintained EF, not an unimplemented O(1) heap. Path sums must fit int64; overflow policy remains pending backend implementation.

Additional implemented queries: Q EF <id> -> EF <weight> or BAD; Q TOPK <k> -> TOPK followed by up to k ids; Q CHECK -> CHECK OK or CHECK FAIL <reason>. Negative k is BAD in the text protocol. IDs/k must fit int32 and weights int64. Extra tokens, invalid numbers and narrowing overflow are rejected before mutation. Decimal syntax accepts a minus for signed inputs; a leading plus is rejected. Blank/comment lines produce no output; # starts a comment.

Invocation: bin/run_ops --structure A|B|oracle [--check] [--counters]. Default build links A only. Other selectors return usage exit 2 until enabled with real adapters. Duplicate/unknown flags are rejected. --check validates after parsed updates; --counters reports final counters to stderr. Replies go to stdout. Exit 0 means processed stream (BAD/CYCLE operation replies are allowed); 2 means usage/unavailable backend/I/O failure; 3 means Q CHECK or --check found an invariant violation.

DiGraph validation checks reciprocal adjacency, duplicate/self-loop rejection, degree counts and nonnegative weights in O(V+E) time and auxiliary space. It deliberately permits cycles at storage level; order engines enforce G5. Invalid storage self-loops are Invalid, while public valid self-loops must be Cycle. Failed storage allocations roll back partial vertex/edge additions.
