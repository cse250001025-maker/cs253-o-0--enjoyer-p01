### Metric 1 · Static ordering kernels

| Tasks | α | Kernel | Runs | Mean edges | Mean max in-degree | Mean ms |
| --- | --- | --- | --- | --- | --- | --- |
| 100000 | 0.00 | A_kahn_heap | 5 | 400000 | 16 | 5.765 |
| 100000 | 0.00 | A_kahn_queue | 5 | 400000 | 16 | 4.064 |
| 100000 | 0.00 | B_dfs | 5 | 400000 | 16 | 4.120 |
| 100000 | 0.50 | A_kahn_heap | 5 | 400000 | 632 | 5.912 |
| 100000 | 0.50 | A_kahn_queue | 5 | 400000 | 632 | 3.727 |
| 100000 | 0.50 | B_dfs | 5 | 400000 | 632 | 4.188 |
| 100000 | 1.00 | A_kahn_heap | 5 | 400000 | 28569 | 6.151 |
| 100000 | 1.00 | A_kahn_queue | 5 | 400000 | 28569 | 3.521 |
| 100000 | 1.00 | B_dfs | 5 | 400000 | 28569 | 3.194 |
| 100000 | 1.50 | A_kahn_heap | 5 | 400000 | 88813 | 4.787 |
| 100000 | 1.50 | A_kahn_queue | 5 | 400000 | 88813 | 2.202 |
| 100000 | 1.50 | B_dfs | 5 | 400000 | 88813 | 2.100 |
| 100000 | 2.00 | A_kahn_heap | 5 | 400000 | 99841 | 4.350 |
| 100000 | 2.00 | A_kahn_queue | 5 | 400000 | 99841 | 2.014 |
| 100000 | 2.00 | B_dfs | 5 | 400000 | 99841 | 1.845 |

### Edge insertions · Mean µs per update

| Tasks | Backend | Samples | Metric 1 ordering only | Metric 2 ordering phase | Metric 2 critical-path phase | Metric 2 complete |
| --- | --- | --- | --- | --- | --- | --- |
| 1000 | A | 5000 | 20.616 | 20.025 | 19.361 | 39.385 |
| 1000 | B | 5000 | 0.353 | 0.303 | 0.263 | 0.566 |
| 10000 | A | 5000 | 473.829 | 476.232 | 427.805 | 904.038 |
| 10000 | B | 5000 | 2.510 | 3.065 | 1.312 | 4.376 |
| 100000 | A | 5000 | 5798.848 | 5766.639 | 4902.578 | 10669.216 |
| 100000 | B | 5000 | 14.609 | 14.687 | 1.662 | 16.349 |

The insertion table uses steps sampled by both backends. The CSV includes all B timings.
