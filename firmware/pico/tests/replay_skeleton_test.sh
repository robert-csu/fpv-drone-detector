#!/usr/bin/env bash

replay="$1/replay"
rc=0

note() { echo "replay skeleton FAIL: $1" >&2; rc=1; }

expect_reject() {
    out=$(printf '%s\n' "$2" | "$replay" 2>&1 >/dev/null); code=$?
    [ "$code" -ne 0 ] || note "$1: exited 0, should reject"
    [ -n "$out" ] || note "$1: rejected without a diagnostic"
}

expect_output() {
    out=$(printf "$2" | "$replay" 2>&1); code=$?
    [ "$code" -eq 0 ] || note "$1: exited $code"
    [ "$out" = "$3" ] || note "$1: printed '$out', expected '$3'"
}

expect_reject "negative first field"    '-5,1,2'
expect_reject "negative second field"   '1,-2,3'
expect_reject "negative third field"    '1,2,-3'
expect_reject "plus sign"               '+5,1,2'
expect_reject "leading space"           ' 5,1,2'
expect_reject "trailing garbage"        '1,2,3xyz'
expect_reject "too many fields"         '1,2,3,4'
expect_reject "too few fields"          '5,1'
expect_reject "one field"               '5'
expect_reject "empty first field"       ',1,2'
expect_reject "empty last field"        '1,2,'
expect_reject "decimal number"          '1.5,2,3'
expect_reject "letters"                 'abc,def,ghi'
expect_reject "wrong separator"         '1;2;3'
expect_reject "hex"                     '0x10,2,3'

expect_output "zeros"                   '0,0,0\n'               '0,IDLE'
expect_output "max u32 timestamp"       '4294967295,1,2\n'      '4294967295,IDLE'
expect_output "ADC range values"        '10,0,4095\n'           '10,IDLE'
expect_output "leading zeros"           '007,1,2\n'             '7,IDLE'
expect_output "windows out of order"    '500,1,2\n100,1,2\n'    $'500,IDLE\n100,IDLE'
expect_output "same timestamp twice"    '5,1,2\n5,1,2\n'        $'5,IDLE\n5,IDLE'
expect_output "no trailing newline"     '0,690,690'             '0,IDLE'
expect_output "Windows line endings"    '0,690,690\r\n'         '0,IDLE'
expect_output "only blank lines"        '\n\n\n'                ''

out=$(printf '0,1,2\nbad\n200,1,2\n' | "$replay" 2>/dev/null); code=$?
[ "$code" -ne 0 ] || note "bad line mid-stream exited 0"
[ "$out" = "0,IDLE" ] || note "output before the bad line was '$out', expected '0,IDLE'"

n=$(seq 0 100 99900 | sed 's/$/,690,690/' | "$replay" | wc -l)
[ "$n" -eq 1000 ] || note "1000 windows produced $n output lines"

long=$(head -c 500 /dev/zero | tr '\0' '1')
expect_reject "line longer than buffer" "$long,1,2"

long=$(head -c 400 /dev/zero | tr '\0' '0')
out=$(printf '5,1,%s\n' "$long" | "$replay" 2>/dev/null); code=$?
[ "$code" -ne 0 ] || note "over-long line exited 0"
[ -z "$out" ] || note "over-long line was partly processed: '$out'"

exit $rc