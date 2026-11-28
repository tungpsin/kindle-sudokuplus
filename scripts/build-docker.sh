#!/bin/bash
# The reproducible build of KindleSudokuPlus inside a container.
#
#   docker run --rm --platform linux/amd64 --privileged \
#     -v "$PWD:/work" -v kindlesudokuplus-cache:/cache \
#     ubuntu:24.04 bash /work/scripts/build-docker.sh
#
# It installs the cross toolchain (koxtoolchain), builds natively, runs the
# unit tests and the parity oracle, cross compiles for armv7 and packages the
# result.
set -euxo pipefail

REPO="${REPO:-/work}"
CACHE="${CACHE_DIR:-/cache}"
TARGET=arm-kindlehf-linux-gnueabihf
KOX_RELEASE="${KOX_RELEASE:-2026.08}"

export DEBIAN_FRONTEND=noninteractive

apt-get update -qq
apt-get install -y -qq --no-install-recommends \
  build-essential ca-certificates curl file git luajit meson ninja-build \
  pkg-config python3 zip zstd libgtk2.0-dev libgtk2.0-0t64

mkdir -p /root/x-tools "$CACHE"

# ---------------------------------------------------------------- toolchain
if [ ! -d "/root/x-tools/$TARGET" ]; then
  cd /root
  if [ ! -f "$CACHE/kindlehf.tar.zst" ]; then
    curl -fL --retry 3 -o "$CACHE/kindlehf.tar.zst" \
      "https://github.com/koreader/koxtoolchain/releases/download/${KOX_RELEASE}/kindlehf.tar.zst"
  fi
  tar --zstd -xf "$CACHE/kindlehf.tar.zst" -C /root
fi

# ------------------------------------------------------------------- build
cd "$REPO"
rm -rf builddir_native builddir_kindlehf
meson setup builddir_native
meson compile -C builddir_native
meson test -C builddir_native --print-errorlogs
sh scripts/parity.sh builddir_native/kindlesudokuplus

meson setup --cross-file "/root/x-tools/$TARGET/meson-crosscompile.txt" builddir_kindlehf
meson compile -C builddir_kindlehf
"/root/x-tools/$TARGET/bin/$TARGET-strip" builddir_kindlehf/kindlesudokuplus
file builddir_kindlehf/kindlesudokuplus

sh scripts/package-standalone.sh builddir_kindlehf/kindlesudokuplus
sh scripts/package-kual.sh builddir_kindlehf/kindlesudokuplus

echo "=== BUILD OK ==="
