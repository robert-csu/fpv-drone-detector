#!/usr/bin/env bash

cd "$(dirname "$0")/.." || exit 1
build=build
fail=0

run(){
    local name="$1"
    shift
    if("$@")
    then
        echo "PASS $name"
    else
        echo "FAIL $name"
        fail=1
    fi
}

core_rules() { ! grep -nE '\b(malloc|calloc|realloc|free)[[:space:]]*\(|#include[[:space:]]*[<"](pico|hardware)/' core/*.c core/*.h; }

run "core rules (no heap, no pico includes)" core_rules
run "harness self-test" tests/selftest/run_selftest.sh "$build"

for t in "$build"/test_* "$build"/scenario_*
do
    [ -x "$t" ] && run "$(basename "$t")" "$t"
done

run "replay tests" tests/replay_skeleton_test.sh "$build"

if [ "$fail" -eq 0 ]
then
    echo "ALL TESTS PASSED"
else
    echo "TESTS FAILED"
fi
exit "$fail"