# Tools used

| Tool/version | Used by | Used for | Files affected | Verified/reviewed |
| --- | --- | --- | --- | --- |
| Codex (GPT-6-based agent), 20 November 2026 | Requested by repository user; local Git identity Abhishek | C3 audit against supplied guidelines, generators, paired experiment harness, C2 script repair, SVG plotting, report and checkpoint automation | adversary/workloads.hpp, adversary/generate.cpp, bench/adversarial.cpp, tests/adversary_test.py, scripts/check_c2.py, scripts/run_c3.py, scripts/plot_c3.py, scripts/run_all.sh, Makefile, README.md, REPORT.md, checkpoint status/prediction documents | Small inputs replayed through A/B/oracle; fresh-source 100k-update tests; five-run production experiments and counter predictions; actual results in checkpoint logs. Human review is not claimed. |
| g++ 13.3.0, GNU Make, Python 3.12.3, Bash, Git; exact versions in C3 environment.json | Local C3 execution | Builds, source-only tests, paired measurements, dependency-free SVG generation and prediction history | bin/ (ignored), results/raw/, results/figures/, results/checkpoints/ | Raw hashes, source hashes, commands, CPU/cache details and run status retained |
| ChatGPT/Codex; model/version not independently recorded | Requests from Darshik in this conversation; other individual use not verified | Shared API/CLI repair, W2 archive integration, tests/build/demo and c2 preparation | include/, app/, tests/, Makefile, scripts/, documentation; earlier benchmark tooling | Automated evidence retained; individual human adoption/review must be confirmed by owners |
| g++ 15.2.0, Make 4.4.1, Python 3.14.4, Bash | Earlier verification environment, retained from c2 preparation | Compile and execute tests, source snapshot and evidence | Generated bin/ and results/checkpoints/c2/ outputs | Actual commands/versions in c2 logs/environment |
| Git | Existing repository history and local inspection | Preserve original c1 model, inspect branch/tag/history and working changes | No history rewrite, fabricated identity or automatic release | Remote collaborators, PR reviews and verified account emails not independently checked |

## Representative prompts

- 16–17 November 2026: “fix all the code that is broken in this section” (shared-interface/application/build ownership table).
- 17 November 2026: integrate a friend's fixes_D2.zip while preserving the current repo; later correct the repository destination to cs253-o-0--enjoyer-p01.
- 20 November 2026: “Now ready the whole submission for tag c2 whatever is required fill in and do all of the work”.
- 20 November 2026: “see this file this is the submission doc for the project complete the project up till the c3 tag full work should be done” (CS253_MA253_Submission_Guidelines.pdf supplied).

Prior team tools beyond this conversation must be added by the people who used them. This file does not certify that every AI suggestion was reviewed or that passing tests prove all inputs correct. Derivation ownership/authorship and historical assistance need human verification; no author names, approvals or backdated records are manufactured.
