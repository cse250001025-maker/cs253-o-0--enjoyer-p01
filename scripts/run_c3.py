#!/usr/bin/env python3
"""C3 acceptance, paired measurements, figures and machine/source provenance."""
import hashlib
import json
import os
import platform
import subprocess
import time
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def main():
    os.chdir(ROOT)
    raw = Path('results/raw')
    evidence = Path('results/checkpoints/c3/latest')
    raw.mkdir(parents=True, exist_ok=True)
    evidence.mkdir(parents=True, exist_ok=True)
    start = time.monotonic()
    def output(args):
        return subprocess.run(args, text=True, capture_output=True, check=True).stdout.strip()
    prediction_commit = output(['git','log','-1','--format=%H','--','docs/checkpoints/c3_predictions.md'])
    committed = subprocess.check_output(['git','show',prediction_commit+':docs/checkpoints/c3_predictions.md'])
    if committed != Path('docs/checkpoints/c3_predictions.md').read_bytes():
        raise RuntimeError('Commit the C3 prediction plan before measuring')
    checks = []
    env = dict(started_at_utc=datetime.now(timezone.utc).isoformat(), platform=platform.platform(),
               compiler=output(['g++','--version']), make=output(['make','--version']), python=platform.python_version(),
               cpu=output(['lscpu']), flags='-std=c++17 -O2 -Wall -Wextra -Wpedantic (root); -std=c++17 -O2 -Wall -Wextra (bench)',
               prediction_commit=prediction_commit, parent_commit=output(['git','rev-parse','HEAD']),
               seeds=list(range(20260928,20260933)), repetitions=5,
               note='Counters enabled, setup/validation outside timing. Per-update clock overhead included. Shared host; no CPU pinning. Working-copy hashes identify sources.')
    try:
        def run(name,args,destination):
            print(f'C3 {name}: {" ".join(args)}', flush=True)
            with Path(destination).open('w') as log:
                if destination.endswith('.csv'):
                    with (evidence/f'{name}.log').open('w') as err:
                        result = subprocess.run(args,stdout=log,stderr=err)
                else: result = subprocess.run(args,stdout=log,stderr=subprocess.STDOUT)
            checks.append(dict(name=name,command=args,exit_code=result.returncode))
            if result.returncode: raise RuntimeError(f'{name} failed: see {destination}')
        run('c2',['python3','scripts/check_c2.py'],str(evidence/'c2.log'))
        run('build',['make','all'],str(evidence/'build.log'))
        run('adversarial',['bin/adversarial_bench'],str(raw/'adversarial.csv'))
        run('random',['bin/bench','--exp','incr','--sizes','128,512,2048','--inserts','128','--reps','5','--full-every','1','--seed','20260928','--out',str(raw)],str(evidence/'random.log'))
        run('static',['bin/bench','--exp','skew','--n','10000','--reps','5','--seed','20260928','--out',str(raw)],str(evidence/'static.log'))
        run('figures',['python3','scripts/plot_c3.py'],str(evidence/'figures.log'))
        status = 'passed'
    except Exception:
        status = 'failed'
        raise
    finally:
        hashes = {}
        for folder in ('include','src','app','oracle','tests','adversary','bench','scripts'):
            for p in sorted(Path(folder).rglob('*')):
                if p.is_file() and '__pycache__' not in str(p): hashes[str(p)] = hashlib.sha256(p.read_bytes()).hexdigest()
        hashes['Makefile'] = hashlib.sha256(Path('Makefile').read_bytes()).hexdigest()
        env['source_sha256'] = hashes
        env['data_sha256'] = {str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(raw.glob('*.csv'))}
        env['elapsed_seconds'] = round(time.monotonic()-start,3)
        (evidence/'environment.json').write_text(json.dumps(env,indent=2)+'\n')
        (evidence/'status.json').write_text(json.dumps(dict(status=status, checks=checks),indent=2)+'\n')
    print(f'C3 PASSED in {env["elapsed_seconds"]} s; raw CSVs in {raw}; figures in results/figures')

if __name__ == '__main__': main()
