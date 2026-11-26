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

# stream <count> <front> <back>: prints <count> lines t_ms,front,back, 100 ms apart
stream() {
    local i
    for ((i = 0; i < $1; i++)); do printf '%d,%d,%d\n' $((i * 100)) "$2" "$3"; done
}

# stream_gap <count> <front> <back> <front_gap> <back_gap>: like stream, with the two gap fields
stream_gap() {
    local i
    for ((i = 0; i < $1; i++)); do printf '%d,%d,%d,%d,%d\n' $((i * 100)) "$2" "$3" "$4" "$5"; done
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
# Sprint 1: a loud window is now WATCH, not IDLE
expect_output "ADC range values"        '10,0,4095\n'           '10,WATCH'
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

# Sprint 1: end to end through the detector
# 30 loud windows: the 29th is WATCH, the 30th is ALERT
out=$(stream 30 1714 1714 | "$replay" 2>&1)
[ "$(printf '%s\n' "$out" | sed -n '29p')" = "2800,WATCH" ] || note "window 29 should be WATCH"
[ "$(printf '%s\n' "$out" | sed -n '30p')" = "2900,ALERT" ] || note "window 30 should be ALERT"

# the back sector alone is enough
out=$(stream 1 856 1714 | "$replay" 2>&1)
[ "$out" = "0,WATCH" ] || note "back sector alone: '$out'"

# a quiet window after a loud one drops back to IDLE
out=$(printf '0,1714,1714\n100,856,856\n' | "$replay" 2>&1)
[ "$out" = $'0,WATCH\n100,IDLE' ] || note "loud then quiet: '$out'"

# values above 4095 are accepted (the detector clamps them), but a mean must fit 16 bits
expect_output "above 12-bit range"      '0,65535,0\n'           '0,WATCH'
expect_reject "front too large"         '0,65536,0'
expect_reject "back too large"          '0,0,70000'

expect_output "explicit zero gap"         '0,1714,1714,0,0\n'        '0,WATCH'
expect_output "gap at the limit"          '0,1714,1714,50,50\n'      '0,WATCH'
expect_output "gap above the limit"       '0,1714,1714,51,51\n'      '0,IDLE'
expect_output "all gap"                   '0,1714,1714,1000,1000\n'  '0,IDLE'
expect_output "front louder and bursty"   '0,1714,900,500,0\n'       '0,IDLE'
expect_output "back louder and bursty"    '0,900,1714,0,500\n'       '0,IDLE'
expect_output "quiet sector bursty"       '0,1714,900,0,900\n'       '0,WATCH'
expect_output "mixed 3 and 5 fields"      '0,1714,1714\n100,1714,1714,100,100\n'  $'0,WATCH\n100,IDLE'
expect_reject "six fields"                '0,1,2,3,4,5'
expect_reject "trailing comma"            '0,1,2,3,4,'
expect_reject "empty gap fields"          '0,1,2,,'
expect_reject "negative gap"              '0,1,2,-1,0'
expect_reject "front gap too large"       '0,1,2,1001,0'
expect_reject "back gap too large"        '0,1,2,0,1001'

expect_output "quiet level under bursts"  '0,2000,856,500,0,1800,0,10\n'   '0,WATCH'
expect_output "no quiet level"            '0,2000,856,500,0,0,0,10\n'      '0,IDLE'
expect_output "dropped window"            '0,1714,1714,0,0,0,0,0\n'        '0,IDLE'
expect_output "status lines are skipped"  '# blocks=1000 lost=0\n0,856,856\n'      '0,IDLE'
dead='0,0,0,1000,1000,0,0,10,1,1\n'
expect_output "both sectors dead"         "$dead$dead$dead$dead$dead"            $'0,IDLE\n0,IDLE\n0,IDLE\n0,IDLE\n0,DEGRADED'
flat='0,1800,856,0,1000,1800,856,10,1,0\n'
out=$(for i in 1 2 3 4 5 6 7 8; do printf "$flat"; done | "$replay" 2>&1 | tail -1)
[ "$out" = "0,IDLE" ] || note "a flat sector must be ignored: '$out'"
expect_reject "flat flag too large"       '0,1,2,0,0,0,0,10,2,0'
expect_reject "time too big"              '4294967296,856,856'
expect_reject "front wraps to loud"       '0,4294969010,4294969010'
expect_reject "gap wraps to zero"         '0,856,856,4294967296,0'
expect_output "largest time"              '4294967295,856,856\n'     '4294967295,IDLE'
expect_reject "empty middle field"        '0,,856'
expect_reject "seven fields"              '0,1,2,3,4,5,6'
expect_reject "nine fields"               '0,1,2,0,0,0,0,10,1'
expect_reject "quiet too large"           '0,1,2,0,0,70000,0,10'
expect_reject "too many blocks"           '0,1,2,0,0,0,0,11'

# 30 loud windows: continuous alerts at the 30th, bursty never does
out=$(stream_gap 30 1714 1714 0 0 | "$replay" 2>&1)
[ "$(printf '%s\n' "$out" | sed -n '30p')" = "2900,ALERT" ] || note "continuous 5-field stream should ALERT at window 30"
out=$(stream_gap 30 1714 1714 51 51 | "$replay" 2>&1)
[ "$(printf '%s\n' "$out" | grep -c ALERT)" -eq 0 ] || note "bursty stream must never ALERT"

# the trend rule is gated too: the same rising ramp, bursty versus continuous
ramp() {
    local i
    for ((i = 0; i < 150; i++)); do printf '%d,%d,%d,%d,%d\n' $((i * 100)) $((1000 + 2 * i)) $((1000 + 2 * i)) "$1" "$1"; done
}
out=$(ramp 251 | "$replay" 2>&1)
[ "$(printf '%s\n' "$out" | grep -c ALERT)" -eq 0 ] || note "bursty ramp must never ALERT"
out=$(ramp 0 | "$replay" 2>&1)
[ "$(printf '%s\n' "$out" | tail -1)" = "14900,ALERT" ] || note "continuous ramp should be ALERT at the end"

exit $rc