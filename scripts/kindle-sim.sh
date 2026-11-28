#!/bin/sh
# Runs the app inside a container that simulates the screen of a Kindle and
# exposes it over VNC and in the browser, so the app can be tested with a
# mouse: a click is a tap, a press held for half a second is the long press.
#
#   scripts/kindle-sim.sh              # start the simulator (600x800)
#   scripts/kindle-sim.sh --size WxH   # another virtual screen
#   scripts/kindle-sim.sh --rebuild    # rebuild the image first
#   scripts/kindle-sim.sh --stop       # stop the simulator
#
# Connect:
#   Web: http://localhost:7900/vnc.html?resize=scale&autoconnect=true
#        (the screen scales to fit the window of the browser)
#   VNC: vnc://localhost:5900
#
# The screen is 600x800 by default, so it fits a monitor at 1:1; pass
# --size 1072x1448 for the exact screen of a Kindle Paperwhite. The layout of
# the app follows the size of the screen. The sources are mounted into the
# container and built on every start, so the simulator always runs the
# current code.

set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NAME=kindlesudokuplus-sim
IMAGE=kindlesudokuplus-sim
VNC_PORT="${KINDLE_SIM_PORT:-5900}"
WEB_PORT="${KINDLE_SIM_WEB_PORT:-7900}"
SIZE="${KINDLE_SIM_SIZE:-600x800}"

MODE=run
while [ $# -gt 0 ]; do
    case "$1" in
        --stop)
            MODE=stop
            ;;
        --rebuild)
            MODE=rebuild
            ;;
        --image)
            MODE=image
            ;;
        --size)
            shift
            SIZE="${1:-600x800}"
            ;;
        --help | -h)
            awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "$0"
            exit 0
            ;;
        *)
            echo "unknown option: $1" >&2
            exit 2
            ;;
    esac
    shift
done

if ! command -v docker >/dev/null 2>&1; then
    echo "docker is not installed" >&2
    exit 1
fi

if [ "$MODE" = "stop" ]; then
    docker rm -f "$NAME" >/dev/null 2>&1 || true
    echo "The simulator is stopped."
    exit 0
fi

build_image() {
    echo "=== the image of the simulator (the first build installs the dependencies)"
    docker build -f "$ROOT/scripts/kindle-sim.Dockerfile" -t "$IMAGE" "$ROOT"
}

if [ "$MODE" = "rebuild" ]; then
    docker rmi "$IMAGE" >/dev/null 2>&1 || true
    build_image
    exit 0
fi

if [ "$MODE" = "image" ]; then
    build_image
    exit 0
fi

# The image holds the dependencies; the sources come from the volume.
docker image inspect "$IMAGE" >/dev/null 2>&1 || build_image

# A restart replaces the previous run.
docker rm -f "$NAME" >/dev/null 2>&1 || true

docker run -d --rm --name "$NAME" \
    -v "$ROOT:/app" \
    -v kindlesudokuplus-sim-data:/data \
    -p "127.0.0.1:$VNC_PORT:5900" \
    -p "127.0.0.1:$WEB_PORT:7900" \
    -e "KINDLE_SIM_SIZE=$SIZE" \
    -e "KINDLE_SIM_HOME=/data" \
    -e "KINDLE_SIM_VNC_PORT=5900" \
    -e "KINDLE_SIM_WEB_PORT=7900" \
    "$IMAGE" >/dev/null

echo "The simulator is starting (the build takes a minute):"
echo "  Web:    http://localhost:$WEB_PORT/vnc.html?resize=scale&autoconnect=true"
echo "          (the screen scales to fit the window of the browser)"
echo "  VNC:    vnc://localhost:$VNC_PORT"
echo "  Screen: $SIZE"
echo "  Input:  a click is a tap, hold for the long press"
echo "  Stop:   scripts/kindle-sim.sh --stop"
echo
sleep 45
echo "The log of the app:"
docker logs "$NAME" 2>&1 | grep -vE '^\+|LIBARCHIVE' | tail -8
