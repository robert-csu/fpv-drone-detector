#!/usr/bin/env bash
set -u
cd "$(dirname "$0")/../.." || exit 1

seconds=${1:-150}
clang=${CLANG:-/usr/lib/llvm-18/bin/clang}
out=build/fuzz
mkdir -p "$out/lib"
ln -sf /usr/lib/x86_64-linux-gnu/libstdc++.so.6 "$out/lib/libstdc++.so"

targets="fz_pipeline fz_samples fz_imu fz_log"
for t in $targets; do
    "$clang" -g -O1 -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all -iquote core "tools/fuzz/$t.c" core/*.c -L"$out/lib" -lm -o "$out/$t" || exit 1
done

pids=()
for t in $targets; do
    mkdir -p "$out/corpus_$t"
    "$out/$t" -max_total_time="$seconds" -max_len=4096 -timeout=60 -artifact_prefix="$out/$t-" "$out/corpus_$t" > "$out/$t.log" 2>&1 &
    pids+=($!)
done

fail=0
i=0
for t in $targets; do
    if wait "${pids[$i]}"; then
        echo "PASS $t: $(grep -m1 '^Done ' "$out/$t.log")"
    else
        echo "FAIL $t, see $out/$t.log"
        fail=1
    fi
    i=$((i + 1))
done
exit "$fail"
