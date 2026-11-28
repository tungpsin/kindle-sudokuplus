#!/bin/sh
# Parity check between the Lua reference (the KOReader plugin's core) and the
# C++ port.
#
# Both sides print canonical JSON for the same case file; the streams must be
# byte identical. Any behavioural drift between the port and the original
# plugin shows up here.
#
# Usage: scripts/parity.sh [path-to-binary]
#
# Needs luajit (for the Lua reference) and a built kindlesudokuplus binary.

set -e

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BINARY="${1:-$ROOT/builddir_native/kindlesudokuplus}"
REFERENCE="$ROOT/tests/reference"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

if [ ! -x "$BINARY" ]; then
    echo "parity: binary not found: $BINARY" >&2
    echo "parity: build it first (meson setup builddir_native && meson compile -C builddir_native)" >&2
    exit 1
fi

if ! command -v luajit >/dev/null 2>&1; then
    echo "parity: luajit not found; install it or run this script inside the build container" >&2
    exit 1
fi

status=0
for mode in prng board masks candidates solve exact techniques generate hints game save stats; do
    cases="$REFERENCE/cases/$mode.txt"
    if [ ! -f "$cases" ]; then
        echo "parity: missing case file $cases" >&2
        status=1
        continue
    fi
    if ! luajit "$REFERENCE/tools/oracle.lua" "$mode" "$cases" >"$WORK/lua.$mode"; then
        echo "parity: $mode FAILED on the Lua reference" >&2
        status=1
    fi
    if ! "$BINARY" --oracle "$mode" "$cases" >"$WORK/cpp.$mode"; then
        echo "parity: $mode FAILED on the native build" >&2
        status=1
    fi
    if diff -u "$WORK/lua.$mode" "$WORK/cpp.$mode" >"$WORK/diff.$mode"; then
        echo "parity: $mode ok ($(wc -l <"$WORK/lua.$mode" | tr -d ' ') cases)"
    else
        echo "parity: $mode MISMATCH" >&2
        head -40 "$WORK/diff.$mode" >&2
        status=1
    fi
done

exit $status
