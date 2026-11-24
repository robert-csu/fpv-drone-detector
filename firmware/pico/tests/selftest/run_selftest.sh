#!/usr/bin/env bash

build="$1" # Build directory
rc=0 # Return code

note() { echo "selftest FAIL: $1" >&2; rc=1; } # Note failure

# pass.c
out=$("$build/selftest_pass" 2>&1)
code=$?
[ "$code" -eq 0 ] || note "pass fixture exited $code"
[ -z "$out" ] || note "pass fixture produced output: $out"

# fail.c
out=$("$build/selftest_fail" 2>&1)
code=$?
[ "$code" -ne 0 ] || note "fail fixture exited 0"
n=$(printf '%s\n' "$out" | grep -c 'failed')
[ "$n" -eq 2 ] || note "fail fixture reported $n failures, expected 2"
printf '%s\n' "$out" | grep -q '1 + 1 == 3' || note "failure message lacks the expression text"

# empty.c
out=$("$build/selftest_empty" 2>&1)
code=$?
[ "$code" -ne 0 ] || note "empty fixture exited $code"

exit $rc
