#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."

out=build/coverage
mkdir -p "$out/obj" "$out/bin"
find "$out" -name '*.gcda' -delete

for f in core/*.c; do
    gcc -std=c17 -O0 -g --coverage -c "$f" -o "$out/obj/$(basename "$f" .c).o"
done

failed=0
for t in tests/unit/test_*.c tests/scenarios/scenario_*.c; do
    name=$(basename "$t" .c)
    gcc -std=c17 -O1 -w "$t" "$out"/obj/*.o --coverage -lm -o "$out/bin/$name"
    "$out/bin/$name" > /dev/null 2>&1 || { echo "FAILED $name"; failed=1; }
done
gcc -std=c17 -O0 -w tools/replay.c "$out"/obj/*.o --coverage -lm -o "$out/replay"
tests/replay_skeleton_test.sh "$out" || failed=1

python3 -I tools/coverage_report.py "$out/obj" core
exit "$failed"
