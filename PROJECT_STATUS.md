# Directory status — 16 November 2026

| Directory/file    | Current verified state                                                                                  | Remaining work                                                                                                                                            |
| ----------------- | ------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| include/          | Shared graph/API/types build and are exercised by checks                                                | Signed int64 path-sum representability remains an assumption; no cross-backend overflow policy                                                            |
| app/              | A/B/oracle CLI passes smoke checks                                                                      | Authoritative evaluation format and any required extra interactive commands need official requirements                                                    |
| src/structA/      | Production full scheduling and Kahn kernels integrated                                                  | Owner review; no final large-scale performance claim                                                                                                      |
| src/structB/      | Incremental order/EF integrated; reset regressions pass                                                 | Owner review; counter-free instrumentation mode not implemented                                                                                           |
| oracle/           | Unit tests and counters-only reset pass                                                                 | Independent algorithm must remain independent of production helpers                                                                                       |
| tests/            | Root suite works again; all three backends enabled; million mixed updates passed                        | More seeds/mutation/reduction evidence and final sanitizer environment validation are not claimed complete                                                |
| bench/            | The main benchmark times production A/B ordering and eager critical-path update phases. The mixed-update smoke runner validates outside timing. | Production counters remain enabled. |
| scripts/          | run_all.sh quick/full builds/tests, generates real smoke CSV/summary/SVG/provenance and fails on errors | full increases correctness count, not benchmark scale; final experiment configurations/model freeze pending                                               |
| results/          | Task 4 data, calibration inputs and model, and final benchmark and integration evidence are bundled. | Adversarial and batch crossover measurements are outside these runs. |
| docs/derivations/ | Existing D3.pdf preserved; D4/D5 TeX present                                                            | D1/D2/D6 material and finalized correctly named six PDFs; statements, identities, compilation and human review required                                   |
| docs/slides/      | Absent                                                                                                  | Actual assignment format/content and presentation assembly pending                                                                                        |
| REPORT.md         | Production complexity models, calibrated coefficients, holdout results, and prediction history are documented. | Course template and human review remain separate. |
| TOOLS.md          | Actual assistance disclosure populated                                                                  | Owners must verify historical assistance and review/adoption; no fabricated authorship                                                                    |
| adversary/        | Deliberately untouched, as requested                                                                    | Excluded from this task                                                                                                                                   |

## Historical smoke and sanitizer checks

- `./scripts/run_all.sh quick`: exit 0; root checks and both 1,000-update differential modes, oracle/A/B. The first attempt exposed a permission failure launching tests/smoke_bench.sh; its Makefile invocation now uses bash and the rerun passed.
- Actual A/B benchmark: 128 vertices, 500 generated mixed updates, five repetitions; setup/query/validation/output excluded from timed intervals, production counters and per-operation clock overhead included. No speedup/generalization claim.
- `./bin/difftest --ops 1000000 --seed 20260928 --mixed`: exit 0; 1,000,024 operations including task setup, oracle/A/B.
- `make sanitize OPS=1000`: exit 0, UBSan; includes maintained correctness and both differential modes.
- `git diff --check`: passed. `adversary/` has no diff.

Evidence: results/smoke/quick/tests.log, build.log, updates.csv, summary.csv, updates.svg, provenance.json, million.log, ubsan.log. These are executed results, not completion of all course gates. No ASan rerun, leak-freedom, final release approval, mutation checks or final submission readiness is claimed in this turn. No commits or publication performed.
