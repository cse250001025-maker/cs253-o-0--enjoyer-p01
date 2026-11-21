# Tool use and AI disclosure

## Team contributions

Our team developed the core implementation of the build-ordering and critical-path project. The contributions documented in [REPORT.md](REPORT.md#1-team-and-contributions) and the repository history include Structure A’s Kahn-based topological ordering, Structure B’s iterative DFS and Pearce–Kelly reordering, the shared graph interface and CLI, the correctness oracle and differential tests, the indexed heap and benchmark calibration, and the initial adversarial generators. The report records the module responsibilities and representative commits.

## AI assistance

The recorded AI assistance was concentrated in C2 and C3 integration and submission preparation. We used ChatGPT/Codex for bug fixes, build and test checks, and repetitive experiment and documentation work. At C3, it also produced code for replayable workloads and the paired A/B benchmark harness.

| Tool and stage | Used by | What the tool produced or changed | Follow-up changes and checks |
| --- | --- | --- | --- |
| ChatGPT/Codex, C2 preparation. Model and version unrecorded. | Darshik requested assistance. | Helped repair the shared API and CLI and integrate fixes supplied in `fixes_D2.zip`. Also assisted with build and test scripts, demo preparation, and submission documentation. Affected areas include `include/`, `app/`, `tests/`, `Makefile`, and `scripts/`. | A fresh source snapshot was built and tested. C2 logs record the commands and results. Individual edits and manual reviews of the AI-assisted changes are unconfirmed. |
| Codex (GPT-6-based agent), C3 preparation, 20 November 2026 | Requested by the repository user under the local Git identity Abhishek. | Audited the checkpoint against the assignment, implemented replayable adversarial workloads in `adversary/` and the paired harness in `bench/adversarial.cpp`, added replay tests, repaired `make c2`, and automated experiment runs and SVG plotting. Also assisted with report updates, counter predictions, and checkpoint evidence. | During verification, the expected replay output was corrected to `CHECK OK`, and the benchmark counter calculation was fixed to account for both forward and backward scheduling passes. Small workloads were replayed through A, B, and the oracle. The fresh-source differential tests ran 100,000 updates per mode, and C3 logs retain the five-run measurements. These are recorded test runs and corrections. Individual manual edits and reviews are unconfirmed. |
| Codex (GPT-6-based agent), adversary scope revision, 21 November 2026 | Requested by Abhishek in this session. | Compared Project 1 with the supplied assignment; replaced the current generator families with chain reordering, static diamonds and a long-chain-cycle case; shared the chain definition; moved historical C3 workloads to `bench/c3_workloads.hpp`; added per-insertion movement and cycle-witness tests; rewrote the adversary README with commands and D5 arguments and updated root usage. | `make test OPS=1000 SEED=7` passed, including the new movement checks and the 100000-vertex cycle-witness case. The relocated historical benchmark produced 90 rows satisfying its original counter predictions. Original chain/satellite direction and unit durations were retained; search counts were replaced by actual position comparisons in the new tests. Student review and edits have not been confirmed. |


The C3 prediction and automation work is recorded in commits `8caf185` and `7739771`. Commit `d2a7908` records the published measurements, figures, and checkpoint evidence. The [C2 logs](results/checkpoints/c2/latest/) and [C3 logs](results/checkpoints/c3/latest/) retain the build, test, and experiment records.

## Other tools

| Tool and version | Where and how it was used |
| --- | --- |
| g++ 15.2.0, GNU Make 4.4.1, Python 3.14.4, and Bash | Built the earlier C2 source snapshot and ran the checkpoint checks. The environment and results are recorded in the C2 artifacts at commit `ec937b2`. |
| g++ 13.3.0, GNU Make 4.3, Python 3.12.3, and Bash | Built the project, ran the refreshed C2 checks and C3 benchmarks, and generated SVG plots from the raw CSVs. The current checkpoint directories contain the environment records. |
| NumPy and SciPy | Used by `bench/calibrate.py` for the historical benchmark cost-model fitting documented in `REPORT.md`. |
| Git and GitHub | Tracked module and checkpoint changes, preserved the original C1 cost model, and hosted the repository, branches, and tags. |