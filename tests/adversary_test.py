#!/usr/bin/env python3
"""Replay all three assignment targets through A, B and the oracle."""
import subprocess


def run(args, data=None):
    return subprocess.run(args, input=data, text=True, capture_output=True, check=True).stdout


for family in ('chain_reorder', 'diamond', 'long_chain_cycle'):
    for k in (1, 2, 8):
        args = ['bin/adversary', family, str(k)]
        ops = run(args)
        assert ops == run(args), 'generator is not deterministic'
        outputs = [run(['bin/run_ops', '--structure', b, '--check'], ops)
                   for b in ('A', 'B', 'oracle')]
        assert outputs[0] == outputs[1] == outputs[2], (family, k, outputs)
        expected_len = {'chain_reorder': k+1, 'diamond': 2*k+1,
                        'long_chain_cycle': k+3}[family]
        assert outputs[0].endswith(f'LEN {expected_len}\nCHECK OK\n')
        assert outputs[0].splitlines().count('CYCLE') == (family == 'long_chain_cycle')
        assert all(line in ('OK', 'CHECK OK', 'CYCLE') or line.startswith('LEN ')
                   for line in outputs[0].splitlines())

        if family == 'chain_reorder':
            # Query actual positions after EVERY insertion, not search-visit totals.
            lines = ops.splitlines()
            setup_count = 2*k + k-1
            inspected = lines[:setup_count] + ['Q ORDER']
            for line in lines[setup_count:setup_count+k]:
                inspected.extend((line, 'Q ORDER'))
            output = run(['bin/run_ops', '--structure', 'B', '--check'],
                         '\n'.join(inspected)+'\n')
            orders = [list(map(int, line.split()[1:])) for line in output.splitlines()
                      if line.startswith('ORDER ')]
            assert len(orders) == k+1
            for before, after in zip(orders, orders[1:]):
                assert sum(a != b for a, b in zip(before, after)) == k+1

for args in ([], ['bad', '8'], ['diamond', '0'], ['chain_reorder', '1x'],
             ['long_chain_cycle', '-1'], ['diamond', '100001'],
             ['diamond', '8', '253'], ['diamond_toggle', '8'], ['chain_propagate', '8']):
    assert subprocess.run(['bin/adversary', *args], capture_output=True).returncode == 2
for k in range(7):
    assert f'Topological orders = {2**k}\n' in run(['bin/diamond_graph', str(k)])
for k, s in ((1, 0), (1, 1), (4, 3), (8, 8)):
    ops = run(['bin/chain_satellite', str(k), str(s)])
    outputs = [run(['bin/run_ops', '--structure', b, '--check'], ops)
               for b in ('A', 'B', 'oracle')]
    assert outputs[0] == outputs[1] == outputs[2]
    assert outputs[0].endswith(f'LEN {k + (s > 0)}\nCHECK OK\n')
for args in ([], ['0', '3'], ['4', '-1'], ['4x', '3'], ['100001', '1']):
    assert subprocess.run(['bin/chain_satellite', *args], capture_output=True).returncode == 2
print('ADVERSARY REPLAY TESTS PASSED: required families, actual moved positions, oracle agreement, diamond counts, invalid arguments')
