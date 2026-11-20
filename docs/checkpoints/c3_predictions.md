# C3 predictions, specified before the new measurements

Scope: production A (heap Kahn and full scheduling) versus production B
(Pearce-Kelly and incremental scheduling). Historical calibration is not a
prediction of these measurements. The original c1 draft is retained separately.

The experiment uses sizes k = 64, 256, 1024; five runs with seeds
20260928 through 20260932. Setup and validation are excluded from timed updates;
counters and steady-clock reads are included. Backend execution order alternates.
No machine-specific time constants are predicted or fitted for this checkpoint.

## Predictions and falsifiable counter checks

1. **chain_reorder**: a k-vertex chain and k isolated satellites. Insert
   tail -> satellite in ascending satellite-ID order. With B's initial reverse
   DFS order the next satellite precedes the chain. Each insertion searches at
   least k chain vertices and one satellite; total search visits are at least
   k(k+1). This exercises the large affected region term, rather than promising
   that B must be slower than A. V=2k, initial E=k-1, updates=k.
2. **chain_propagate**: the same graph, inserting satellite -> head, with
   strictly increasing positive satellite durations. Every insertion raises the
   head's EF and all k chain EFs. B performs exactly k propagation pops per
   update, or k^2 in total. A also recomputes every task. B's heap work means
   a small-region speedup is not guaranteed. V=2k, initial E=k-1, updates=k.
3. **diamond_toggle**: k serial diamonds, V=3k+1, E=4k, unit durations.
   Alternate source duration 2 and 1 for 32 updates. Every vertex's EF changes
   once per update, so B performs exactly 32(3k+1) propagation pops. The number
   of topological orders is 2^k, but each schedule has critical length 2k+w(0).
   The exponential order count does not imply exponential scheduling time.

A's accepted insertions perform one full scheduling pass: V CP vertices per
update. Its duration changes do the same. Compare these exact CP counts and
the search lower bound with measurements on the same axes. Time curves show
measured means and sample standard deviations over five runs. For random
acyclic insertions, expect smaller affected regions and a B advantage, but
report any mismatch. Static queue Kahn and DFS have linear scan counts; heap
Kahn adds heap operations. Skew can affect time even at fixed V and E.

## Revised cost model

A insertion: O(D + V + E + V log V), with D the duplicate lookup scan.
A duration update: Theta(V+E). B insertion: O(D + delta_E + delta_V
log(1+delta_V) + sigma_E + sigma_V log(1+sigma_V) + U log(1+V)).
B duration update drops the ordering terms. U counts changed EFs; sigma_V
counts propagation pops. Bounds are envelopes, not numerical time forecasts.
The exact operation counts above are the preregistered numeric predictions.
