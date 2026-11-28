#!/bin/sh
# The boot sequence of the simulator: the build, the virtual screen, the
# window manager, the VNC server and the app. The sources are mounted at
# /app.
set -x

export KINDLESUDOKUPLUS_HOME="${KINDLE_SIM_HOME:-/app/kindlesudokuplus.sdr}"
export DISPLAY=:99

# The current sources are built on every start.
meson setup builddir_sim >/dev/null 2>&1 || true
meson compile -C builddir_sim

# The screen of a Kindle Paperwhite. A previous run leaves a lock behind,
# which would stop the server from starting.
rm -f /tmp/.X99-lock /tmp/.X11-unix/X99
Xvfb :99 -screen 0 "${KINDLE_SIM_SIZE:-1072x1448}x24" -noreset &

# The clients may only start when the display accepts connections.
attempts=0
while [ "$attempts" -lt 50 ] && [ ! -S /tmp/.X11-unix/X99 ]; do
    sleep 0.2
    attempts=$((attempts + 1))
done
sleep 0.5

# A window manager, so the app can go fullscreen.
openbox &
sleep 1

# The screen, served over VNC (the port is published by the runner).
x11vnc -display :99 -forever -nopw -rfbport "${KINDLE_SIM_VNC_PORT:-5900}" &
sleep 1

# The same screen in the browser (noVNC), when the client is installed.
if [ -d /usr/share/novnc ]; then
    websockify --web /usr/share/novnc "${KINDLE_SIM_WEB_PORT:-7900}" "localhost:${KINDLE_SIM_VNC_PORT:-5900}" &
    sleep 1
fi

# The app in the foreground: when it exits the container ends.
exec ./builddir_sim/kindlesudokuplus
