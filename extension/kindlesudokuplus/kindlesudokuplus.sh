#!/bin/sh
# Runner for the single file build. Place it next to the "kindlesudokuplus"
# binary:
#
#     sh kindlesudokuplus.sh
#
# The binary is started through the dynamic loader, which only needs read
# permission on the file. This works even when the filesystem dropped the
# executable bit (FAT volumes) or refuses to execute files at all.
#
# The data of the app (the game in progress and the statistics) is written to
# the folder of the binary when that folder can be written to. Otherwise it
# goes to /tmp, so the app also starts on a read-only mount.
HERE="$(cd "$(dirname "$0")" && pwd)"
BIN="$HERE/kindlesudokuplus"

if [ ! -f "$BIN" ]; then
    echo "kindlesudokuplus binary not found in $HERE" >&2
    exit 1
fi

# The data folder: the folder of the binary when it is writable, /tmp
# otherwise (a read-only or noexec mount).
if [ -w "$HERE" ]; then
    KINDLESUDOKUPLUS_HOME="$HERE/kindlesudokuplus.sdr"
else
    KINDLESUDOKUPLUS_HOME="/tmp/kindlesudokuplus.sdr"
fi
export KINDLESUDOKUPLUS_HOME

for LOADER in /lib/ld-linux-armhf.so.3 /lib/ld-linux.so.3; do
    if [ -f "$LOADER" ]; then
        exec "$LOADER" "$BIN" "$@"
    fi
done

# No dynamic loader found: try to run it directly.
exec "$BIN" "$@"
