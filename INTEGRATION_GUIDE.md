# Integration Guide: Team O(0) Enjoyers, Project 01

What exists in the repository, what is broken, how the pieces are meant to connect, and exactly what to change.

This guide is written for the zip `cs253-o-0--enjoyer-p01-main.zip` as it was on 15 Nov 2026. Every code block in it was compiled and run in a scratch copy of that zip (g++ 13.3, `-std=c++17`, Ubuntu 24.04), and I also applied the patches to a fresh copy of the original zip and ran `make test` there. I have **not** changed anything in your real repository. What I could not check is listed in section 6.

---

## 0. Read this first

**The short version**

- Almost every module exists, but **nothing builds together today**. The shared headers (`include/types.hpp`, `include/graph.hpp`) have compile errors, so Structure B, the oracle and the app all fail before they can even be linked. Kedar's `Integration.md` describes this correctly.
- Behind the compile errors there is a second problem: the code was written against **two different spellings** of the interface (`addTask` vs `add_task`, `criticalPath` vs `critical_path`, and so on). The decision in section 3.2 settles it.
- Three things are simply **missing**: Structure A (`src/structA/` is empty), the differential test (no file runs A, B and the oracle against each other), and `scripts/run_all.sh` (0 bytes). `TOOLS.md` is also 0 bytes, and only 2 of the 6 derivations are there.
- Structure B is an *ordering engine* (`IncrementalTopo`), not yet a full `BuildGraph`. It needs a small adapter that also maintains the critical path.
- The benchmark module (`bench/`) is the most complete part, but it is an island: its own graph type, its own counters, its own heap, and **stand-in algorithms**. Its own comments say results from the stand-ins must not be committed or quoted.

**After applying section 4 to a copy of your repo** (all of it tested):

| Check | Result |
| ----- | ------ |
| Kedar's Structure B unit tests (ASan + UBSan) | pass |
| Harshil's oracle unit tests | pass |
| Atharva's bench unit tests, normal and counter-free builds | pass |
| `./bin/run_ops --structure A\|B\|oracle` on the quick-start example | `OK OK OK OK OK CYCLE LEN 9` for all three |
| Differential test, oracle vs A vs B, seed 20260928 | passes at 10^6 operations (22 s) |
| Differential test, with a bug deliberately injected into B | fails within 12 operations, so the test has teeth |
| `scripts/run_all.sh quick` | builds, tests, runs the benchmark, writes 2 CSVs and 3 figures |

**Two things I wrote that you must treat with care:** the stand-in Structure A (Appendix A9) and the Structure B adapter (Appendix A8). They exist so the project can run end to end. Veer must replace or fully adopt A, and Kedar and Atharva must understand and own the adapter. The guidelines say "what costs marks is being unable to explain your own submission", and code similarity is checked. Declare this in `TOOLS.md` (section 8).

---

## 1. Inventory: what each folder holds and its verdict

| Folder / file | Owner | What is there | Verdict |
| ------------- | ----- | ------------- | ------- |
| `include/types.hpp` | Darshik | `Weight`, `NodeId`, `status`, `Counters` | **Broken**: `typedef Weight int;` is reversed, `Invlaid` typo, missing `;`, function not `inline`. |
| `include/graph.hpp` | Darshik | `DiGraph` storage and invariant checker | **Broken**: about 12 compile errors (section 3.1). |
| `include/buildGraph.hpp` | Darshik | abstract `BuildGraph` | Good design; `name()` should be `const char*`; factory declarations missing. |
| `app/protocol.*`, `app/main.cpp` | Darshik | parser for the `T/E/D/W/Q` format, `run_ops` | **Incomplete and broken**: `main` never reads input; wrong header name; namespace mismatches; typos (`crticalLen`, `fits_id`). The *design* is fine. |
| `src/structA/` | Veer | **nothing** | **Missing.** Also `D1` is missing. |
| `src/structB/*` | Kedar | `IncrementalTopo`: DFS initial order, Pearce-Kelly insert, cycle extraction | **Good algorithm**, passes its tests once the headers are fixed. Not a `BuildGraph`. `D2` is missing. |
| `oracle/*` | Harshil | naive O(V^2) toposort, cycle validators, `OracleGraph` | **Good logic**, passes its tests. Duplicates the types, has `critical_path` vs `criticalPath`, and `reset()` wipes the whole graph. |
| `tests/test_oracle.cpp`, `test_struct_b.cpp` | Harshil, Kedar | unit tests | Pass after the header fixes. |
| `tests/test_bench.cpp`, `smoke_bench.sh` | Atharva | thorough tests of bench/ | **Pass as delivered.** |
| `tests/` differential test | Harshil | **nothing** | **Missing** (the guidelines make this a c2 deliverable). |
| `bench/*` | Atharva | timer, counters, own heap, critical path, generators, runner, CSV writer, plots, own Makefile | **Works standalone.** Uses stand-ins, not the real structures. |
| `adversary/*` | Abhishek | `chain_satellite.cpp`, `diamond_graph.cpp` | Compile. Hard-coded sizes (k = 4), print human-readable text, not wired to anything. `D6` is missing. |
| `scripts/run_all.sh` | Abhishek | empty file | **Missing.** |
| `Makefile` (root) | ? | only forwards to `bench/` | Needs replacing (Appendix A10). |
| `README.md`, `INTERFACE.md`, `REPORT.md` | Darshik / Analyst | roles table filled in, rest still template | See section 3.11. `REPORT.md` is **truncated** (it lost its Predictions and Query-costs sections). |
| `docs/derivations/` | all | `D4_250001081.tex`, `D5_250004008.tex` | 2 of 6; `.tex` only (the guidelines want PDFs); D4 contains the wrong roll number. |
| `TOOLS.md` | all | empty | **Missing.** |

---

## 2. How the pieces are meant to connect

```text
                    ops.txt  (lines: T / E / D / W / Q)
                         |
        app/main.cpp + app/protocol.cpp         ./bin/run_ops --structure A|B|oracle
                         |
                bo::BuildGraph   (include/buildGraph.hpp)      <- the single contract
          ______________/      |        \_______________
     StructAGraph        StructBGraph          OracleGraph
     src/structA/        src/structB/          oracle/
     Kahn + DP,          struct_b_graph.cpp =  naive O(V^2) topological sort,
     recompute all       IncrementalTopo       obviously-correct longest path
                         (Kedar, Pearce-Kelly)
                         + incremental critical path
                           (uses bench::BinaryHeap)

     A and B both store the graph in bo::DiGraph (include/graph.hpp)

  tests/difftest.cpp   random operations -> oracle, A, B -> compare (INTERFACE.md section 5)
  tests/test_*.cpp     unit tests of the individual modules
  bench/               timing harness; reaches a structure only through bench/backend*.hpp
  adversary/           worst-case inputs: should print run_ops format, feed run_ops AND bench
  scripts/run_all.sh   make -> make test -> bench/run_bench.sh -> results/raw -> plot.py -> results/figures
```

The idea is simple: **everything that measures or checks a structure talks to it through `BuildGraph`**, so the oracle, A and B are interchangeable. That is why the differential test is small, and why `run_ops --structure X` is a one-line switch.

---

## 3. The problems, in the order they block you

### 3.1 The shared headers do not compile (blocker)

Because every other module includes them, this one fault stops Structure B, the oracle and the app.

`include/types.hpp`:

| Problem | Fix |
| ------- | --- |
| `typedef Weight int;` and `typedef NodeId int;` are reversed | `using Weight = std::int64_t;`, `using NodeId = std::int32_t;` |
| enum spelled `Invlaid` (callers say `Invalid`) | rename |
| `toString` returns `char*` and is not `inline` (multiple-definition link errors) | `inline const char*` |
| success string is `"Ok"`, the protocol needs `"OK"` | `"OK"` |
| `return "BAD"` has no `;` | add it |
| counters are `int` | `std::uint64_t`; they overflow in long experiments |
| the include guard is `ONCE`, and `oracle.hpp` also uses `ONCE` as a trick | use unique guard names (`BO_TYPES_HPP`, ...) |

`include/graph.hpp`:

| Problem | Fix |
| ------- | --- |
| `std::ssize` is C++20 | `static_cast<std::size_t>(v) < W.size()` |
| `addEdge(NodeId u, NodeId, v)` and `removeEdge(NodeId u, NodeId, v)` | remove the stray comma |
| `eraseOne` is called but never defined | add the swap-and-pop helper (private) |
| `Status::Ok`, `statu::Invalid` | `status::...` |
| `w[v]`, `inv[v]`, `w.size()` | the members are `W`, `in` |
| `checkInavariants` | `checkInvariants` |
| the comment swallows `int sum_out = 0;` | put it on its own line |
| `outNeighbours()` / `inNeighbours()` are called by Structure B but do not exist | add the two accessors |
| `valid`, `hasEdge`, `noVertices`, `noEdges`, `checkInvariants` are not `const` | add `const` |
| no `weight(v)` getter, which the critical-path code needs | add it |
| signed/unsigned loop comparisons | use `std::size_t` |

The fixed files are Appendix A1 to A3. They keep every name Kedar's code already uses.

### 3.2 Two spellings of the same interface (decision needed, I made it for you)

The docs (`INTERFACE.md`) use snake_case (`add_task`), but the code that people actually wrote uses camelCase (`addTask`), and a few files mix both. Since Kedar's B, Harshil's oracle and Darshik's `buildGraph.hpp` already use camelCase, **the code spelling wins** and the docs get one translation table:

| In `INTERFACE.md` | In the code |
| ----------------- | ----------- |
| `add_task(w)` | `addTask(w)` |
| `add_edge(u,v)` | `addEdge(u,v)` |
| `remove_edge(u,v)` | `removeEdge(u,v)` |
| `set_duration(v,w)` | `setDuration(v,w)` |
| `num_tasks()`, `num_edges()` | `noTasks()`, `noEdges()` |
| `critical_length()` | `criticalLen()` |
| `critical_path()` | `criticalPath()` |
| `topo_order()`, `earliest_finish(v)`, `top_k_critical(k)` | same |
| `check_invariants(why)` | `checkInvariants(why)` |
| `reset_counters()` | `reset()` (**counters only**; see below) |
| `Status` | `status` (values `Ok, Duplicate, Invalid, Cycle`) |
| `to_string(status)` | `toString(status)` |
| counter fields `vertices_visited`, `edges_scanned`, `vertices_reordered`, `cp_vertices_updated`, `heap_ops` | `v_visited`, `edge_scan`, `v_reordered`, `cp_v_updated`, `heap_ops` |

