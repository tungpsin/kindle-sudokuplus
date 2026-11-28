#!/bin/sh
# Cross build for the Kindle (armv7 hard float).
#
#   scripts/build-kindlehf.sh [cross-file]
set -eu

CROSS_FILE="${1:-$HOME/x-tools/arm-kindlehf-linux-gnueabihf/meson-crosscompile.txt}"
TARGET=arm-kindlehf-linux-gnueabihf

rm -rf builddir_kindlehf
meson setup --cross-file "$CROSS_FILE" builddir_kindlehf
meson compile -C builddir_kindlehf
"$HOME/x-tools/$TARGET/bin/$TARGET-strip" builddir_kindlehf/kindlesudokuplus
