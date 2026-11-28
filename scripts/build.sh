#!/bin/sh
# Builds KindleSudokuPlus.
#
#   scripts/build.sh              the native build (fast, for the tests)
#   scripts/build.sh --kindlehf   the cross build for the Kindle (armv7)
#   scripts/build.sh --all        the native build with the tests and the
#                                 parity oracle, the cross build and the
#                                 packages
#   scripts/build.sh --docker     the same as --all, inside the build
#                                 container (the verified workflow)
#   scripts/build.sh --clean      remove the build directories
#
# The cross build needs the koxtoolchain. Its cross file is taken from
# $CROSS_FILE, or from the default location of the toolchain:
#   $HOME/x-tools/arm-kindlehf-linux-gnueabihf/meson-crosscompile.txt

set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NATIVE_DIR="$ROOT/builddir_native"
CROSS_DIR="$ROOT/builddir_kindlehf"
TARGET=arm-kindlehf-linux-gnueabihf
TOOLS="${TOOLS:-$HOME/x-tools/$TARGET}"

MODE=native
RUN_TESTS=1
RUN_PARITY=1
PACKAGE=0

usage() {
    # The comment block at the top of the file is the help.
    awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "$0"
    exit "${1:-0}"
}

for argument in "$@"; do
    case "$argument" in
        --native)
            MODE=native
            ;;
        --kindlehf)
            MODE=kindlehf
            ;;
        --all)
            MODE=all
            PACKAGE=1
            ;;
        --docker)
            MODE=docker
            PACKAGE=1
            ;;
        --clean)
            rm -rf "$NATIVE_DIR" "$CROSS_DIR" "$ROOT/dist"
            echo "Removed the build directories."
            exit 0
            ;;
        -h | --help)
            usage 0
            ;;
        *)
            echo "unknown option: $argument" >&2
            usage 2
            ;;
    esac
done

if [ "$MODE" = "docker" ]; then
    echo "=== the build in the container ==="
    exec docker run --rm --platform linux/amd64 --privileged \
        -v "$ROOT:/work" -v kindlesudokuplus-cache:/cache \
        ubuntu:24.04 bash /work/scripts/build-docker.sh
fi

if ! command -v meson >/dev/null 2>&1; then
    echo "meson is not installed; use scripts/build.sh --docker for the container build" >&2
    exit 1
fi

# The native build needs the GTK2 development files; the cross build does
# not, because it uses the libraries of the device.
have_native_deps() {
    command -v meson >/dev/null 2>&1 && command -v pkg-config >/dev/null 2>&1 &&
        pkg-config --exists gtk+-2.0
}

build_native() {
    if ! have_native_deps; then
        echo "the GTK2 development files are missing (libgtk2.0-dev): the native build is skipped" >&2
        return 0
    fi
    echo "=== the native build ==="
    meson setup "$NATIVE_DIR" "$ROOT" --wipe >/dev/null 2>&1 || meson setup "$NATIVE_DIR" "$ROOT"
    meson compile -C "$NATIVE_DIR"

    if [ "$RUN_TESTS" = "1" ]; then
        echo "=== the unit tests ==="
        meson test -C "$NATIVE_DIR" --print-errorlogs
    fi

    if [ "$RUN_PARITY" = "1" ]; then
        if command -v luajit >/dev/null 2>&1; then
            echo "=== the parity oracle ==="
            sh "$ROOT/scripts/parity.sh" "$NATIVE_DIR/kindlesudokuplus"
        else
            echo "luajit is not installed: the parity oracle is skipped" >&2
        fi
    fi
}

build_kindlehf() {
    local cross_file="${CROSS_FILE:-$TOOLS/meson-crosscompile.txt}"
    if [ ! -f "$cross_file" ]; then
        echo "the cross file is missing: $cross_file" >&2
        echo "install the koxtoolchain or set CROSS_FILE" >&2
        return 1
    fi

    echo "=== the cross build for the Kindle ==="
    rm -rf "$CROSS_DIR"
    meson setup --cross-file "$cross_file" "$CROSS_DIR" "$ROOT"
    meson compile -C "$CROSS_DIR"
    if [ -x "$TOOLS/bin/$TARGET-strip" ]; then
        "$TOOLS/bin/$TARGET-strip" "$CROSS_DIR/kindlesudokuplus"
    fi
    file "$CROSS_DIR/kindlesudokuplus" 2>/dev/null || true
}

package() {
    echo "=== the packages ==="
    local binary="$CROSS_DIR/kindlesudokuplus"
    if [ ! -f "$binary" ]; then
        binary="$NATIVE_DIR/kindlesudokuplus"
    fi
    sh "$ROOT/scripts/package-standalone.sh" "$binary"
    sh "$ROOT/scripts/package-kual.sh" "$binary"
}

case "$MODE" in
    native)
        build_native
        ;;
    kindlehf)
        build_kindlehf
        ;;
    all)
        build_native
        build_kindlehf
        package
        ;;
esac

echo "=== BUILD OK ==="
ls -lh "$NATIVE_DIR/kindlesudokuplus" 2>/dev/null || true
ls -lh "$CROSS_DIR/kindlesudokuplus" 2>/dev/null || true
