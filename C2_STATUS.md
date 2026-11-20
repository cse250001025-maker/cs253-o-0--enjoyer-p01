# C2 acceptance through the C3 checkpoint

`make c2` passed on 20 November 2026 in a fresh source-only temporary snapshot.
The missing checker from the previous submission-preparation commit was restored
in `7739771`; the earlier documentation alone was not reproducible.

- A, B and independent oracle built from source.
- Insertion-only and mixed modes each passed 100000 generated updates plus 24
  initial task creations; seed 20260928; backends oracle,A,B.
- Storage, shared heaps/CP, protocol, B/oracle units, rejected-update regression,
  reset, production benchmark smoke, and generated adversarial replay tests passed.
- Evidence: `results/checkpoints/c2/latest/status.json`, `tests.log`, `build.log`,
  `source-sha256.json`, and `environment.json`.
- Reproduce with `make c2`. Success ends with `C2 PASSED` and the evidence path.

No old checkpoint date or earlier reviewed submission is manufactured. The c2
tag is created during this C3 preparation to identify the cumulative accepted
state; c2 and c3 may point to the same commit. The existing c1 tag is preserved.
GitHub privacy was checked; collaborator membership and peer review are not
certified by these tests.
