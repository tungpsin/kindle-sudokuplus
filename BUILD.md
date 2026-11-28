# Building KindleSudokuPlus

Two build flavours:

| Flavour | Purpose | Time |
| --- | --- | --- |
| **Native** (x86_64 in a container) | Fast compile and test check | ~2 minutes |
| **Cross ARM kindlehf** | Binary for a real Kindle | ~20 minutes the first time, ~1 minute afterwards |

Output: `builddir_kindlehf/kindlesudokuplus`, packaged into `dist/`.

The app has no engine and no artwork to embed, so the build is much simpler
than the one of KindleChess: only the koxtoolchain is needed.

---

## 0. Requirements

- Docker (on an Apple Silicon Mac `--platform linux/amd64` is mandatory: the
  koxtoolchain is an x86_64 binary).
- The koxtoolchain release `kindlehf.tar.zst` (cached by the build script).

## 1. Native build (fast compile and test check)

```sh
docker run --rm --platform linux/amd64 -v "$PWD:/work" -w /work ubuntu:24.04 bash -c "
  apt-get update -qq && apt-get install -y -qq build-essential libgtk2.0-dev \
    meson ninja-build pkg-config luajit &&
  meson setup builddir_native && meson compile -C builddir_native &&
  meson test -C builddir_native --print-errorlogs"
```

A screenshot without a display server: the render hook draws a screen into a
PNG file (the resolution of a Kindle PW12).

```sh
./builddir_native/kindlesudokuplus --render shot_game.png game
./builddir_native/kindlesudokuplus --render shot_launcher.png launcher
```

## 2. Cross build for the Kindle

```sh
scripts/build.sh --kindlehf   # needs the koxtoolchain (CROSS_FILE or $HOME/x-tools)
```

or by hand:

```sh
docker run --rm --platform linux/amd64 --privileged -v "$PWD:/work" \
  -v kindlesudokuplus-cache:/cache ubuntu:24.04 bash /work/scripts/build-docker.sh
```

The script installs the toolchain, builds natively, runs the tests and the
parity check, and finally cross compiles for armv7:

```sh
docker exec kindlebuild64 bash -c '
  TC=/root/x-tools/arm-kindlehf-linux-gnueabihf
  cd /work/Kindle-SudokuPlus
  rm -rf builddir_kindlehf
  meson setup --cross-file $TC/meson-crosscompile.txt builddir_kindlehf
  meson compile -C builddir_kindlehf
  $TC/bin/arm-kindlehf-linux-gnueabihf-strip builddir_kindlehf/kindlesudokuplus'
```

Check the binary:

```sh
$TC/bin/arm-kindlehf-linux-gnueabihf-readelf -h builddir_kindlehf/kindlesudokuplus | grep -E "Class|Machine"
# ELF32 + ARM
```

### 2.1 Packaging

```sh
sh scripts/package-standalone.sh   # dist/kindlesudokuplus + .sh + documents.zip
sh scripts/package-kual.sh         # dist/kindlesudokuplus-kual.zip
```

| File | Meaning |
| --- | --- |
| `kindlesudokuplus` | the single file to copy onto the Kindle |
| `kindlesudokuplus.sh` | launcher for volumes that refuse to execute files |
| `kindlesudokuplus-documents.zip` | folder bundle (run `sh start.sh`) |
| `kindlesudokuplus-kual.zip` | KUAL bundle |

## 3. The Kindle simulator (VNC)

The app can be tested without a device: a container runs the app on a virtual
screen (1072x1448, the screen of a Paperwhite) and serves the screen over
VNC and in the browser, scaled to fit.

```sh
scripts/kindle-sim.sh                   # start (1072x1448)
scripts/kindle-sim.sh --size 600x800    # a smaller virtual screen
scripts/kindle-sim.sh --stop            # stop
```

| Connection | Address |
| --- | --- |
| The browser (noVNC, the screen scales to fit the window) | `http://localhost:7900/vnc.html?resize=scale&autoconnect=true` |
| A VNC client (macOS Screen Sharing, TigerVNC, ...) | `vnc://localhost:5900` |

The sources are mounted into the container and built on every start, so the
simulator always runs the current code. The mouse acts as a finger: a click
is a tap. The data of the test sessions lands in the
`kindlesudokuplus-sim-data` volume.

## 4. Tests

```sh
meson test -C builddir_native --print-errorlogs   # unit tests
sh scripts/parity.sh builddir_native/kindlesudokuplus  # Lua parity oracle
```

The parity check runs the plugin's Lua core (vendored in `tests/reference/lua`)
and the C++ port over the same case files and diffs the canonical JSON both
sides print. It needs `luajit`.

## 5. Common mistakes

1. Forgetting `--platform linux/amd64` on an Apple Silicon Mac → the
   toolchain refuses to run (`rosetta error`).
2. `apt-get install` failing with "Unable to locate package" → run
   `apt-get update` first.
3. The parity script needs `luajit` and the GTK runtime library; install
   `luajit libgtk2.0-0t64` in the container.
4. The `fs` module of meson does not work with meson 1.3 → do not use it in
   `meson.build`.
