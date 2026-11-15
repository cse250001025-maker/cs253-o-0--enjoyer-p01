# Structure A integration notes

This guide describes how to connect Structure A to the shared Project 01 repository. It records the current module contract, shared API work that another owner must complete, and the checks needed before the integration is considered complete.

## Current Structure A files and status

- struct_a.hpp contains the header-only bo::StructureA : BuildGraph implementation.
- It uses C++17, a custom vector-backed min-heap, and the shared DiGraph; it does not use a library priority queue.
- The focused cases compiled and passed against temporary compatibility headers matching the intended shared API. This confirms the tested Structure A behavior against that API shape, not a build against the current checked-in headers.
- A direct syntax check against the current repo is blocked by existing errors in include/types.hpp and include/graph.hpp. The temporary test harness and shim are scratch files under the Codex workspace work/ folder, not project files.

## What Structure A already implements

- Kahn topological sorting with a custom min-heap, selecting the smallest ready vertex for deterministic lexicographically smallest ordering.
- Cycle detection by temporarily inserting an edge, running Kahn, and rolling back a rejected insertion.
- A simple directed cycle trace retained by the concrete StructureA::lastCycle() query. A self-loop trace is also recorded.
- Forward earliest-start/earliest-finish propagation, backward latest-start propagation, stored slack values, critical length, one critical path, and top_k_critical(k).
- Status precedence for edge insertion: invalid endpoint, self-loop (Cycle), duplicate, then general cycle check.
- Cached recomputation after updates and counter increments for Kahn/cycle visits, edge scans, reordering, critical-path vertex updates, and heap pushes/pops. The shared counter names/types and the precise meaning of vertices_visited still need agreement with the INTERFACE counter table.
- checkInvariants() checks the graph checker, T1/T2 (which also establishes acyclicity G5), earliest-finish/critical-length consistency, latest-start/slack values, and critical-path properties C1-C4.

## Shared API and repository changes still required

These are integration tasks for the shared-component, application, and build owners. They are not changes to Structure A's algorithm.

### 1. Repair and settle include/types.hpp

The current file has compile errors and does not match the interface contract. The shared owner should:

- Define Weight as std::int64_t and NodeId as std::int32_t.
- Correct status::Invlaid to status::Invalid.
- Make toString return const char*, mark its header definition inline, return "OK" for success, and fix the missing semicolon.
- Widen cumulative counters to std::uint64_t.
- Choose one counter field naming scheme. INTERFACE.md names vertices_visited, edges_scanned, vertices_reordered, cp_vertices_updated, and heap_ops; the current shared header and Structure A use the shorter fields v_visited, edge_scan, v_reordered, cp_v_updated, and heap_ops. Either align A/B/types to the interface names or define a shared mapping before they are integrated.

### 2. Repair graph.hpp and add the agreed read-only API

The current file has malformed declarations and unresolved identifiers. The shared owner should:

- Fix addEdge and removeEdge parameter declarations and the C++17-incompatible std::ssize use.
- Fix the current W/w, in/inv, Status/status, and statu mismatches, and implement the edge-erase helper used by removal.
- Rename and repair checkInavariants as checkInvariants; check G1-G4 and either check G5 there or let each structure establish G5 through a valid topological order.
- Provide const read-only adjacency methods outNeighbours(NodeId) and inNeighbours(NodeId), plus the duration accessor getWeight(NodeId) used by A. Structure B already calls the adjacency names.
- Keep DiGraph as edge/weight storage. General cycle detection belongs to Structure A or B so A can perform its required insert-check-rollback behavior.
- Make duplicate-edge behavior consistent. A checks duplicates before insertion; the graph layer must not silently create duplicate adjacency entries.

### 3. Reuse the shared critical-path engine

INTERFACE.md assigns the full critical-path pass to the shared critical-path owner and says both structures reuse it so their measured differences come from the topological-order strategy. Structure A currently contains its own forward/backward passes in compute_critical_path(). When the shared engine in include/critical_path.hpp and src/critical/ is available, connect A's full recomputation to that engine using A's topological order, and keep A's cached outputs/counters consistent with the engine contract. Do not leave two independently maintained CPM implementations in the final integrated structures unless the Architect explicitly changes the interface/design decision.

### 4. Extend the common interface for application queries

The current BuildGraph interface in include/buildGraph.hpp does not expose all values required by the project application:

- A computes earliest start, latest start, and slack internally, but the common interface only exposes earliest finish. Add agreed virtual query methods for the values the application must print, and implement them in A, B, and the oracle.
- A exposes the cycle trace through concrete StructureA::lastCycle(), but the application receives a BuildGraph pointer. Add a shared virtual query or another agreed interface mechanism so the application can obtain and print the actual simple cycle after a rejected insertion.
- Keep operation names and signatures consistent across A, B, oracle, tests, and app. The current interface uses addTask, addEdge, removeEdge, setDuration, criticalLen, and criticalPath; Structure A already implements those spellings.

The interface currently uses include/buildGraph.hpp, while app/main.cpp includes build_graph.hpp. Choose one filename and update the shared includes consistently.

### 5. Add factory and build wiring

- app/main.cpp calls bo::make_structA(). Declare and define that factory consistently with the Structure B factory, returning std::unique_ptr<BuildGraph>.
- The repository currently has no src/structA/struct_a.cpp; the implementation is header-only. Either add a small source file for the factory or provide an agreed inline factory definition and ensure it is included exactly once.
- Add Structure A to the real application and unit-test build targets. The current root Makefile delegates to bench/Makefile, whose targets do not build the app or Structure A. Do not assume Structure A is linked just because the header exists.
- The current app/main.cpp and protocol/build includes also need to be reconciled with the actual shared header names.

