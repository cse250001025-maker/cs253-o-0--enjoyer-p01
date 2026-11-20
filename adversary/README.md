# Replaying the C3 adversaries

Build with `make adversary`. Generate with
`bin/adversary FAMILY k seed > /tmp/adversary.ops` and replay with
`bin/run_ops --structure A|B|oracle --check < /tmp/adversary.ops`.
The oracle is deliberately slow; use small k for oracle validation.

`workloads.hpp` is shared by the CLI generator and `bench/adversarial.cpp`,
so measurements and replayable inputs use the same graph and update definitions.
The seed chooses a positive duration increment for chain satellites. Repeated
runs reconstruct fresh backends, and setup is not part of update timing.

| FAMILY | Initial graph | Updates | Target |
| --- | --- | --- | --- |
| chain_reorder | k-node unit chain, k isolated satellites | chain tail -> each satellite in increasing ID order | B's reverse DFS initialization places satellites before the chain. Each next insertion searches the chain and one satellite. |
| chain_propagate | Same chain; satellites have strictly increasing positive durations | each satellite -> chain head | Each new predecessor raises all k chain finish times. |
| diamond_toggle | k serial diamonds, all unit durations | 32 alternations of source duration 2,1 | All 3k+1 EFs change per update; frontier merges exercise propagation deduplication. |

Bounds and prior numeric predictions are in
`docs/checkpoints/c3_predictions.md`. The reorder argument depends on the
documented initial DFS order. A different initialization may change the affected
region; this workload does not establish a lower bound for every dynamic
topological algorithm or every valid starting order.

The generic CLI builds the initial graph by replaying E commands. Production B
appends newly created tasks in ID order, whereas the benchmark bulk constructor
starts with a DFS order. Both are correct; CLI replay checks semantics and the
benchmark tests the explicitly stated DFS-initialized search prediction. Do not
use CLI replay timing as an exact reproduction of the bulk-initialized benchmark.

Legacy tools remain available: `bin/chain_satellite k s` emits unit-duration
satellite insertions (only the first may propagate through the whole chain), and
`bin/diamond_graph k` draws the graph and enumerates orders for small k.
The new propagation family uses increasing durations to avoid claiming full
propagation for later tied insertions. Inputs are generated from parameters;
large operation streams are not committed.
