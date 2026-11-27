#!/usr/bin/env python3
import glob
import json
import os
import subprocess
import sys

objects, sources = sys.argv[1], sys.argv[2]
total = [0, 0, 0, 0]
missed = []

print('%-16s %-18s %s' % ('file', 'lines', 'branches'))
for source in sorted(glob.glob(sources + '/*.c')):
    out = subprocess.run(['gcov', '--json-format', '--stdout', '-b', '-o', objects, source],
                         capture_output=True, text=True, check=True).stdout
    for entry in json.loads(out)['files']:
        if os.path.basename(entry['file']) != os.path.basename(source):
            continue
        lines = entry['lines']
        hit = sum(1 for l in lines if l['count'] > 0)
        branches = [b for l in lines for b in l['branches']]
        taken = sum(1 for b in branches if b['count'] > 0)
        missed += ['%s:%d' % (os.path.basename(source), l['line_number']) for l in lines if l['count'] == 0]
        for i, v in enumerate((hit, len(lines), taken, len(branches))):
            total[i] += v
        text = '%5.1f%% (%d/%d)' % (100.0 * taken / len(branches), taken, len(branches)) if branches else '-'
        print('%-16s %5.1f%% (%d/%d)    %s' % (os.path.basename(source), 100.0 * hit / len(lines), hit, len(lines), text))

print('%-16s %5.1f%% (%d/%d)    %5.1f%% (%d/%d)' % ('TOTAL', 100.0 * total[0] / total[1], total[0], total[1],
                                                    100.0 * total[2] / total[3], total[2], total[3]))
print('lines never run:', ', '.join(missed) if missed else 'none')