Concrete mismatches that the patches fix: the oracle defines `critical_path()` while the interface declares `criticalPath()`; `protocol.cpp` calls `add_task`, `crticalLen`, `check_invariants`, `to_string`, `is_update`, `fits_id`, none of which exist.

**`reset()` semantics.** The oracle's `reset()` clears the whole graph, but the interface comment, the benchmark and the docs mean "reset the counters". The patch makes it counters-only everywhere. Nothing in the tests relied on the old behaviour.

### 3.3 Structure B is an engine, not a `BuildGraph`

`IncrementalTopo` (Kedar) maintains the order and reports cycles with the extra `std::vector<NodeId>& cycle` parameter. It does not know about durations or the critical path, and it does not implement `BuildGraph`. The adapter in Appendix A8 wraps it:

- `addEdge` calls `IncrementalTopo::addEdge`, and if the status is `Ok`, propagates earliest-finish times from the head vertex `v`;
- `removeEdge` and `setDuration` update the graph and propagate from `v` (the old order stays valid after a deletion);
- propagation pops vertices in **topological position order** from a min-heap (the team's own `bench::BinaryHeap`), recomputes `ef(x) = w(x) + max(0, max ef(pred))`, and only pushes successors when `ef` changed, so each vertex is handled at most once per update. This is the algorithm in `REPORT.md` section 3.

The adapter is about 150 lines. Kedar's algorithm files are untouched.

### 3.4 Structure A does not exist

`src/structA/` is empty. Appendix A9 is a stand-in that follows `REPORT.md` section 2 (rerun Kahn and the critical-path DP after each edge change; only the DP after a duration change). It is there so the differential test and the quick-start have something to run against. **Veer owns A.** Either he writes his own implementation (preferred: Kahn plus a DFS variant, as his role says) or he reads and adopts this one and can explain every line. Replace the file; nothing else changes, because the Makefile compiles everything in `src/structA/`.

### 3.5 `run_ops` was never finished

`app/main.cpp` parses the flags and then returns without reading a single line. Appendix A5 to A7 contain the finished `main.cpp`, `protocol.hpp` and `protocol.cpp`. They keep Darshik's structure and names; the changes are namespace fixes (`bo::app` everywhere), `const` parameters, the missing `&` in `to_ll(t[1], &a)`, `&&` instead of `&`, `std::string` instead of `string`, the corrected names from the table above, and the missing read loop with `--check` and `--counters`.

### 3.6 The oracle

The logic is good and its tests pass. Only interface drift needed fixing (Appendix A4 diff):

1. remove the duplicate `Weight/NodeId/status/Counters/toString` block at the top of `oracle.hpp` (it used the `ONCE` macro to sneak in a second copy of the types);
2. `name()` returns `const char*`;
3. `critical_path()` becomes `criticalPath()`;
4. `reset()` clears counters only;
5. `tests/test_oracle.cpp` calls `criticalPath()`.

One design note for Harshil: the oracle must stay **independent** of A and B (the guidelines want it to be the obviously-correct reference). It is: it uses its own naive O(V^2) sort and BFS reachability.

### 3.7 The differential test was missing

`tests/difftest.cpp` (Appendix A12) drives the oracle, A and B with the same seeded random sequence (task additions including invalid durations, valid and invalid edge insertions, deletions of existing and non-existing edges, duration changes, up to 40 tasks) and, after every operation, compares exactly what `INTERFACE.md` section 5 says to compare: statuses, task and edge counts, `ef` of every vertex, critical length, top-k `ef` values, plus each structure's `checkInvariants` and a validity check of the returned critical path. It never compares orders or paths literally, because several answers are correct.

Limits you should know: graphs stay small (V up to 40) so the O(V^2) oracle is fast, so large-reorder behaviour is exercised mostly by the adversarial `--check` runs, not by this test. Raise `kMaxV` for a longer, slower run.

### 3.8 `bench/` is an island

Atharva built the benchmark to be independent while A and B did not exist: its own `bench::Graph`, own `bench::Counters` (global), own `BinaryHeap`, own critical path, and `backend.hpp` full of **stand-ins** (Kahn, Kahn with a heap, DFS, and a Pearce-Kelly written for the harness). `backend.hpp` says so loudly, and the CSV `backend` column is `standin`.

The seam he designed is good: `bench_main.cpp` only calls `ref::kahn_queue`, `ref::kahn_heap`, `ref::dfs_order` and `ref::IncrementalOrder`. Appendix A13 and A14 plug **Kedar's real Pearce-Kelly** into the `incr` experiment (`bench/backend_real.hpp`, enabled by `-DBENCH_REAL_B`, built by `make -C bench real`), and tag the rows `realB_standinA`. What this still does *not* do:

- the **Structure A kernels** in `skew` and the "full recomputation" in `incr` are still the stand-ins, because Veer's A does not exist. When it does, expose its Kahn and DFS as plain functions on a graph (not only through `BuildGraph`), and call them from `backend_real.hpp`. Convert the graph once, outside the timed region, otherwise you time the conversion;
- rows tagged `standin` or `realB_standinA` are **not report data**. Do not commit them to `results/raw/` (`bench/backend.hpp` states the same rule).

### 3.9 The critical-path pieces do not match each other (a decision for Atharva and Kedar)

There are three independent critical-path implementations:

| Where | What it computes | Used by |
| ----- | ---------------- | ------- |
| `bench/critical_path.hpp` | forward and backward pass, ES/EF/LS/slack, representative lexicographic path, on `bench::Graph` | benchmark `skew` experiment only |
| `oracle/oracle.cpp` | `ef` DP in naive topological order | oracle |
| adapters (A8, A9) | `ef` DP, incrementally in B | A and B |

They agree on the value that matters (`ef(v)` and the critical length; the differential test checks this). The path they return differs, which is allowed.

But `REPORT.md` section 3 promises more than `bench::BinaryHeap` can do: an **indexed max-heap over all V vertices with update-key**, so that `criticalLen()` is the top of the heap. `BinaryHeap` has `push`, `pop`, `top` and `build` only. The adapter therefore computes `criticalLen()` by scanning all `ef` values (O(V) per query). That does **not** affect update-cost measurements, because the model excludes queries, but it contradicts REPORT section 5, which says B's `critical_length()` is O(1). Pick one before measuring (the model must be committed before the data):

1. add an indexed heap (position array plus increase/decrease-key, about 60 lines) and use it in the adapter, so the REPORT stays as written; or
2. edit REPORT sections 3 and 5: drop the global max-heap and say `criticalLen()` is an O(V) scan in both structures. The `c13` term disappears from the cost model.

Option 2 is less work and just as honest; option 1 gives the heap a real job in the viva. Either is fine, but the code and the model must agree.

### 3.10 The adversary generators are demos

Both programs print human-readable text for one hard-coded size (`k = 4`). To be useful they need command-line sizes (`k`, `s`, seed) and an output mode that prints the `run_ops` format (`T <w>` lines, then `E u v` lines), so one file can feed `run_ops` (correctness) and the benchmark (timing). I tried this by hand: a chain of 2,000 tasks plus 2,000 satellite insertions `E z 0` gives identical output from A and B, B's counters show roughly 2,000 visited vertices per insertion (the whole chain), and `--check` passes. That is a sanity run with counters, not a result.

Their roles also say "edge insertions that force Pearce-Kelly to reorder large subgraphs": chain-plus-satellites does this. The diamond chain (2^k orders) is about counting orders and is better suited to the Kahn-versus-DFS comparison.

### 3.11 Documents, derivations, integrity

- **`REPORT.md` in the repo is truncated.** Compared with revision 2 it is missing the "Model status" line, the whole "Predictions (written before measuring)" subsection, the Query-costs section, and the intro list in section 2. Restore revision 2 from my earlier message. One bug of mine to fix there: the `delta_V` row of the parameter table writes `|F| + |Bk|` inside a table cell, and the pipes split the cell into extra columns (visible in your copy). Write it as `size of F plus size of Bk` or escape the pipes as `\|F\| + \|Bk\|`.
- **`INTERFACE.md`**: add the translation table from 3.2 as a short note at the top, replace the I/O section with the finished command list in section 6 of this guide ("Final `run_ops` format"), and change ownership of the critical-path code to wherever you keep it (see below).
- **Where is the critical-path code?** `README.md` and `INTERFACE.md` say `src/critical/`, but Atharva's code lives in `bench/` and Structure B includes `../../bench/binary_heap.hpp`. Simplest honest fix: leave the files where they are and change the README table to `bench/` for Atharva, and note in INTERFACE that the heap is `bench/binary_heap.hpp`. Moving it to `include/` is cleaner but touches every include.
- **Derivations.** Only `D4_250001081.tex` and `D5_250004008.tex` exist. D1, D2, D3, D6 are missing, and the guidelines want PDFs named `D<k>_<rollno>.pdf` in `docs/derivations/`. **D4 says "Roll no.: 250001025"**, but the README lists 250001025 as Darshik's roll number and 250001081 as Harshil's, so D4 most likely carries the wrong number. I did not compile the `.tex` files.
- **`TOOLS.md`** is empty (template in section 8).
- **`.gitignore`**: add `build/` next to `bin/`.

---

## 4. Applying the integration, step by step

Work on a branch (`integration/headers`), not on `main`, and open a pull request that someone else reviews (guidelines section 2). Better still, split it so the right person commits their own part (section 8).

Every step ends with a checkpoint. If a checkpoint fails, stop and compare with the appendix before going on.

**Step 1: shared headers.** Replace `include/types.hpp`, `include/graph.hpp`, `include/buildGraph.hpp` with A1, A2, A3.
Checkpoint (should print `STRUCTURE B TESTS PASSED`):

```bash
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined tests/test_struct_b.cpp \
    src/structB/dfs.cpp src/structB/graph_state.cpp src/structB/pearce_kelly.cpp -o /tmp/tb && /tmp/tb
```

**Step 2: oracle.** Save the diff in A4 as `oracle.patch` and run `git apply oracle.patch` from the repo root (or make the five edits by hand).
Checkpoint (should print `ALL ORACLE TESTS PASSED!`):

```bash
g++ -std=c++17 -Wall -Wextra tests/test_oracle.cpp oracle/oracle.cpp -o /tmp/to && /tmp/to
```

**Step 3: application.** Replace `app/main.cpp`, `app/protocol.hpp`, `app/protocol.cpp` with A5, A6, A7.
Checkpoint (no errors, no warnings): `g++ -std=c++17 -Wall -Wextra -Iinclude -Iapp -c app/protocol.cpp -o /tmp/p.o`

**Step 4: the two structures as `BuildGraph`s.** Add `src/structB/struct_b_graph.cpp` (A8) and `src/structA/struct_a.cpp` (A9).
Checkpoint: `g++ -std=c++17 -Wall -Wextra -Iinclude -c src/structB/struct_b_graph.cpp -o /tmp/b.o` and the same for A.

**Step 5: build, smoke test, differential test.** Replace the root `Makefile` (A10), add `tests/smoke_run_ops.sh` (A11) and `tests/difftest.cpp` (A12), then:

```bash
make test OPS=100000
```

You should end with `ALL TESTS PASSED`. The run builds `bin/run_ops`, `bin/difftest` and the unit tests, runs the differential test, the smoke test, then `make -C bench test smoke`. For the full c-level run: `make test` (10^6 operations, about 22 s).

**Step 6: benchmark with the real Structure B.** Apply the three diffs in A13, add `bench/backend_real.hpp` (A14) and `scripts/run_all.sh` (A15), then `chmod +x scripts/run_all.sh bench/run_bench.sh`.
Checkpoint: `scripts/run_all.sh quick` finishes and `results/raw/` has `incr.csv` and `skew.csv`, `results/figures/` has three PNGs. **Delete those files again before committing** (section 3.8: they are not report data).

**Step 7: documents.** Do the edits listed in 3.11, add the roll-number fix to D4, commit `TOOLS.md`.

**Final run-through** from a clean clone (this is what the grader does):

```bash
git clone <repo> /tmp/check && cd /tmp/check
make && make test OPS=100000
printf 'T 3\nT 2\nT 4\nE 0 1\nE 1 2\nE 2 0\nQ LEN\n' | ./bin/run_ops --structure B
```

### Quick sanity check of the adversarial path (optional)

```bash
python3 - <<'EOF'
k, s = 2000, 2000
L = ["T 1"] * (k + s) + [f"E {i} {i+1}" for i in range(k - 1)] + [f"E {k+i} 0" for i in range(s)]
open("/tmp/chain_sat.ops", "w").write("\n".join(L) + "\n")
EOF
./bin/run_ops --structure A --counters < /tmp/chain_sat.ops > /tmp/a.out
./bin/run_ops --structure B --counters --check < /tmp/chain_sat.ops > /tmp/b.out
cmp /tmp/a.out /tmp/b.out && echo identical
```

---

## 5. What I ran, and what came out

| Run | Outcome |
| --- | ------- |
| Original zip: `make -C bench test smoke` | passes as delivered |
| Original zip: compile `test_oracle`, `test_struct_b`, `app/*` | all fail (headers, interface drift, missing read loop) |
| After the patches: `test_struct_b` under ASan+UBSan | `STRUCTURE B TESTS PASSED` |
| After the patches: `test_oracle` | `ALL ORACLE TESTS PASSED!` |
| `make test` (full chain) | `ALL TESTS PASSED` |
| `bin/difftest --seed 20260928 --ops 1000000` | `DIFFTEST PASSED`, 22 s |
| Mutation 1: delete the `std::sort(slots...)` line in `pearce_kelly.cpp` | mismatch at step 8 (invariant `T1-T4`) |
| Mutation 2: in the adapter, only push successors when `ef` increases | mismatch at step 11 (`criticalLen differs`) |
| Patches applied to a fresh copy of the original zip, then `make test` | `ALL TESTS PASSED` |
| `scripts/run_all.sh quick` | completes; 2 CSVs, 3 PNGs and `crossover.csv` |
| Chain 2000 plus 2000 satellites through `run_ops` (A, B, `--check`) | outputs identical; B visits 4,002,000 vertices (about 2,000 per insertion) |

---

## 6. What I did not do, and decisions that are yours

**Not done**

- **A real Structure A.** Veer must write it (section 3.4).
- **Real Structure A kernels in the benchmark** (section 3.8), so no valid `skew` data exists yet.
- **The indexed-heap decision** (section 3.9).
- **The `.tex` derivations were not compiled**, and D1, D2, D3, D6 do not exist; I cannot write someone's derivation, and the statements come from the project document, which I have not seen.
- **The 13 report sections** other than the cost model (REPORT sections 1 to 8 and 10 to 13), the slides, and the bug log.
- **Ubuntu 22.04 with g++ 11**, which the README claims. I tested on 24.04 with g++ 13. Nothing I wrote needs C++20, but run it once on the machine you will use for the demo.
- **The hidden-test I/O format** is still the team's own (below). If the instructor publishes another, only `app/protocol.cpp` and the INTERFACE section change.

**Final `run_ops` format** (this is what `app/protocol.cpp` implements; put it in `INTERFACE.md`, replacing section 9):

| Input line | Meaning | Output |
| ---------- | ------- | ------ |
| `T <w>` | add task, ids 0, 1, 2, ... in order | `OK`, or `BAD` if `w < 0` |
| `E <u> <v>` | add dependency u before v | `OK`, `DUP`, `CYCLE`, `BAD` |
| `D <u> <v>` | delete dependency | `OK`, `BAD` |
| `W <v> <w>` | set duration | `OK`, `BAD` |
| `Q LEN` | critical-path length | `LEN <x>` |
| `Q PATH` | one critical path | `PATH <v1> ...` |
| `Q ORDER` | one topological order | `ORDER <v1> ...` |
| `Q EF <v>` | earliest finish of v | `EF <x>`, or `BAD` |
| `Q TOPK <k>` | k tasks with largest ef | `TOPK <v1> ...` |
| `Q CHECK` | run the invariant checker | `CHECK OK` or `CHECK FAIL <why>` |

Blank lines and `#` comments produce no output; anything malformed prints `BAD` and changes nothing. Flags: `--structure A|B|oracle` (required), `--check`, `--counters`. Exit codes: 0 ok, 2 usage, 3 invariant violated.

`PATH`, `ORDER` and `TOPK` are not unique, so a grader comparing them literally across implementations would need a validity check.

---

## 7. Who does what next

| Person | To do |
| ------ | ----- |
| **Veer** | Write `src/structA/` for real (Kahn plus DFS variant, as REPORT section 2 describes) and delete the stand-in. Write D1. Expose plain `kahn`/`dfs` functions for the benchmark. Own the root `Makefile` and the c1/c2/c3/final tags. |
| **Kedar** | Review and adopt the adapter `struct_b_graph.cpp` (A8), or rewrite it. Decide the indexed-heap question with Atharva. Write D2. |
| **Darshik** | Commit the fixed headers and `app/` (A1 to A7), fix `INTERFACE.md` (3.2 table, final I/O format, ownership), write D3. |
| **Harshil** | Apply the oracle patch (A4), take ownership of `tests/difftest.cpp` and `smoke_run_ops.sh`, extend the difftest (bigger graphs, more seeds), keep the bug log from the mismatches you find. Fix the roll number in D4 and compile it to PDF. |
| **Atharva** | Keep `bench/` as is; merge the real-B wrapper (A13, A14); extend it to Veer's A when it exists. Decide with Kedar between indexed heap and the REPORT edit. Check that `bench/plot.py` does not read `results/model_params.json` values **fitted from the same data** (see section 8). |
| **Abhishek** | Make the generators parametric and emit the `run_ops` format; write the real `scripts/run_all.sh` (A15 is a working version); write D6; own the `results/` rules. |
| **All** | `TOOLS.md`, the report sections you own, slides, individual PRs. |

**Tag plan.** c2 needs "Structure A, Structure B and the oracle; the differential test passing at 10^5 operations": after Step 5 this holds **except that A is the stand-in**. c3 needs the adversarial generators plus the first figures *with raw data*, and that data must come from the real structures. The final tag needs everything in guidelines section 9.

---

## 8. Rules that cost marks if missed

1. **Commits under your own account.** The individual GitHub marks come from each member's commits and pull requests. Do not let one person commit all of this integration. Split it: Darshik commits A1 to A7, Harshil the oracle patch and tests, Kedar A8, Veer A9 and the Makefile, Atharva the bench changes, Abhishek `run_all.sh` and the generators. Use `Co-authored-by:` for pair work, small commits, and prefixes like `structB: ...`.
2. **Prediction before measurement.** The cost model in `REPORT.md` must be older than every file in `results/raw/`. Also check `bench/plot.py`: it draws predicted curves from `results/model_params.json` if that file exists. If those parameters are *fitted from the measured data*, the "prediction" is not a prediction. Fit constants only in a clearly separate "after measuring" subsection.
3. **No stand-in data.** Do not commit CSVs whose `backend` column says `standin` or `realB_standinA`.
4. **Declare tools.** Fill in `TOOLS.md`. A starting point, which you must make true:

   | Tool and version | Used by | Used for | Files affected | What we changed or verified |
   | ---------------- | ------- | -------- | -------------- | --------------------------- |
   | Claude (Anthropic), 15 Nov 2026 | `<name>` | integration review, header fixes, `run_ops` loop, Structure B adapter, stand-in Structure A, differential test, Makefile, bench real-B wrapper, this guide | `include/*`, `app/*`, `src/structB/struct_b_graph.cpp`, `src/structA/struct_a.cpp`, `tests/difftest.cpp`, `Makefile`, `bench/backend_real.hpp`, ... | `<what you rewrote, what you tested, what you can explain>` |

   Keep a few representative prompts, as the guidelines ask.
5. **Explain your own module.** The viva checks your folder, your derivation and one teammate's module. If you adopt a file from this guide, read it until you can derive each line.
6. **Code similarity** is checked across teams. The stand-in A is generic textbook code; A real implementation by Veer is safer than a copy of it.
7. **Fresh-clone test.** Clone into an empty folder, build with the README command, run the demo. Rehearse exactly that.

---

# Appendix: the code

Paths are relative to the repository root. "Replace" means overwrite the file, "Add" means create it.

## A1. Replace `include/types.hpp`

`include/types.hpp`

```cpp
// include/types.hpp : shared basic types (owner: Darshik). See INTERFACE.md.
#ifndef BO_TYPES_HPP
#define BO_TYPES_HPP

#include <cstdint>

namespace bo {

using Weight = std::int64_t;   // task duration, nonnegative
using NodeId = std::int32_t;   // dense vertex id, 0 .. V-1

enum class status { Ok, Duplicate, Invalid, Cycle };

inline const char* toString(status s) {
    switch (s) {
        case status::Ok:        return "OK";
        case status::Duplicate: return "DUP";
        case status::Invalid:   return "BAD";
        case status::Cycle:     return "CYCLE";
    }
    return "BAD";
}

// Cumulative operation counters (INTERFACE.md section 6).
struct Counters {
    std::uint64_t v_visited    = 0;  // ~ delta_V
    std::uint64_t edge_scan    = 0;  // ~ delta_E
    std::uint64_t v_reordered  = 0;  // vertices whose topological position changed
    std::uint64_t cp_v_updated = 0;  // vertices whose ef was recomputed
    std::uint64_t heap_ops     = 0;  // push + pop + update-key on BinaryHeap
};

}  // namespace bo
#endif
```

## A2. Replace `include/graph.hpp`

All changes are listed in section 3.1; names used by Structure B are unchanged.

`include/graph.hpp`

```cpp
#ifndef BO_GRAPH_HPP
#define BO_GRAPH_HPP

#include "types.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace bo {

    class DiGraph {
        private:
            std::vector<Weight> W;
            std::vector<std::vector<NodeId>> out, in;
            int edges = 0;

            bool setError(std::string* why, const std::string& message) const {
                if (why != nullptr) {
                    *why = message;
                }
                return 0;
            }


        public:
            bool valid(NodeId v) const
            {
                return v >= 0 && static_cast<std::size_t>(v) < W.size();
            }

            NodeId addVertex(Weight w)
            {
                if (w < 0) return -1;
                W.push_back(w);
                out.emplace_back();
                in.emplace_back();
                return static_cast<NodeId>(W.size() - 1);
            }

            bool hasEdge(NodeId u, NodeId v) const
            {
                if (!valid(u) || !valid(v)) return 0;
                const auto& o = out[u];
                const auto& i = in[v];
                if (o.size() <= i.size()) {
                    for (NodeId x : o) if (x == v) return 1;
                } else {
                    for (NodeId x : i) if (x == u) return 1;
                }
                return 0;
            }

            status addEdge(NodeId u, NodeId v)
            {
                if (!valid(u) || !valid(v) || u == v) return status::Invalid;
                out[u].push_back(v);
                in[v].push_back(u);
                ++edges;                
                return status::Ok;
            }

            status removeEdge(NodeId u, NodeId v)
            {
                if (!valid(u) || !valid(v) || !hasEdge(u,v)) return status::Invalid;
                eraseOne(out[u], v);
                eraseOne(in[v], u);
                --edges;
                return status::Ok;
            }

            status setWeight(NodeId v, Weight w)
            {
                if (!valid(v) || w < 0) return status::Invalid;
                W[v] = w;
                return status::Ok;
            }
            int noVertices() const { return static_cast<int>(W.size()); }
            int noEdges() const { return edges; }
            Weight weight(NodeId v) const { return W[v]; }
            const std::vector<NodeId>& outNeighbours(NodeId v) const { return out.at(v); }
            const std::vector<NodeId>& inNeighbours(NodeId v) const { return in.at(v); }

            bool checkInvariants(std::string* why) const {
                // what the checkInavariants is doing is checking the validity of the constructed graph

                // G1: Edge consistency	Every u → v in out[u] must also appear as u in in[v], and vice versa
                // G2: No invalid edges	No self-loops or duplicate edges
                // G3: Edge count consistency	Total outgoing edges and incoming edges must each equal edges
                // G4: Valid weights	All task durations must be nonnegative
                int sum_out = 0;
                int sum_in = 0;
                int tot_vx = noVertices();

                for (int v = 0; v < tot_vx; ++v) {
                    if (W[v] < 0) {
                        return setError(why, "G4: negative weight at " + std::to_string(v));
                    }
                    int out_count = static_cast<int>(out[v].size());
                    int in_count = static_cast<int>(in[v].size());
                    sum_out += out_count;
                    sum_in += in_count;

                    for (int i = 0; i < out_count; ++i) {
                        int s = out[v][i];

                        if (!valid(s)) {
                            return setError(why, "G1: out-neighbour out of range");
                        }
                        if (s == v) {
                            return setError(why, "G2: self-loop at " + std::to_string(v));
                        }

                        for (int j = i + 1; j < out_count; ++j) {
                            if (out[v][j] == s) {
                                return setError(why, "G2: duplicate edge from " + std::to_string(v));
                            }
                        }

                        // Ensure v appears in s's incoming edge list
                        bool found = 0;
                        for (std::size_t k = 0; k < in[s].size(); ++k) {
                            if (in[s][k] == v) {
                                found = 1;
                                break;
                            }
                        }
                        if (!found) {
                            return setError(why, "G1: edge missing from in-list");
                        }
                    }

                    // Check all of the incoming edges to vertex v
                    for (int i = 0; i < in_count; ++i) {
                        int p = in[v][i];

                        if (!valid(p)) {
                            return setError(why, "G1: in-neighbour out of range");
                        }
                        // Make sure that v must appear in the p's out adjacency list
                        bool found = 0;
                        for (std::size_t k = 0; k < out[p].size(); ++k) {
                            if (out[p][k] == v) {
                                found = 1;
                                break;
                            }
                        }
                        if (!found) {
                            return setError(why, "G1: edge missing from out-list");
                        }
                    }
                }
                if ((sum_out != edges) || sum_in != (edges)) {
                    return setError(why, "G3: degree sums differ from E");
                }
                return 1;
            }

        private:
            static void eraseOne(std::vector<NodeId>& a, NodeId v)
            {
                for (std::size_t i = 0; i < a.size(); i++) {
                    if (a[i] == v) { a[i] = a.back(); a.pop_back(); return; }
                }
            }
    };
}
#endif
```

## A3. Replace `include/buildGraph.hpp`

`include/buildGraph.hpp`

```cpp

#ifndef BO_BUILD_GRAPH_HPP
#define BO_BUILD_GRAPH_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "types.hpp"

namespace bo {

class BuildGraph {
    public:
        virtual ~BuildGraph() = default; // • Virtual Destructor (virtual ~BuildGraph() = default;): This ensures that if you delete (GraphA) through a BuildGraph* pointer, It cleans up its memory properly without leaking.

        virtual const char* name() = 0; // "A", "B" or "oracle"

        virtual NodeId addTask(Weight w) = 0; // new isolated task; -1 if w < 0
        virtual status addEdge(NodeId u, NodeId v) = 0;       // u must finish before v
        virtual status removeEdge(NodeId u, NodeId v) = 0;
        virtual status setDuration(NodeId v, Weight w) = 0;

        virtual int noTasks() = 0;
        virtual int noEdges() = 0;
        virtual std::vector<NodeId> topo_order() = 0;     // any valid order
        virtual Weight earliest_finish(NodeId v) = 0;     // -1 if v is out of range
        virtual Weight criticalLen() = 0;             // 0 for an empty graph
        virtual std::vector<NodeId> criticalPath() = 0;  // any valid critical path
        virtual std::vector<NodeId> top_k_critical(int k) = 0;  // largest ef first

        // instrumentation and testing
        virtual Counters& counters() = 0;
        virtual void reset() = 0;                  // resets the COUNTERS only, never the graph
        virtual bool checkInvariants(std::string* why) = 0;    // O(V+E), tests only
    };

    // Factories (defined in src/structA/, src/structB/, oracle/)
    std::unique_ptr<BuildGraph> make_structA();
    std::unique_ptr<BuildGraph> make_structB();
    std::unique_ptr<BuildGraph> make_oracle();
}
#endif
```

## A4. Patch the oracle (`git apply`)

Three files. Save each block as a `.patch` file and run `git apply` from the repo root, or concatenate them into one file.

`oracle/oracle.hpp`

```diff
--- a/oracle/oracle.hpp
+++ b/oracle/oracle.hpp
@@ -6,34 +6,6 @@
 #include <string>
 #include <vector>
 
-// Define project types safely per INTERFACE.md specifications without modifying include/types.hpp
-#ifndef ONCE
-#define ONCE
-namespace bo {
-    using Weight = int64_t;
-    using NodeId = int32_t;
-    enum class status { Ok, Duplicate, Invalid, Cycle, Invlaid = Invalid };
-
-    struct Counters {
-        int v_visited    = 0;
-        int edge_scan    = 0;
-        int v_reordered  = 0;
-        int cp_v_updated = 0;
-        int heap_ops     = 0;
-    };
-
-    inline const char* toString(status s) {
-        switch (s) {
-            case status::Ok: return "Ok";
-            case status::Duplicate: return "DUP";
-            case status::Invalid: return "BAD";
-            case status::Cycle: return "CYCLE";
-        }
-        return "BAD";
-    }
-}
-#endif
-
 #include "../include/buildGraph.hpp"
 
 namespace bo {
@@ -78,9 +50,7 @@
     OracleGraph();
     ~OracleGraph() override = default;
 
-    char* name() override {
-        return const_cast<char*>("oracle");
-    }
+    const char* name() override { return "oracle"; }
 
     NodeId addTask(Weight w) override;
     status addEdge(NodeId u, NodeId v) override;
@@ -92,7 +62,7 @@
     std::vector<NodeId> topo_order() override;
     Weight earliest_finish(NodeId v) override;
     Weight criticalLen() override;
-    std::vector<NodeId> critical_path() override;
+    std::vector<NodeId> criticalPath() override;
     std::vector<NodeId> top_k_critical(int k) override;
 
     Counters& counters() override {
@@ -122,8 +92,6 @@
     Counters counters_;
 };
 
-// Factory function used by app/main.cpp and test harnesses
-std::unique_ptr<BuildGraph> make_oracle();
 
 }  // namespace bo
```

`oracle/oracle.cpp`

```diff
--- a/oracle/oracle.cpp
+++ b/oracle/oracle.cpp
@@ -191,17 +191,7 @@
 
 OracleGraph::OracleGraph() = default;
 
-void OracleGraph::reset() {
-    W_.clear();
-    out_.clear();
-    in_.clear();
-    edges_ = 0;
-    order_.clear();
-    ef_.clear();
-    critical_length_ = 0;
-    critical_path_.clear();
-    counters_ = Counters{};
-}
+void OracleGraph::reset() { counters_ = Counters{}; }   // counters only
 
 NodeId OracleGraph::addTask(Weight w) {
     if (w < 0) return -1;
@@ -296,7 +286,7 @@
 
 Weight OracleGraph::criticalLen() { return critical_length_; }
 
-std::vector<NodeId> OracleGraph::critical_path() { return critical_path_; }
+std::vector<NodeId> OracleGraph::criticalPath() { return critical_path_; }
 
 std::vector<NodeId> OracleGraph::top_k_critical(int k) {
     std::vector<NodeId> ids(W_.size());
@@ -467,4 +457,4 @@
     return std::make_unique<OracleGraph>();
 }
 
-}  // namespace bo
+}  // namespace bo
\ No newline at end of file
```

`tests/test_oracle.cpp`

```diff
--- a/tests/test_oracle.cpp
+++ b/tests/test_oracle.cpp
@@ -92,7 +92,7 @@
 
     // Critical path check: 5 + 10 + 7 = 22
     CHECK(g->criticalLen() == 22);
-    std::vector<bo::NodeId> cp = g->critical_path();
+    std::vector<bo::NodeId> cp = g->criticalPath();
     std::vector<bo::NodeId> expected_cp = {0, 1, 2};
     CHECK(cp == expected_cp);
```

## A5. Replace `app/main.cpp`

`app/main.cpp`

```cpp
// app/main.cpp : ./bin/run_ops, the evaluation binary.
//   ./bin/run_ops --structure A|B|oracle [--check] [--counters] < ops.txt > out.txt
// --check     run checkInvariants after every update; exit 3 on a violation
// --counters  print the final operation counters to stderr
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>

#include "buildGraph.hpp"
#include "protocol.hpp"

static void usage() {
    std::fprintf(stderr, "usage: run_ops --structure A|B|oracle [--check] [--counters] < ops.txt > out.txt\n");
}

int main(int argc, char** argv) {
    std::string which;
    bool check = false, showCounters = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--structure") && i + 1 < argc) which = argv[++i];
        else if (!std::strcmp(argv[i], "--check")) check = true;
        else if (!std::strcmp(argv[i], "--counters")) showCounters = true;
        else { usage(); return 2; }
    }

    std::unique_ptr<bo::BuildGraph> g;
    if (which == "A") g = bo::make_structA();
    else if (which == "B") g = bo::make_structB();
    else if (which == "oracle") g = bo::make_oracle();
    if (!g) { usage(); return 2; }

    std::ios::sync_with_stdio(false);
    std::string line;
    while (std::getline(std::cin, line)) {
        bo::app::Command c = bo::app::parseLine(line);
        if (c.kind == bo::app::Kind::Skip) continue;
        std::cout << bo::app::execute(*g, c) << '\n';
        if (check && bo::app::isUpdate(c.kind)) {
            std::string why;
            if (!g->checkInvariants(&why)) {
                std::cerr << "invariant violated after '" << line << "': " << why << '\n';
                return 3;
            }
        }
    }
    if (showCounters) {
        const bo::Counters& k = g->counters();
        std::cerr << "v_visited=" << k.v_visited << " edge_scan=" << k.edge_scan
                  << " v_reordered=" << k.v_reordered << " cp_v_updated=" << k.cp_v_updated
                  << " heap_ops=" << k.heap_ops << '\n';
    }
    return 0;
}
```

## A6. Replace `app/protocol.hpp`

`app/protocol.hpp`

```cpp
// app/protocol.hpp : text protocol of ./bin/run_ops.
// The grammar is specified in INTERFACE.md section 10.

#ifndef ONCE4
#define ONCE4

#include <string>
#include <climits>
#include "buildGraph.hpp"

namespace bo::app{
    enum class Kind { Skip, Task, Edge, Del, Dur, QLen, QPath, QOrder, QEf, QTopk, QCheck, Bad };

    struct Command {
        Kind kind = Kind::Skip;
        long long a = 0;
        long long b = 0;
    };
    Command parseLine(const std::string& line);

    std::string execute(BuildGraph& g, const Command& c);
    bool isUpdate(Kind k);
}
#endif
```

## A7. Replace `app/protocol.cpp`

`app/protocol.cpp`

```cpp
#include "protocol.hpp"

#include <cerrno>
#include <cstdlib>
#include <limits>
#include <vector>

namespace bo::app {
    std::vector<std::string> tokens (const std::string& line) {
        std::vector<std::string> t;
        std::size_t i = 0, n = line.size();
        while (i < n) {
            while (i < n && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) ++i;
            if (i >= n || line[i] == '#') break;
            std::size_t j = i;
            while (j < n && line[j] != ' ' && line[j] != '\t' && line[j] != '\r' && line[j] != '#') ++j;
            t.push_back(line.substr(i, j - i));
            i = j;
        }
        return t;
    }

    bool to_ll(const std::string& s, long long* out) {
        if (s.empty()) return 0;
        errno = 0;
        char* end = nullptr;
        long long x = std::strtoll(s.c_str(), &end, 10);
        if (errno != 0 || *end != '\0') return 0;
        *out = x;
        return 1;
    }

    bool fitsId(long long x) {
        return x >= 0 && x <= std::numeric_limits<NodeId>::max();
    }

    void appendList(std::string& s, const std::vector<NodeId>& v) {
        for (NodeId x : v) { 
            s += ' '; 
            s += std::to_string(x);
        }
    }

    Command parseLine(const std::string& line) {
        std::vector<std::string> t = tokens(line); 
        // split the input into tokens {"E", "2", "5"}
        Command c;
        if (t.empty()) return c;
        // in c.kind default value is Skip, so by default if nothing is given then no operation is performed on the thing
        c.kind = Kind::Bad; // Set Bad as the default status
        long long a = 0, b = 0;
        std::string op = t[0];
        // Now identify the operation
        if (op == "T" && t.size() == 2 && to_ll(t[1], &a)) {
            c.kind = Kind::Task; 
            c.a = a;
        } else if ((op == "E" || op == "D") && t.size() == 3 && to_ll(t[1], &a) && to_ll(t[2], &b)) {
            if (fitsId(a) && fitsId(b)) {
                c.kind = op == "E" ? Kind::Edge : Kind::Del;
                c.a = a;
                c.b = b;
            }
        } else if (op == "W" && t.size() == 3 && to_ll(t[1], &a) && to_ll(t[2], &b)) {
            if (fitsId(a)) {
                c.kind = Kind::Dur;
                c.a = a;
                c.b = b;
            }
        } else if (op == "Q" && t.size() >= 2) {
            // All query commands identify with Q - second token identifies what the query is
            /*  Q LEN	QLen	Get critical path length
                Q PATH	QPath	Get critical path
                Q ORDER	QOrder	Get topological order
                Q CHECK	QCheck	Check graph invariants
                Q EF 3	QEf	Earliest finish of task 3
                Q TOPK 5	QTopk	Get top 5 critical tasks */
            std::string q = t[1];
            if (q == "LEN" && t.size() == 2) c.kind = Kind::QLen;
            else if (q == "PATH" && t.size() == 2) c.kind = Kind::QPath;
            else if (q == "ORDER" && t.size() == 2) c.kind = Kind::QOrder;
            else if (q == "CHECK" && t.size() == 2) c.kind = Kind::QCheck;
            else if (q == "TOPK" && t.size() == 3 && to_ll(t[2], &a) && a >= 0 && a <= INT_MAX) {
                c.kind = Kind::QTopk;
                c.a = a;
            }
            else if (q == "EF" && t.size() == 3 && to_ll(t[2], &a) && fitsId(a)) {
                c.kind = Kind::QEf;
                c.a = a;
            }
        }
        return c;
    } 

    bool isUpdate(Kind k) {
        return k == Kind::Task || k == Kind::Edge || k == Kind::Del || k == Kind::Dur;
    }

    std::string execute(BuildGraph& g, const Command& c) {
        switch (c.kind) {
            case Kind::Skip: return "";
            case Kind::Bad:  return "BAD";
            case Kind::Task: return g.addTask(c.a) < 0 ? "BAD" : "OK";
            case Kind::Edge: return toString(g.addEdge((int)(c.a), (int)(c.b)));
            case Kind::Del:  return toString(g.removeEdge((int)(c.a), (int)(c.b)));
            case Kind::Dur:  return toString(g.setDuration((int)(c.a), c.b));
            case Kind::QLen: return "LEN " + std::to_string(g.criticalLen());
            case Kind::QPath: { 
                std::string s = "PATH"; 
                appendList(s, g.criticalPath()); 
                return s;
            }
            case Kind::QOrder: { 
                std::string s = "ORDER"; 
                appendList(s, g.topo_order()); 
                return s;
            }
            case Kind::QEf: {
                Weight x = g.earliest_finish((int)(c.a));
                return x < 0 ? "BAD" : "EF " + std::to_string(x);
            }
            case Kind::QTopk: { 
                std::string s = "TOPK"; 
                appendList(s, g.top_k_critical((int)(c.a))); 
                return s;
            }
            case Kind::QCheck: {
                std::string why;
                return g.checkInvariants(&why) ? "CHECK OK" : "CHECK FAIL " + why;
            }
        }
        return "BAD";
    }
}
```

## A8. Add `src/structB/struct_b_graph.cpp` (Structure B adapter)

Wraps Kedar's `IncrementalTopo` and adds the incremental critical path. Kedar and Atharva should own this file; `criticalLen()` is an O(V) scan, see section 3.9.

`src/structB/struct_b_graph.cpp`

```cpp
// src/structB/struct_b_graph.cpp : adapter that turns Kedar's IncrementalTopo (order engine)
// into a full bo::BuildGraph (order + incremental critical path). Written by the integrator;
// Kedar / Atharva own and may rewrite it.
//
// Critical path: after every accepted update, propagate ef from the changed vertex in
// topological order, using the team's own bench::BinaryHeap as a min-heap keyed by position.
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "../../bench/binary_heap.hpp"
#include "../../include/buildGraph.hpp"
#include "struct_b.hpp"

namespace bo {
namespace {

class StructBGraph final : public BuildGraph {
public:
    StructBGraph() {
        topo_ = std::make_unique<IncrementalTopo>(g_, c_);
        std::vector<NodeId> cycle;
        topo_->initialize(cycle);                       // empty graph: always succeeds
    }

    const char* name() override { return "B"; }

    NodeId addTask(Weight w) override {
        NodeId v = topo_->addTask(w);
        if (v < 0) return -1;
        ef_.push_back(w);
        pred_.push_back(-1);
        queued_.push_back(0);
        return v;
    }

    status addEdge(NodeId u, NodeId v) override {
        std::vector<NodeId> cycle;
        status s = topo_->addEdge(u, v, cycle);
        if (s == status::Ok) propagate(v);
        return s;
    }

    status removeEdge(NodeId u, NodeId v) override {
        status s = g_.removeEdge(u, v);                 // old order stays valid after a deletion
        if (s == status::Ok) propagate(v);
        return s;
    }

    status setDuration(NodeId v, Weight w) override {
        status s = g_.setWeight(v, w);
        if (s == status::Ok) propagate(v);
        return s;
    }

    int noTasks() override { return g_.noVertices(); }
    int noEdges() override { return g_.noEdges(); }
    std::vector<NodeId> topo_order() override { return topo_->order(); }

    Weight earliest_finish(NodeId v) override { return g_.valid(v) ? ef_[v] : -1; }

    Weight criticalLen() override {
        Weight best = 0;
        for (Weight x : ef_) best = std::max(best, x);   // O(V): see note in the integration guide
        return best;
    }

    std::vector<NodeId> criticalPath() override {
        std::vector<NodeId> path;
        if (ef_.empty()) return path;
        NodeId end = 0;
        for (NodeId v = 1; v < g_.noVertices(); ++v) if (ef_[v] > ef_[end]) end = v;
        for (NodeId x = end; x != -1; x = pred_[x]) path.push_back(x);
        std::reverse(path.begin(), path.end());
        return path;
    }

    std::vector<NodeId> top_k_critical(int k) override {
        std::vector<NodeId> ids(g_.noVertices());
        for (NodeId v = 0; v < g_.noVertices(); ++v) ids[v] = v;
        std::sort(ids.begin(), ids.end(), [&](NodeId a, NodeId b) {
            return ef_[a] != ef_[b] ? ef_[a] > ef_[b] : a < b;
        });
        if (k < 0) k = 0;
        if (static_cast<std::size_t>(k) < ids.size()) ids.resize(k);
        return ids;
    }

    Counters& counters() override { return c_; }
    void reset() override { c_ = Counters{}; }          // counters only (the engine holds a reference)

    bool checkInvariants(std::string* why) override {
        auto fail = [&](const std::string& m) { if (why) *why = m; return false; };
        if (!g_.checkInvariants(why)) return false;
        if (!topo_->validate()) return fail("T1-T4: maintained order is invalid");
        for (NodeId v = 0; v < g_.noVertices(); ++v) {
            Weight m = 0;
            for (NodeId p : g_.inNeighbours(v)) m = std::max(m, ef_[p]);
            if (ef_[v] != g_.weight(v) + m) return fail("C1: ef broken at " + std::to_string(v));
        }
        return true;
    }

private:
    struct Earlier {                                     // min-heap on topological position
        const IncrementalTopo* t;
        bool operator()(NodeId a, NodeId b) const { return t->position(a) < t->position(b); }
    };

    // Recompute ef from `seed`, in topological order; push successors only if ef changed.
    void propagate(NodeId seed) {
        bench::BinaryHeap<NodeId, Earlier> heap{Earlier{topo_.get()}};
        heap.push(seed); queued_[seed] = 1; ++c_.heap_ops;
        while (!heap.empty()) {
            NodeId x = heap.pop(); ++c_.heap_ops;
            queued_[x] = 0;
            ++c_.cp_v_updated;
            Weight best = 0;
            NodeId bp = -1;
            for (NodeId p : g_.inNeighbours(x)) {
                ++c_.edge_scan;
                if (bp == -1 || ef_[p] > best) { best = ef_[p]; bp = p; }
            }
            Weight nf = g_.weight(x) + best;
            pred_[x] = bp;
            if (nf == ef_[x]) continue;
            ef_[x] = nf;
            for (NodeId s : g_.outNeighbours(x)) {
                ++c_.edge_scan;
                if (!queued_[s]) { queued_[s] = 1; heap.push(s); ++c_.heap_ops; }
            }
        }
    }

    DiGraph g_;
    Counters c_;
    std::unique_ptr<IncrementalTopo> topo_;
    std::vector<Weight> ef_;
    std::vector<NodeId> pred_;
    std::vector<unsigned char> queued_;
};

}  // namespace

std::unique_ptr<BuildGraph> make_structB() { return std::make_unique<StructBGraph>(); }

}  // namespace bo
```

## A9. Add `src/structA/struct_a.cpp` (STAND-IN Structure A, Veer must replace)

`src/structA/struct_a.cpp`

```cpp
// src/structA/struct_a.cpp : STAND-IN Structure A written by the integrator because
// src/structA/ was empty. Veer (Structure A owner) must replace it with his own Kahn/DFS
// implementation (or review and adopt it), and be able to explain every line in the viva.
// Design = REPORT.md section 2: every edge change reruns Kahn + critical-path DP from scratch.
#include <algorithm>
#include <string>
#include <vector>

#include "../../include/buildGraph.hpp"
#include "../../include/graph.hpp"

namespace bo {
namespace {

class StructAGraph final : public BuildGraph {
public:
    const char* name() override { return "A"; }

    NodeId addTask(Weight w) override {
        NodeId v = g_.addVertex(w);
        if (v < 0) return -1;
        order_.push_back(v); ef_.push_back(w); pred_.push_back(-1);
        return v;
    }

    status addEdge(NodeId u, NodeId v) override {
        if (!g_.valid(u) || !g_.valid(v)) return status::Invalid;
        if (u == v) return status::Cycle;
        if (g_.hasEdge(u, v)) return status::Duplicate;
        g_.addEdge(u, v);
        if (!kahn()) { g_.removeEdge(u, v); return status::Cycle; }   // kahn() commits nothing on failure
        criticalPass();
        return status::Ok;
    }

    status removeEdge(NodeId u, NodeId v) override {
        status s = g_.removeEdge(u, v);
        if (s == status::Ok) { kahn(); criticalPass(); }
        return s;
    }

    status setDuration(NodeId v, Weight w) override {
        status s = g_.setWeight(v, w);
        if (s == status::Ok) criticalPass();               // order unchanged
        return s;
    }

    int noTasks() override { return g_.noVertices(); }
    int noEdges() override { return g_.noEdges(); }
    std::vector<NodeId> topo_order() override { return order_; }
    Weight earliest_finish(NodeId v) override { return g_.valid(v) ? ef_[v] : -1; }
    Weight criticalLen() override { Weight b = 0; for (Weight x : ef_) b = std::max(b, x); return b; }

    std::vector<NodeId> criticalPath() override {
        std::vector<NodeId> path;
        if (ef_.empty()) return path;
        NodeId end = 0;
        for (NodeId v = 1; v < g_.noVertices(); ++v) if (ef_[v] > ef_[end]) end = v;
        for (NodeId x = end; x != -1; x = pred_[x]) path.push_back(x);
        std::reverse(path.begin(), path.end());
        return path;
    }

    std::vector<NodeId> top_k_critical(int k) override {
        std::vector<NodeId> ids(g_.noVertices());
        for (NodeId v = 0; v < g_.noVertices(); ++v) ids[v] = v;
        std::sort(ids.begin(), ids.end(), [&](NodeId a, NodeId b) {
            return ef_[a] != ef_[b] ? ef_[a] > ef_[b] : a < b;
        });
        if (k < 0) k = 0;
        if (static_cast<std::size_t>(k) < ids.size()) ids.resize(k);
        return ids;
    }

    Counters& counters() override { return c_; }
    void reset() override { c_ = Counters{}; }

    bool checkInvariants(std::string* why) override {
        auto fail = [&](const std::string& m) { if (why) *why = m; return false; };
        if (!g_.checkInvariants(why)) return false;
        const int n = g_.noVertices();
        if (static_cast<int>(order_.size()) != n) return fail("T1: order has wrong size");
        std::vector<int> pos(n, -1);
        for (int i = 0; i < n; ++i) {
            NodeId v = order_[i];
            if (!g_.valid(v) || pos[v] != -1) return fail("T1: order is not a permutation");
            pos[v] = i;
        }
        for (NodeId u = 0; u < n; ++u)
            for (NodeId v : g_.outNeighbours(u))
                if (pos[u] >= pos[v]) return fail("T2: edge goes backwards in the order");
        for (NodeId v = 0; v < n; ++v) {
            Weight m = 0;
            for (NodeId p : g_.inNeighbours(v)) m = std::max(m, ef_[p]);
            if (ef_[v] != g_.weight(v) + m) return fail("C1: ef broken at " + std::to_string(v));
        }
        return true;
    }

private:
    bool kahn() {                                          // commits order_ only if acyclic
        const int n = g_.noVertices();
        std::vector<int> indeg(n);
        std::vector<NodeId> order;
        order.reserve(n);
        for (NodeId v = 0; v < n; ++v) {
            indeg[v] = static_cast<int>(g_.inNeighbours(v).size());
            if (indeg[v] == 0) order.push_back(v);
        }
        for (std::size_t h = 0; h < order.size(); ++h) {
            ++c_.v_visited;
            for (NodeId s : g_.outNeighbours(order[h])) {
                ++c_.edge_scan;
                if (--indeg[s] == 0) order.push_back(s);
            }
        }
        if (static_cast<int>(order.size()) != n) return false;
        c_.v_reordered += n;
        order_.swap(order);
        return true;
    }

    void criticalPass() {
        const int n = g_.noVertices();
        for (NodeId v : order_) {
            Weight best = 0; NodeId bp = -1;
            for (NodeId p : g_.inNeighbours(v)) {
                ++c_.edge_scan;
                if (bp == -1 || ef_[p] > best) { best = ef_[p]; bp = p; }
            }
            ef_[v] = g_.weight(v) + best;
            pred_[v] = bp;
            ++c_.cp_v_updated;
        }
        (void)n;
    }

    DiGraph g_;
    Counters c_;
    std::vector<NodeId> order_;
    std::vector<Weight> ef_;
    std::vector<NodeId> pred_;
};

}  // namespace

std::unique_ptr<BuildGraph> make_structA() { return std::make_unique<StructAGraph>(); }

}  // namespace bo
```

## A10. Replace the root `Makefile`

Convention: every `.cpp` in `src/structA/`, `src/structB/` and `oracle/` is library code; `app/*.cpp` builds `bin/run_ops`; `tests/test_*.cpp` become unit tests (except `test_bench.cpp`, which `bench/Makefile` handles); `tests/difftest.cpp` becomes `bin/difftest`. Recipe lines must start with a TAB.

`Makefile`

```make
# Top-level Makefile.  make = build, make test = everything, make clean.
#   bin/run_ops        evaluation binary (app/ + structures + oracle)
#   bin/difftest       differential test  (tests/difftest.cpp)
#   bin/tests/test_*   unit tests         (tests/test_*.cpp except test_bench.cpp)
#   bench/ keeps its own Makefile: `make bench` builds ../bin/bench, `make bench-test` runs its tests.
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
CPPFLAGS += -Iinclude -Iapp
SEED     ?= 20260928
OPS      ?= 1000000

LIB_SRC  := $(wildcard src/structA/*.cpp src/structB/*.cpp oracle/*.cpp)
LIB_OBJ  := $(patsubst %.cpp,build/%.o,$(LIB_SRC))
APP_OBJ  := $(patsubst %.cpp,build/%.o,$(wildcard app/*.cpp))
TEST_SRC := $(filter-out tests/test_bench.cpp,$(wildcard tests/test_*.cpp))
TEST_BIN := $(patsubst tests/%.cpp,bin/tests/%,$(TEST_SRC))

.PHONY: all test bench bench-test clean
all: bin/run_ops bin/difftest

bin/run_ops: $(APP_OBJ) $(LIB_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

bin/difftest: tests/difftest.cpp $(LIB_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@

bin/tests/%: tests/%.cpp $(LIB_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@

build/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

bench:
	$(MAKE) -C bench all

bench-test:
	$(MAKE) -C bench test smoke

test: all $(TEST_BIN)
	@for t in $(TEST_BIN); do echo "== $$t"; ./$$t || exit 1; done
	@echo "== difftest seed=$(SEED) ops=$(OPS)"; ./bin/difftest --seed $(SEED) --ops $(OPS) || exit 1
	@sh tests/smoke_run_ops.sh
	@$(MAKE) --no-print-directory bench-test
	@echo "ALL TESTS PASSED"

clean:
	rm -rf build bin

-include $(LIB_OBJ:.o=.d) $(APP_OBJ:.o=.d)
```

## A11. Add `tests/smoke_run_ops.sh`

`tests/smoke_run_ops.sh`

```sh
#!/bin/sh
# tests/smoke_run_ops.sh : end-to-end check of ./bin/run_ops for every structure
# (owner of the file: Darshik; Harshil owns the rest of tests/ and may extend it).
# Runs the protocol example from INTERFACE.md and a few malformed lines.
set -e
BIN=./bin/run_ops
[ -x "$BIN" ] || { echo "smoke: $BIN not built"; exit 1; }

IN=$(mktemp); EXP=$(mktemp); OUT=$(mktemp)
trap 'rm -f "$IN" "$EXP" "$OUT"' EXIT

printf '%s\n' \
  '# example' \
  'T 3' 'T 2' 'T 4' 'E 0 1' 'E 1 2' 'E 2 0' 'E 0 1' 'E 1 1' 'E 0 9' \
  'Q LEN' 'Q EF 2' 'Q EF 9' 'W 1 10' 'Q LEN' 'D 0 1' 'D 0 1' 'Q LEN' \
  'T -1' 'X 1' 'E 1' 'E a b' 'Q TOPK 2' 'Q CHECK' '' > "$IN"

printf '%s\n' \
  OK OK OK OK OK CYCLE DUP CYCLE BAD \
  'LEN 9' 'EF 9' BAD OK 'LEN 17' OK BAD 'LEN 14' \
  BAD BAD BAD BAD 'TOPK 2 1' 'CHECK OK' > "$EXP"

structures="A B oracle"
for s in $structures; do
  $BIN --structure "$s" --check < "$IN" > "$OUT"
  if ! diff -u "$EXP" "$OUT"; then echo "smoke: structure $s FAILED"; exit 1; fi
  echo "smoke: structure $s ok"
done
```

## A12. Add `tests/difftest.cpp` (differential test)

`tests/difftest.cpp`

```cpp
// tests/difftest.cpp : differential test. Drives Structure A, Structure B and the oracle with the
// same random operation sequence and compares them as INTERFACE.md section 5 says.
//   bin/difftest --seed 20260928 --ops 1000000
// Prints "DIFFTEST PASSED" and exits 0, or prints the first mismatch and exits 1.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../include/buildGraph.hpp"

using namespace bo;

static std::set<std::pair<NodeId, NodeId>> edges;     // shadow copy of the graph
static std::vector<Weight> wt;

// A returned critical path must follow existing edges and have total weight == length.
static bool pathOk(const std::vector<NodeId>& p, Weight len, std::string* why) {
    if (len == 0 && p.empty()) return true;
    if (p.empty()) { *why = "empty critical path"; return false; }
    Weight sum = 0;
    for (std::size_t i = 0; i < p.size(); ++i) {
        if (p[i] < 0 || static_cast<std::size_t>(p[i]) >= wt.size()) { *why = "path vertex out of range"; return false; }
        sum += wt[p[i]];
        if (i && !edges.count({p[i - 1], p[i]})) { *why = "path uses a missing edge"; return false; }
    }
    if (sum != len) { *why = "path weight " + std::to_string(sum) + " != length " + std::to_string(len); return false; }
    return true;
}

int main(int argc, char** argv) {
    unsigned long long seed = 20260928ULL, ops = 100000;
    for (int i = 1; i + 1 < argc; i += 2) {
        if (!std::strcmp(argv[i], "--seed")) seed = std::strtoull(argv[i + 1], nullptr, 10);
        else if (!std::strcmp(argv[i], "--ops")) ops = std::strtoull(argv[i + 1], nullptr, 10);
        else { std::fprintf(stderr, "usage: difftest [--seed S] [--ops N]\n"); return 2; }
    }
    std::mt19937_64 rng(seed);
    std::unique_ptr<BuildGraph> impl[3] = {make_oracle(), make_structA(), make_structB()};  // [0] = oracle
    const int kMaxV = 40;
    auto R = [&](long long lo, long long hi) { return lo + static_cast<long long>(rng() % static_cast<unsigned long long>(hi - lo + 1)); };

    for (unsigned long long step = 0; step < ops; ++step) {
        int V = impl[0]->noTasks();
        int kind = static_cast<int>(R(0, 99));
        std::string desc;
        status st[3];
        NodeId id[3] = {0, 0, 0};
        bool structural = true;

        if (V < 2 || (kind < 6 && V < kMaxV)) {                         // add task
            Weight w = R(0, 20) == 0 ? -1 : R(0, 9);
            desc = "T " + std::to_string(w);
            for (int i = 0; i < 3; ++i) id[i] = impl[i]->addTask(w);
            if (id[0] != id[1] || id[0] != id[2]) { std::printf("MISMATCH step %llu %s: ids differ\n", step, desc.c_str()); return 1; }
            if (id[0] >= 0) wt.push_back(w);
            structural = false;
        } else if (kind < 66) {                                          // insert edge
            NodeId u = static_cast<NodeId>(R(-1, V)), v = static_cast<NodeId>(R(-1, V));
            if (R(0, 3) != 0) { u = static_cast<NodeId>(R(0, V - 1)); v = static_cast<NodeId>(R(0, V - 1)); }
            desc = "E " + std::to_string(u) + " " + std::to_string(v);
            for (int i = 0; i < 3; ++i) st[i] = impl[i]->addEdge(u, v);
            if (st[0] == status::Ok) edges.insert({u, v});
        } else if (kind < 86) {                                          // delete edge
            NodeId u, v;
            if (!edges.empty() && R(0, 4) != 0) {
                auto it = edges.begin(); std::advance(it, R(0, static_cast<long long>(edges.size()) - 1));
                u = it->first; v = it->second;
            } else { u = static_cast<NodeId>(R(-1, V)); v = static_cast<NodeId>(R(-1, V)); }
            desc = "D " + std::to_string(u) + " " + std::to_string(v);
            for (int i = 0; i < 3; ++i) st[i] = impl[i]->removeEdge(u, v);
            if (st[0] == status::Ok) edges.erase({u, v});
        } else {                                                         // change duration
            NodeId v = static_cast<NodeId>(R(-1, V));
            Weight w = R(0, 25) == 0 ? -3 : R(0, 12);
            desc = "W " + std::to_string(v) + " " + std::to_string(w);
            for (int i = 0; i < 3; ++i) st[i] = impl[i]->setDuration(v, w);
            if (st[0] == status::Ok) wt[v] = w;
        }

        auto bad = [&](const std::string& m) {
            std::printf("MISMATCH at step %llu (seed %llu) after '%s': %s\n", step, seed, desc.c_str(), m.c_str());
            return 1;
        };
        if (structural && (st[0] != st[1] || st[0] != st[2]))
            return bad(std::string("status oracle=") + toString(st[0]) + " A=" + toString(st[1]) + " B=" + toString(st[2]));

        for (int i = 1; i < 3; ++i) {
            BuildGraph& g = *impl[i];
            if (g.noTasks() != impl[0]->noTasks() || g.noEdges() != impl[0]->noEdges()) return bad(std::string(g.name()) + ": size differs");
            if (g.criticalLen() != impl[0]->criticalLen()) return bad(std::string(g.name()) + ": criticalLen differs");
            for (NodeId v = 0; v < g.noTasks(); ++v)
                if (g.earliest_finish(v) != impl[0]->earliest_finish(v)) return bad(std::string(g.name()) + ": ef differs at " + std::to_string(v));
            std::string why;
            if (!g.checkInvariants(&why)) return bad(std::string(g.name()) + ": invariant: " + why);
            if (!pathOk(g.criticalPath(), g.criticalLen(), &why)) return bad(std::string(g.name()) + ": " + why);
            std::vector<Weight> a, b;                                   // top-k: compare multiset of ef
            for (NodeId x : g.top_k_critical(5)) a.push_back(g.earliest_finish(x));
            for (NodeId x : impl[0]->top_k_critical(5)) b.push_back(impl[0]->earliest_finish(x));
            if (a != b) return bad(std::string(g.name()) + ": top-k ef values differ");
        }
        std::string why;
        if (!impl[0]->checkInvariants(&why)) return bad("oracle invariant: " + why);
    }
    std::printf("DIFFTEST PASSED (seed %llu, %llu ops)\n", seed, ops);
    return 0;
}
```

## A13. Patch the benchmark (`git apply`)

Three files: `bench/bench_main.cpp` (selects the real or stand-in incremental backend and labels rows), `bench/Makefile` (a `real` target) and `bench/run_bench.sh` (uses it).

`bench/bench_main.cpp`

```diff
--- a/bench/bench_main.cpp
+++ b/bench/bench_main.cpp
@@ -32,6 +32,9 @@
 #include <vector>
 
 #include "backend.hpp"
+#ifdef BENCH_REAL_B
+#include "backend_real.hpp"
+#endif
 #include "counters.hpp"
 #include "critical_path.hpp"
 #include "csv_writer.hpp"
@@ -39,6 +42,13 @@
 #include "timer.hpp"
 
 using namespace bench;
+#ifdef BENCH_REAL_B
+using IncOrder = bench::real::IncrementalOrder;
+static const char* const kBackendLabel = "realB_standinA";
+#else
+using IncOrder = bench::ref::IncrementalOrder;
+static const char* const kBackendLabel = kBackendName;
+#endif
 
 namespace {
 
@@ -216,17 +226,17 @@
             for (int u = 0; u < g.n; ++u)
                 for (int v : g.out[u]) seen.insert(edge_key(u, v));
 
-            ref::IncrementalOrder inc(g);
+            IncOrder inc(g);
             std::mt19937_64 rng(seed ^ 0x9e3779b97f4a7c15ULL);
             std::vector<int> order;
             for (int step = 0; step < o.inserts; ++step) {
                 auto [u, v] = random_new_edge(gr.rank, label, seen, rng);
-                ref::IncrementalOrder::Stats st;
+                IncOrder::Stats st;
                 Timer t;
                 t.start();
                 auto res = inc.insert(u, v, st);
                 int64_t inc_ns = t.stop_ns();
-                if (res != ref::IncrementalOrder::Added)
+                if (res != IncOrder::Added)
                     fail("unexpected insert result " + std::to_string(static_cast<int>(res)) +
                          " (acyclic by construction)");
                 g.add_edge(u, v);
@@ -241,7 +251,7 @@
                 csv.row("%llu,%d,%d,%zu,%d,%d,%d,%d,%llu,%llu,%lld,%lld,%d,%s", (unsigned long long)seed, rep,
                         n, m0, step, u, v, st.reordered ? 1 : 0, (unsigned long long)st.affected_vertices,
                         (unsigned long long)st.affected_edges, (long long)inc_ns, (long long)full_ns,
-                        kCountersOn, kBackendName);
+                        kCountersOn, kBackendLabel);
             }
         }
         std::fprintf(stderr, "incr n=%d done\n", n);
@@ -263,8 +273,8 @@
         print_usage(stderr);
         return 2;
     }
-    std::fprintf(stderr, "backend: %s%s | counters %s | timer overhead ~%lld ns per measurement\n", kBackendName,
-                 std::strcmp(kBackendName, "standin") == 0 ? " (STAND-IN algorithms: results are not valid for the report)" : "",
+    std::fprintf(stderr, "backend: %s%s | counters %s | timer overhead ~%lld ns per measurement\n", kBackendLabel,
+                 std::strstr(kBackendLabel, "standin") != nullptr ? " (STAND-IN algorithms: results are not valid for the report)" : "",
                  kCountersEnabled ? "on" : "off", (long long)timer_overhead_ns());
     try {
         if (o.exp == "skew" || o.exp == "all") exp_skew(o);
```

`bench/Makefile`

```diff
--- a/bench/Makefile
+++ b/bench/Makefile
@@ -13,6 +13,12 @@
 
 all: $(BIN)/bench
 
+# bench with Kedar's real Structure B in the incr experiment (Structure A kernels are still stand-ins)
+real: $(BIN)/bench_real
+$(BIN)/bench_real: bench_main.cpp backend_real.hpp $(wildcard *.hpp) $(wildcard ../src/structB/*.hpp ../include/*.hpp)
+	@mkdir -p $(BIN)
+	$(CXX) $(CXXFLAGS) -DNDEBUG -DBENCH_REAL_B -I../include -o $@ bench_main.cpp ../src/structB/dfs.cpp ../src/structB/graph_state.cpp ../src/structB/pearce_kelly.cpp
+
 $(BIN)/bench: bench_main.cpp $(wildcard *.hpp)
 	@mkdir -p $(BIN)
 	$(CXX) $(CXXFLAGS) -DNDEBUG -o $@ bench_main.cpp
@@ -50,4 +56,4 @@
 clean:
 	rm -rf $(BIN)
 
-.PHONY: all timing test sanitize smoke clean
+.PHONY: all real timing test sanitize smoke clean
```

`bench/run_bench.sh`

```diff
--- a/bench/run_bench.sh
+++ b/bench/run_bench.sh
@@ -4,11 +4,11 @@
 set -euo pipefail
 cd "$(dirname "$0")/.."
 SEED=20260928
-make -C bench all
+make -C bench all real
 mkdir -p results/raw results/figures
 if [ "${1:-}" = "quick" ]; then
-    bin/bench --exp all --n 20000 --sizes 1000,10000 --reps 5 --inserts 200 --seed $SEED --out results/raw
+    bin/bench_real --exp all --n 20000 --sizes 1000,10000 --reps 5 --inserts 200 --seed $SEED --out results/raw
 else
-    bin/bench --exp all --n 100000 --sizes 1000,10000,100000 --reps 5 --inserts 1000 --seed $SEED --out results/raw
+    bin/bench_real --exp all --n 100000 --sizes 1000,10000,100000 --reps 5 --inserts 1000 --seed $SEED --out results/raw
 fi
 python3 bench/plot.py --raw results/raw --out results/figures
```

## A14. Add `bench/backend_real.hpp`

`bench/backend_real.hpp`

```cpp
// bench/backend_real.hpp -- Kedar's real Pearce-Kelly engine behind the same interface as
// ref::IncrementalOrder in backend.hpp (ctor(Graph), insert(u, v, Stats&), order(), position()).
// Include it and build with -DBENCH_REAL_B to measure the real Structure B in the "incr" experiment.
#pragma once
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "../src/structB/struct_b.hpp"
#include "counters.hpp"
#include "graph.hpp"

namespace bench {
namespace real {

class IncrementalOrder {
public:
    enum Result { Added, AlreadyPresent, WouldCreateCycle, SelfDependency };
    struct Stats {
        bool reordered = false;
        uint64_t affected_vertices = 0;  // |deltaF| + |deltaB|
        uint64_t affected_edges = 0;     // edges scanned inside the region
    };

    // Throws std::invalid_argument if g has a cycle (there is no order to maintain).
    explicit IncrementalOrder(const Graph& g) {
        for (int v = 0; v < g.n; ++v) dg_.addVertex(g.dur[v]);
        for (int u = 0; u < g.n; ++u)
            for (int v : g.out[u]) dg_.addEdge(u, v);
        topo_ = std::make_unique<bo::IncrementalTopo>(dg_, c_);
        std::vector<bo::NodeId> cycle;
        if (!topo_->initialize(cycle)) throw std::invalid_argument("IncrementalOrder: graph has a cycle");
        c_ = bo::Counters{};  // do not count the initial DFS as update work
    }

    const std::vector<int>& order() const {
        view_.assign(topo_->order().begin(), topo_->order().end());
        return view_;
    }
    int position(int v) const { return topo_->position(v); }

    Result insert(int u, int v, Stats& st) {
        st = Stats{};
        if (u == v) return SelfDependency;
        const bo::Counters before = c_;
        std::vector<bo::NodeId> cycle;
        bo::status s = topo_->addEdge(u, v, cycle);
        st.affected_vertices = c_.v_visited - before.v_visited;
        st.affected_edges = c_.edge_scan - before.edge_scan;
        st.reordered = c_.v_reordered > before.v_reordered;
        if (s == bo::status::Duplicate) return AlreadyPresent;
        BENCH_COUNT(affected_vertices, st.affected_vertices);
        BENCH_COUNT(affected_edges, st.affected_edges);
        return s == bo::status::Ok ? Added : WouldCreateCycle;
    }

private:
    bo::DiGraph dg_;
    bo::Counters c_;
    std::unique_ptr<bo::IncrementalTopo> topo_;
    mutable std::vector<int> view_;
};

}  // namespace real
}  // namespace bench
```

## A15. Replace `scripts/run_all.sh`

`scripts/run_all.sh`

```bash
#!/usr/bin/env bash
# scripts/run_all.sh -- one command: build, test, run the benchmarks, regenerate the figures.
#   scripts/run_all.sh          full run (n = 100000)
#   scripts/run_all.sh quick    smaller run for a quick check
set -euo pipefail
cd "$(dirname "$0")/.."

make clean
make
make test OPS="${OPS:-1000000}"
bench/run_bench.sh "${1:-}"
echo "run_all: done. Raw data in results/raw, figures in results/figures."
```

## A16. `.gitignore`

Add one line:

```text
build/
```
