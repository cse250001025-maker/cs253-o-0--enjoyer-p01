#!/usr/bin/env python3
"""Replay generated adversaries through A, B and the independent oracle."""
import subprocess

def run(args, data=None):
    return subprocess.run(args, input=data, text=True, capture_output=True, check=True).stdout

for family in ('chain_reorder', 'chain_propagate', 'diamond_toggle'):
    for k in (1, 2, 8):
        for seed in (7, 253):
            args = ['bin/adversary', family, str(k), str(seed)]
            ops = run(args)
            assert ops == run(args), 'generator is not deterministic'
            outputs = [run(['bin/run_ops', '--structure', b, '--check'], ops)
                       for b in ('A', 'B', 'oracle')]
            assert outputs[0] == outputs[1] == outputs[2], (family, k, outputs)
            assert all(x in ('OK', 'CHECK OK') or x.startswith('LEN ') for x in outputs[0].splitlines())
            if family == 'diamond_toggle':
                assert f'LEN {2*k+1}\n' in outputs[0]
            if family == 'chain_propagate':
                weights = [int(line.split()[1]) for line in ops.splitlines() if line.startswith('T ')]
                assert f'LEN {max(weights)+k}\n' in outputs[0]
for args in ([], ['bad', '8', '7'], ['diamond_toggle', '0', '7'],
             ['chain_reorder', '1x', '7'], ['chain_propagate', '8', '-1']):
    assert subprocess.run(['bin/adversary', *args], capture_output=True).returncode == 2
for k in range(7):
    assert f'Topological orders = {2**k}\n' in run(['bin/diamond_graph', str(k)])
ops = run(['bin/chain_satellite', '8', '8'])
assert run(['bin/run_ops', '--structure', 'A', '--check'], ops) == run(
    ['bin/run_ops', '--structure', 'oracle', '--check'], ops)
print('ADVERSARY TESTS PASSED: generated streams, oracle agreement, diamond counts and invalid arguments')
