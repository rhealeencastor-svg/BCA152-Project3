#!/bin/sh
# Runs on the computer. No hardware, Wi-Fi or credentials required.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d "${TMPDIR:-/tmp}/home-test.XXXXXX")
trap 'rm -f "$tmp/home" "$tmp/dht"; rmdir "$tmp"' EXIT
compile_test() {
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -Iinclude -Isrc "$@"
}
compile_test tests/test_dht22.c -o "$tmp/dht"
"$tmp/dht"
n=0
for room in kitchen bathroom bedroom living_room; do
    n=$((n + 1))
    compile_test -DHOME_NODE="$n" src/telemetry.c tests/test_home.c -o "$tmp/home"
    "$tmp/home" "$room"
done
python3 monitoring/check.py
