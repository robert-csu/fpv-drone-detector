#!/usr/bin/env python3
import argparse
import glob
import os
import re
import shutil
import subprocess
import tempfile
import time
from collections import Counter
from concurrent.futures import ProcessPoolExecutor

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = ['gcc', '-std=c17', '-O1', '-w']
SLOW = ('scenario_wobble', 'scenario_wifi', 'scenario_soak', 'scenario_backup', 'test_detect_offset',
        'test_detect_gate_property', 'scenario_digital', 'test_soak')
SWAPS = [(' <= ', ' < '), (' >= ', ' > '), (' < ', ' <= '), (' > ', ' >= '), (' == ', ' != '), (' != ', ' == '),
         (' && ', ' || '), (' || ', ' && '), (' + ', ' - '), (' - ', ' + '), ('++;', '--;')]


def test_sources(root):
    tests = sorted(glob.glob(root + '/tests/unit/test_*.c')) + sorted(glob.glob(root + '/tests/scenarios/scenario_*.c'))
    tests.sort(key=lambda t: any(s in os.path.basename(t) for s in SLOW))
    return tests


def compile_object(source, out, include):
    return subprocess.run(CC + ['-c', source, '-o', out, '-iquote', include], capture_output=True).returncode == 0


def name_of(path):
    return os.path.basename(path)[:-2]


def mutations(path):
    lines = open(path).read().split('\n')
    for number, line in enumerate(lines):
        code = line.split('//')[0]
        if code.strip().startswith('#include'):
            continue
        changes = []
        for old, new in SWAPS:
            for match in re.finditer(re.escape(old), code):
                changes.append((old.strip() + ' -> ' + new.strip(), line[:match.start()] + new + line[match.end():]))
        if path.endswith('config.h'):
            match = re.match(r'(#define \w+\s+\(?-?)(\d+)', code)
            if match and 'HIST_BINS' not in code:
                value = int(match.group(2))
                for other in (value + 1, value * 2 if value else 1):
                    changes.append(('%d -> %d' % (value, other), line[:match.start(2)] + str(other) + line[match.end(2):]))
        for what, changed in changes:
            yield number + 1, what, line.strip(), '\n'.join(lines[:number] + [changed] + lines[number + 1:])


def run_mutant(job):
    work, limits, file_name, number, what, text, mutated = job
    folder = tempfile.mkdtemp(dir=work + '/mutants')
    result = lambda status: (file_name, number, what, text, status)
    try:
        shutil.copytree(work + '/core', folder + '/core')
        shutil.copytree(work + '/tests', folder + '/tests')
        open(folder + '/core/' + file_name, 'w').write(mutated)
        header = file_name.endswith('.h')
        objects = []
        for source in sorted(glob.glob(work + '/core/*.c')):
            name = name_of(source)
            if header or name + '.c' == file_name:
                out = folder + '/' + name + '.o'
                if not compile_object(folder + '/core/' + name + '.c', out, folder + '/core'):
                    return result('invalid')
                objects.append(out)
            else:
                objects.append(work + '/base/' + name + '.o')
        for test in test_sources(folder):
            test_object = work + '/base/' + name_of(test) + '.o'
            if header:
                test_object = folder + '/' + name_of(test) + '.o'
                if not compile_object(test, test_object, folder + '/core'):
                    return result('invalid')
            program = folder + '/t'
            if subprocess.run(['gcc', test_object] + objects + ['-lm', '-o', program], capture_output=True).returncode:
                return result('invalid')
            try:
                if subprocess.run([program], capture_output=True, timeout=limits[name_of(test)]).returncode:
                    return result('killed')
            except subprocess.TimeoutExpired:
                return result('killed')
        return result('survived')
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def baseline(work):
    limits = {}
    for test in test_sources(work):
        name = name_of(test)
        objects = [work + '/base/' + name_of(c) + '.o' for c in glob.glob(work + '/core/*.c')]
        program = work + '/base/' + name
        subprocess.run(['gcc', work + '/base/' + name + '.o'] + objects + ['-lm', '-o', program], check=True)
        started = time.time()
        if subprocess.run([program], capture_output=True).returncode:
            raise SystemExit('fails before any mutation: ' + name)
        limits[name] = max(60.0, 20.0 * (time.time() - started))
    return limits


def main():
    parser = argparse.ArgumentParser(description='mutation test core/ in a temporary copy')
    parser.add_argument('files', nargs='*', help='names such as app.c; default is all of core/*.c and config.h')
    parser.add_argument('--limit', type=int, help='run only the first N mutants')
    args = parser.parse_args()

    with tempfile.TemporaryDirectory() as work:
        shutil.copytree(REPO + '/core', work + '/core')
        shutil.copytree(REPO + '/tests', work + '/tests')
        os.makedirs(work + '/base')
        os.makedirs(work + '/mutants')
        for source in glob.glob(work + '/core/*.c') + test_sources(work):
            if not compile_object(source, work + '/base/' + name_of(source) + '.o', work + '/core'):
                raise SystemExit('does not compile before mutation: ' + source)

        limits = baseline(work)
        print('every test passes unmutated', flush=True)
        names = args.files or sorted(os.path.basename(p) for p in glob.glob(work + '/core/*.c')) + ['config.h']
        jobs = [(work, limits, name) + m for name in names for m in mutations(work + '/core/' + name)]
        jobs = jobs[:args.limit]
        print('mutants:', len(jobs), flush=True)
        with ProcessPoolExecutor(max(1, (os.cpu_count() or 2) - 2)) as pool:
            results = list(pool.map(run_mutant, jobs))

    counts = Counter(r[4] for r in results)
    tested = counts['killed'] + counts['survived']
    print(dict(counts))
    if tested:
        print('score: %.1f%%' % (100.0 * counts['killed'] / tested))
    for file_name, number, what, text, status in results:
        if status == 'survived':
            print('%s:%d  [%s]  %s' % (file_name, number, what, text[:100]))


if __name__ == '__main__':
    main()
