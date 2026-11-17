#!/usr/bin/env bash
# Reproducible final engineering checks. See the logs, not just console summaries.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
out=results/verification/latest
mkdir -p "$out"
run() {
    local name=$1; shift
    echo "Running $name ..."
    if "$@" > "$out/$name.log" 2>&1; then
        echo "$name: PASS"
    else
        code=$?
        echo "$name: FAIL ($code); see $out/$name.log" >&2
        tail -n 30 "$out/$name.log" >&2
        return "$code"
    fi
}
run million make test OPS=1000000 SEED=20260928
run seed7 ./bin/difftest --ops 100000 --seed 7 --mixed
run seed253 ./bin/difftest --ops 100000 --seed 253 --mixed
run ubsan make sanitize OPS=1000
# LeakSanitizer is unsupported under tracing in this environment; preserve this qualification.
run asan env ASAN_OPTIONS=detect_leaks=0 make sanitize SANITIZER=address OPS=1000
run demo bash scripts/demo.sh
run whitespace git diff --check
python3 - <<'PY'
import hashlib,json,pathlib,platform,subprocess
out=pathlib.Path('results/verification/latest')
paths=[p for folder in ('include','app','src','tests','bench','scripts','demo') for p in pathlib.Path(folder).rglob('*') if p.is_file()]
def command(args):
    return subprocess.run(args,check=True,capture_output=True,text=True).stdout.strip()
record=dict(platform=platform.platform(),compiler=command(['g++','--version']),revision=command(['git','rev-parse','HEAD']),status=command(['git','status','--short']),source_hashes={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths},notes='All commands succeeded; exact options in scripts/verify.sh. ASan leak detection disabled. Benchmark counters enabled; production smoke only. No official submission approval.')
(out/'environment.json').write_text(json.dumps(record,indent=2)+'\n')
PY
echo "ALL ENGINEERING CHECKS PASSED: $out"
