# The environment of the Kindle simulator: the GTK2 stack of the app, a
# virtual screen at the resolution of a Kindle Paperwhite, a window manager,
# a VNC server and the noVNC web client. The sources are mounted at run time
# and built on boot, so the simulator always runs the current code.
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update
RUN apt-get install -y -qq --no-install-recommends \
    build-essential libgtk2.0-dev libgtk2.0-0t64 meson ninja-build pkg-config \
    xvfb x11vnc openbox novnc websockify fonts-dejavu-core fontconfig \
    xdotool imagemagick
RUN rm -rf /var/lib/apt/lists/*

WORKDIR /app
CMD ["scripts/sim-run.sh"]
