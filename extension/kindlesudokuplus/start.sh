#!/bin/sh
# KindleSudokuPlus launcher for the folder bundle.
#
# Copy the kindlesudokuplus folder anywhere on the Kindle (for example into
# /mnt/us/Documents) and run:
#
#     sh /mnt/us/Documents/kindlesudokuplus/start.sh
HERE="$(cd "$(dirname "$0")" && pwd)"
cd "$HERE" || exit 1

# The binary sits in bin/ in the folder bundle and next to this script when
# the folder only holds the single file build.
if [ -f "$HERE/bin/kindlesudokuplus" ]; then
    BIN="$HERE/bin/kindlesudokuplus"
elif [ -f "$HERE/kindlesudokuplus" ]; then
    BIN="$HERE/kindlesudokuplus"
else
    echo "kindlesudokuplus binary not found in $HERE" >&2
    exit 1
fi

# The data of the app: the folder of the binary when it is writable, /tmp
# otherwise (a read-only or noexec mount).
if [ -w "$HERE" ]; then
    KINDLESUDOKUPLUS_HOME="$HERE/kindlesudokuplus.sdr"
else
    KINDLESUDOKUPLUS_HOME="/tmp/kindlesudokuplus.sdr"
fi
export KINDLESUDOKUPLUS_HOME
export LD_LIBRARY_PATH="$HERE/lib:$LD_LIBRARY_PATH"

mkdir -p "$KINDLESUDOKUPLUS_HOME/data" 2>/dev/null

# access(2) reports success for root whatever the mode bits are, so the
# executable flag is read from the directory listing instead.
has_exec_bit() {
    ls -l "$1" 2>/dev/null | head -1 | cut -c1-10 | grep -q 'x'
}

# FAT volumes may drop the executable bit when the files are copied over.
chmod +x "$BIN" 2>/dev/null

LOG="$KINDLESUDOKUPLUS_HOME/data/kindlesudokuplus.log"

# The dynamic loader is preferred: it only needs read permission on the
# binary, so it also works when the volume dropped the executable bit or is
# mounted noexec.
for LOADER in /lib/ld-linux-armhf.so.3 /lib/ld-linux.so.3; do
    if [ -f "$LOADER" ]; then
        exec "$LOADER" "$BIN" "$@" >>"$LOG" 2>&1
    fi
done

if has_exec_bit "$BIN"; then
    exec "$BIN" "$@" >>"$LOG" 2>&1
fi

echo "kindlesudokuplus binary not executable: $BIN" >&2
echo "run it through the dynamic loader: /lib/ld-linux-armhf.so.3 $BIN" >&2
exit 1
