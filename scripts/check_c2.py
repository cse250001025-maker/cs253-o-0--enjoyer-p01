#!/usr/bin/env python3
"""Build/test a source-only snapshot and retain auditable C2 evidence."""
import hashlib
import json
import platform
import shutil
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def output(args):
    return subprocess.run(args, cwd=ROOT, text=True, capture_output=True, check=True).stdout.strip()

def main():
    out = ROOT / 'results/checkpoints/c2/latest'
    out.mkdir(parents=True, exist_ok=True)
    start = time.monotonic()
    checks = []
    hashes = {}
    with tempfile.TemporaryDirectory(prefix='cs253-c2-') as directory:
        snapshot = Path(directory)
        for folder in ('include', 'src', 'app', 'oracle', 'tests', 'adversary', 'bench', 'scripts', 'demo'):
            shutil.copytree(ROOT / folder, snapshot / folder,
                            ignore=shutil.ignore_patterns('__pycache__', '*.pyc'))
        for name in ('Makefile', 'README.md', 'INTERFACE.md', 'REPORT.md', 'TOOLS.md'):
            shutil.copy2(ROOT / name, snapshot / name)
        for p in sorted(snapshot.rglob('*')):
            if p.is_file(): hashes[str(p.relative_to(snapshot))] = hashlib.sha256(p.read_bytes()).hexdigest()
        for name, args in [('build', ['make', 'all']),
                           ('tests', ['make', 'test', 'OPS=100000', 'SEED=20260928'])]:
            print(f'C2 source-only snapshot: {name}', flush=True)
            with (out / f'{name}.log').open('w') as log:
                result = subprocess.run(args, cwd=snapshot, stdout=log, stderr=subprocess.STDOUT)
            checks.append(dict(name=name, command=args, exit_code=result.returncode))
            if result.returncode: break
    passed = len(checks) == 2 and all(c['exit_code'] == 0 for c in checks)
    if passed:
        log = (out/'tests.log').read_text()
        passed = 'ALL ROOT TESTS PASSED' in log and sum(
            line.startswith('PASS seed=20260928 operations=100024 backends=oracle,A,B mode=')
            for line in log.splitlines()) == 2
    (out/'source-sha256.json').write_text(json.dumps(hashes, indent=2)+'\n')
    environment = dict(platform=platform.platform(), compiler=output(['g++','--version']),
                       make=output(['make','--version']), python=platform.python_version(),
                       parent_commit=output(['git','rev-parse','HEAD']),
                       worktree_status=output(['git','status','--short']),
                       note='Source-only working-copy snapshot; hashes identify tested files. No GitHub review claim.')
    (out/'environment.json').write_text(json.dumps(environment, indent=2)+'\n')
    status = dict(status='passed' if passed else 'failed', seed=20260928,
                  generated_updates_per_mode=100000, seconds=round(time.monotonic()-start,3), checks=checks)
    (out/'status.json').write_text(json.dumps(status, indent=2)+'\n')
    print(f'C2 {status["status"].upper()}: {out.relative_to(ROOT)}')
    return 0 if passed else 1

if __name__ == '__main__':
    raise SystemExit(main())
