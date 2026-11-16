# Task 5 final audit

The eight rows below are the acceptance checks derived from the Task 5 request. The supplied repository did not contain a separate numbered eight-item rubric.

| # | Requirement | Result | Evidence |
|---:|---|:---:|---|
| 1 | Locate and update D5 and the analysis report | PASS | `docs/derivations/D5_250004008.tex` and `REPORT.md` contain the derivation and measured analysis. |
| 2 | Identify B as Pearce–Kelly and label static DFS separately | PASS | D5 and the report distinguish dynamic ordering from DFS initialization and the static timing baseline. |
| 3 | Derive incremental critical-path propagation complexity | PASS | D5 accounts for processed tasks, scanned edges, propagation queue size, and changed finish values. |
| 4 | Derive indexed-heap complexity | PASS | D5 explains direct indexing, inverse-map maintenance, bounded sifts, constant-time maximum lookup, and linear space. The controlled fit used the production heap. |
| 5 | Preserve original predictions alongside the revisions | PASS | The two original files match the Task 4 archive byte for byte. The revised D5 and report map all six original predictions to revised claims and evidence. |
| 6 | Calibrate individual coefficients and document measured support | PASS | Task 4 timing, deterministic replay features, and a separate size/density sweep yield seven phase/kernel fits and a controlled key-update fit. The held-out errors, boundary coefficients, and untested predictions are documented. A rerun reproduced `model.json` byte for byte. |
| 7 | Run `make integration-test` | PASS | Exit 0. Both A/B/oracle differential modes passed 100,000 generated updates each, with 24 additional setup operations per mode. |
| 8 | Rerun and verify the production benchmark | PASS | Exit 0. All 75 static and 15,000 insertion records use `real_structures`. The complete phase durations add exactly, and Task 4's non-timing fields reproduce. |

Task 4 supported the measured random-insertion speedup at all three sizes. It did not validate adversarial or batch crossover predictions. The original joint skew timing prediction failed on Task 4's queue data. The final repeat served as verification and was held outside calibration.

The integration and benchmark runs used arm64 macOS and Apple Clang 21.0.0. D5 source passed structural checks. No TeX engine was available in this environment for a PDF build.
