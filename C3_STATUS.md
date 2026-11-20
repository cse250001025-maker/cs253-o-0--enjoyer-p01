# C3 checkpoint acceptance

Completed locally on 20 November 2026, on `adversary/c3-submission`.

| Requirement through C3 | Delivered evidence |
| --- | --- |
| C1 team/roles and common interface | README.md, INTERFACE.md; original c1 tag preserved |
| C1 model retained; C3 prediction precedes measurement | docs/checkpoints/c1_predicted_cost.md; docs/checkpoints/c3_predictions.md committed at 8caf18505e6d3b78e90e6e8022258a259081d6d8 |
| C2 implementations and 100000-update differential acceptance | make c2; C2_STATUS.md; results/checkpoints/c2/latest/ |
| Adversarial input generators | adversary/workloads.hpp and generate.cpp; root build targets; three replayable workload families and oracle replay tests |
| First measurements with raw data | results/raw/adversarial.csv (90 rows), incr.csv (1920 rows), skew.csv (75 rows); five runs per point, seeds recorded |
| Figures and spread | Eleven SVGs, summary.csv and prediction_checks.csv in results/figures/; labels, units, legends, sample-SD whiskers and source captions |
| Predictions compared with measurements | Overlaid CP/search count predictions; all 165 per-run checks supported; measured runtime reversals discussed in REPORT.md |
| Reproduction and provenance | make c3 or scripts/run_all.sh c3; source/data hashes, CPU/cache, tool versions and exit codes in results/checkpoints/c3/latest/ |
| AI/tool disclosure | TOOLS.md records actual assistance and representative request |

The final `make c3` run passed in 54.342 seconds on the recorded machine. This
includes fresh-source C2 acceptance, building, all measurements and figures.
`make figures` regenerates the figures from retained raw data without rerunning
measurements. Counter comparisons are prior predictions; no fitted time curve
is misrepresented as a prediction. Historical calibration remains labelled.

## Tags and external submission state

Annotated `c2` and `c3` tags identify this cumulative checkpoint commit, created
during this preparation; they do not imply separate earlier submissions.
`c1` is unchanged. Publication can be checked with `git ls-remote --tags origin`;
the peeled c3 reference must match `git rev-parse c3^{commit}`. The C3 work is on
a separate module branch; no direct default-branch push, force push, history
rewrite or fabricated peer approval is part of this checkpoint preparation.

The connected GitHub repository was confirmed private before publication.
Instructor membership/username and actual peer review still need the team's
GitHub evidence; the supplied document leaves the instructor account unspecified.
The separately published project description and official hidden-test protocol
were not supplied, so their unknown requirements cannot be certified.

REPORT.pdf, presentation slides, final-scale acceptance and the final tag are
later-checkpoint deliverables. Existing individual derivations are retained
without claiming independent verification of student authorship.