### 6. Add repository tests and hook up the oracle

The successful focused tests used a temporary compatibility shim and are not committed tests. Add Structure A tests to the project and include them in the build:

- Status precedence, rejected insertion rollback, and preservation of graph/order/EF/critical path.
- Empty graph, single task, chains, disconnected DAGs, ready-vertex ties, and skewed indegrees.
- Directed simple-cycle trace validity, including a cycle reached only after a long acyclic lead-in.
- Duration updates, edge deletion, zero durations, multiple critical paths, top-k values, and reset.
- T1/T2/G5 and C1-C4 invariant checks after accepted operations.
- Differential operations against the oracle, including rejected updates and queries after updates.

The full course requirement calls for the seeded million-operation differential harness and shrinking failing cases; that harness is owned by the oracle/test integration work, not by this Structure A module alone.

## Benchmark, report, and release wiring

These project-level steps are needed so the integrated project measures the real Structure A implementation rather than a stand-in:

- Replace or clearly separate the generic placeholder backends in bench/backend.hpp from the final measured A/B backends. Final results must call the actual structures.
- Wire benchmark builds to compile/link Structure A, Structure B, and the shared counter definitions. Keep per-operation counter deltas consistent with the documented meanings.
- Compare A and B as in-degree distribution becomes skewed. Compare B's incremental maintenance against full recomputation per inserted edge and record the affected-region size for every insertion.
- Run the named adversarial targets: a DAG with exponentially many valid orders, a cycle reachable only through a long chain, and insertion sequences that force large reorders in B.
- Run the Project 01 adversarial cases and the common scale requirements: at least 10^6 in-memory elements and 10^6 operations, and for this graph project at least 10^5 vertices and 10^6 edges. Retain the scenario's 100,000-target case as a named workload as well.
- Write the predicted-cost model before measuring. For timing figures, use the mean of at least five runs and report spread. Record seeds for generated data and state the machine, processor/cache details, and compiler. Any cache-behavior claim needs profiler output.
- Save raw CSV logs and seeds under results/, regenerate figures with committed scripts, and update REPORT.md with predicted-versus-measured costs and adversarial results.
- Make one fresh-clone command in README.md build/run tests, the application, and every benchmark. The current README promise and Makefile targets need to agree.

These are team/analyst/architect tasks, but the Structure A merge should not leave a fake backend presented as a measurement of A.

## Structure A requirement check

| Structure A requirement | Current state |
| --- | --- |
| Kahn topological order | Implemented with a custom min-heap; focused cases passed against the compatibility API. |
| Lexicographically smallest ready choice | Implemented by the min-heap's NodeId ordering. |
| Cycle detection and rollback | Implemented; focused rollback cases passed. |
| Actual simple directed cycle | Constructed and retained through lastCycle(); app access still needs the shared interface. |
| Earliest/latest start, slack, critical path | Computed and internally checked; public application queries still need shared interface support. |
| Top-k by earliest finish | Implemented, including k <= 0 returning empty. |
| Counters | A has increments for Kahn/cycle visits, edge scans, reordering, CP vertex updates, and heap operations. Coordinate field names/types with types.hpp, B, and the benchmark, and confirm whether vertices_visited must also count visits in the forward/backward CP passes. |
| C++17 and no library heap | Source is written for C++17 and uses its own heap; compilation against current shared headers is blocked. |
| D1 derivation | Separate required PDF, authored by the Structure A owner; not part of this source file. |

## PR readiness

The Structure A algorithm and focused behavior are ready for review as a module contribution. For a PR that builds in the current project, it must be paired with or depend on the shared API/build work above. Label the PR draft or state the dependency until those changes land. The integration checklist below should be completed before calling the project integration finished.

## Course submission items related to the Structure A owner

- The Structure A owner must submit D1 as a separate PDF in docs/derivations/, with the author's name. The proof must establish that Kahn's output is a valid topological order and that vertices remaining when it halts contain a cycle.
- Because AI tools are allowed but must be declared, update TOOLS.md to state that Codex was used on Structure A and identify what was generated and what the owner changed afterward.
- The owner's GitHub record must include commits across the project period and at least one PR reviewed by another team member. A single bulk upload does not satisfy the project criterion.

These are course submission requirements; they are separate from the shared-header edits needed to compile and link the module.

## Integration acceptance checklist

- [ ] Shared types.hpp and graph.hpp compile as C++17 and expose the agreed APIs.
- [ ] A, B, and oracle use matching operation, query, and counter contracts.
- [ ] Structure A uses the shared full critical-path engine specified by INTERFACE.md.
- [ ] make_structA() is declared/defined and the application and tests link Structure A.
- [ ] Application can query and print start/slack values and the actual rejected cycle.
- [ ] Structure A focused tests run in the repository build, followed by the differential suite.
- [ ] Counter output and benchmark wiring use the real Structure A implementation.
- [ ] Full-scale runs, five-run timing summaries, seeds, machine/compiler details, raw logs, and report figures meet the project rules.
- [ ] README's fresh-clone command builds/tests the app and every benchmark.
- [ ] Structure A owner's D1 derivation PDF is present in docs/derivations/ and names its author.
- [ ] TOOLS.md declares the AI assistance used on Structure A and what was changed afterward.
- [ ] Structure A PR receives review from another team member and the owner has project-period commits.
