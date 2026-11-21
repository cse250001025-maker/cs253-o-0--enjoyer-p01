# Adversarial inputs for Project 1

Owner: Abhishek Hadke (250001001), Adversary role, derivation D5.

The assignment asks for three cases: a DAG with exponentially many valid orders,
a cycle reachable through a long chain, and insertions that cause large
reordering. This folder generates those three cases for the app.

## Build

Run all commands from the project root, where `Makefile` is:

```bash
make app adversary
```

## 1. Chain satellites: force large reordering

`chain_satellite.cpp` creates a chain of `k` tasks and `s` isolated extra tasks
called satellites. Every task takes 1 time unit. It then adds an edge from each
satellite to the chain's head. An arrow means the left task must finish first.

For `k=4`, `s=3`, the final graph is:

```text
4 --+
5 --+--> 0 --> 1 --> 2 --> 3
6 --+
```

### Run it in the app

```bash
./bin/chain_satellite 4 3 > /tmp/chain.ops
cat /tmp/chain.ops
./bin/run_ops --structure B --check --counters < /tmp/chain.ops
./bin/run_ops --structure A --check --counters < /tmp/chain.ops
./bin/run_ops --structure oracle --check < /tmp/chain.ops
```

Arguments are `chain_size satellite_count`; chain size is 1–100000 and satellite
count is 0–100000. All three app runs should end with:

```text
LEN 5
CHECK OK
```

`OK` means a task or edge was accepted. `LEN 5` means one satellite followed by
four chain tasks takes 5 time units. The satellites run in parallel. In general,
length is `k+1` if `s > 0`, otherwise `k`.

### What to analyse

B starts with tasks in creation order. In this example its order changes as follows:

```text
Before satellite insertions: 0 1 2 3 4 5 6
After E 4 0:                4 0 1 2 3 5 6
After E 5 0:                4 5 0 1 2 3 6
After E 6 0:                4 5 6 0 1 2 3
```

Every insertion changes the positions of all four chain tasks and the new
satellite: 5 moved vertices each time. To inspect the final order and path:

```bash
{ cat /tmp/chain.ops; printf 'Q ORDER\nQ PATH\nQ EF 3\n'; } | ./bin/run_ops --structure B --check
```

Expect `EF 5`. A critical path starts at a satellite and follows tasks 0,1,2,3.
A and B may return different valid orders or tied critical paths.

`--counters` prints cumulative work to stderr. `v_reordered` includes setup;
`cp_v_updated` counts finish-time processing, which is a different operation.
Only the first satellite raises the chain's finish times; every satellite still
forces order repair in this construction.

### D5 proof: Θ(V) moved vertices per insertion

Choose `s=k`, so `V=2k`. Before inserting satellite `k+j`, B's order is:
previously attached satellites, the k chain vertices, then unattached satellites.
The new satellite lies after the chain but must precede its head. B's forward
search finds the entire chain; its backward search finds only the new satellite.
Its repair places that satellite before the chain and shifts every chain vertex
by one position. Previously attached satellites stay in place. Thus exactly
`k+1` vertices move on each of k insertions, which is Θ(V) per insertion and
Θ(V²) in total. The same form of order holds for the next insertion, proving
this by induction.

This statement applies to the implemented Pearce–Kelly repair with the app's
creation-order initialization. It is not a lower bound for every valid starting
order or every incremental algorithm. Loading the graph through B's bulk DFS
constructor can give a different starting order.

## 2. Diamonds: exponentially many valid orders

`diamond_graph.cpp` draws `k` serial diamonds. Each diamond splits into two
parallel branch tasks and joins at the next connector. For `k=2`:

```text
    0
   / \
  3   5
   \ /
    1
   / \
  4   6
   \ /
    2
```

### Run the diagram program

```bash
./bin/diamond_graph 2
```

Expect 7 vertices, 8 edges, `Topological orders = 4`, and `Expected = 4`.
The program enumerates orders for `k <= 9`; larger inputs use the formula.

### Run the same graph in the app

The diagram is not app input. Generate task/edge commands with:

```bash
./bin/adversary diamond 2 > /tmp/diamond.ops
./bin/run_ops --structure B --check < /tmp/diamond.ops
./bin/run_ops --structure A --check < /tmp/diamond.ops
./bin/run_ops --structure oracle --check < /tmp/diamond.ops
```

All runs should end with `LEN 5` and `CHECK OK`. Every task has duration 1;
a critical path visits all three connectors and one branch per diamond.
In general there are `3k+1` vertices, `4k` edges, and critical length `2k+1`.

### D5 proof: exactly 2^k valid orders

Each diamond's connector must precede both branch tasks, and both branches must
precede the next connector. Therefore diamonds cannot interleave. Within each
diamond, either branch task can come first: two choices. These choices are
independent across k diamonds, giving exactly `2^k` topological orders. Since
`V=3k+1`, this is exponential in V. Counting all orders is exponential; computing
one topological order or the critical path does not require enumerating them.

## 3. Long chain followed by a cycle

`./bin/adversary long_chain_cycle k` creates k lead-in vertices followed by
three more vertices. It first builds one acyclic chain, then attempts an edge
from the last vertex back to vertex k. For `k=4`:

```text
0 --> 1 --> 2 --> 3 --> 4 --> 5 --> 6
                      ^           |
                      +-----------+
```

The actual cycle is `4 -> 5 -> 6 -> 4`. Vertices 0–3 are only the route into it
and must not appear in the reported cycle witness.

### Run it in the app

```bash
./bin/adversary long_chain_cycle 4 > /tmp/cycle.ops
./bin/run_ops --structure B --check < /tmp/cycle.ops
./bin/run_ops --structure A --check < /tmp/cycle.ops
./bin/run_ops --structure oracle --check < /tmp/cycle.ops
```

After the setup's `OK` replies, expect:

```text
CYCLE
LEN 7
CHECK OK
```

The closing edge is rejected, so the app retains the original seven-task DAG.
The CLI prints the status `CYCLE`; it currently does not print the actual cycle
vertices. The tests below inspect the backend witnesses directly to check them.

## Verify your part

```bash
make adversary-test
```

This checks all three generators against A, B and the independent oracle. It
also checks diamond counts, invalid arguments, actual moved positions after
every reordering insertion, and agreement with B's `v_reordered` counter.
Cycle-witness checks cover A, B, both Kahn modes, DFS and the oracle, including
a graph of 100000 vertices with a three-vertex cycle after a long lead-in.

## What the files do

| File | Purpose |
| --- | --- |
| `chain_satellite.cpp` | Command-line program for a chain with a chosen satellite count. |
| `diamond_graph.cpp` | Draw diamonds and verify their order count for small k. |
| `generate.cpp` | Build `bin/adversary`, which emits app input for any of the three required cases. |
| `workloads.hpp` | Shared graph definitions and command printing, so generators and tests use the same inputs. |

Generic usage: `./bin/adversary FAMILY k`, where `FAMILY` is `chain_reorder`,
`diamond`, or `long_chain_cycle`. `k` is 1–100000.
`chain_reorder k` is the same graph as `chain_satellite k k`. No random seed is
needed because these constructions are deterministic. Use small examples with
the deliberately slow oracle; full app replay also includes graph setup costs.

The old duration-update experiments are retained separately in
`bench/c3_workloads.hpp` for reproducing the team's historical C3 measurements.
They are not part of these three required generators.
