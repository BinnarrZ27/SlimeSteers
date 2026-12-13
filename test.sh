#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for f in test test_bindings test_trace test_precision test_latency
do
    gcc -O2 -DCORE_ONLY -fsanitize=undefined -fno-sanitize-recover -Isource "source/$f.c" -lm -o "$tmp/$f"
    "$tmp/$f"
done
gcc source/center.c -lm -o "$tmp/layout"
check_monitor(){
    expected=$1
    shift
    "$tmp/layout" 0 "$@" >"$tmp/dashboard.svg"
    grep -qF ">Wheel read to SDL<" "$tmp/dashboard.svg"
    grep -qF ">$expected<" "$tmp/dashboard.svg"
}
check_monitor "LIVE / ms"
grep -q "Avg 0.98" "$tmp/dashboard.svg"
check_monitor "LAST / ms" 3 last
grep -q "Avg 0.98" "$tmp/dashboard.svg"
check_monitor "Start GTA through VODKA" -1
check_monitor "Check ASI version and mods folder" -2
check_monitor "Toggle or use pedals" 8
check_monitor "Waiting for SDL axis updates" 9
echo "PASS monitor live, paused, offline, missing link, disarmed and no SDL samples"
