# KindleSudokuPlus

[English](README.md) | [Tiếng Việt](README.vi.md)

A native Sudoku app for jailbroken Kindle devices, ported from the KOReader
plugin [Sudoku+](https://github.com/bvonloesch/sudokuplus.koplugin).

![The board of a game in progress](doc/screenshots/en/game.png)

The app is a single C++17/GTK2 binary: it needs no Lua runtime, no assets and
no network. The engine, the difficulty tiers, the hint system and the state
part of the save format are reimplementations of the plugin's, and a save
written by the plugin still loads in the app.

## Features

- Six difficulty tiers (beginner, easy, medium, hard, master, expert).
- Seventeen human solving techniques, used both for the difficulty rating and
  for the hints.
- Hints that name the technique and frame the cells of its pattern.
- Two ways to play, switched in the launcher: the hint numbers of every
  empty cell drawn for you, or a clean board with your own pencil marks.
- Undo/redo that always reverts exactly one move, a check action that marks
  wrong entries, a warning right away when a placed digit conflicts with the
  current board, and a play timer.
- Erase mode: switch it on and every tapped cell is cleared.
- Played games: the last finished games, page by page, each with its board
  and its time, mistakes and hints.
- Statistics: games played, win rate, streaks, average mistakes and the
  techniques you needed most.
- English and Vietnamese, switchable in the launcher.
- The digits of the puzzle are drawn in their own grey and without the bold
  face, so they are easy to tell apart from the black bold digits you enter
  — and every tone on the board stays on the dark grey levels of an e-ink
  screen, where middle greys dither into noise.

## Screenshots

English:

| The launcher | The difficulty picker | The statistics | The played games |
| --- | --- | --- | --- |
| ![The launcher](doc/screenshots/en/launcher.png) | ![The difficulty picker](doc/screenshots/en/difficulty.png) | ![The statistics](doc/screenshots/en/stats.png) | ![The played games](doc/screenshots/en/games.png) |

| The board | The help |
| --- | --- |
| ![The board](doc/screenshots/en/game.png) | ![The help](doc/screenshots/en/help.png) |

Tiếng Việt:

| Menu | Chọn độ khó | Thống kê | Ván đã chơi |
| --- | --- | --- | --- |
| ![Menu](doc/screenshots/vi/launcher.png) | ![Chọn độ khó](doc/screenshots/vi/difficulty.png) | ![Thống kê](doc/screenshots/vi/stats.png) | ![Ván đã chơi](doc/screenshots/vi/games.png) |

| Bàn cờ | Trợ giúp |
| --- | --- |
| ![Bàn cờ](doc/screenshots/vi/game.png) | ![Trợ giúp](doc/screenshots/vi/help.png) |

*All screenshots are rendered by the app itself
(`kindlesudokuplus --lang en --render <file> <screen>`), at the resolution of
a Kindle Paperwhite (1072x1448).*

## Install

The prebuilt packages are attached to each
[release](../../releases): copy `kindlesudokuplus` into a folder on the
Kindle and start it through the Kindle's launcher (KUAL), or unzip
`kindlesudokuplus-documents.zip` into the `documents` folder and run
`sh start.sh`.

## Data files

| File | Meaning |
| --- | --- |
| `kindlesudokuplus.sdr/data/save.json` | The state of the game in progress (the plugin's JSON v3, without the move history) |
| `kindlesudokuplus.sdr/data/undo.json` | The last 10 moves of the game in progress, for undo after a restart |
| `kindlesudokuplus.sdr/data/stats.json` | The game log and the statistics |
| `kindlesudokuplus.sdr/data/settings.txt` | The settings |

The state keys of the save file are the plugin's JSON version 3 format, so a
save written by the plugin can be continued in the app (the app keeps its
move history in `undo.json` instead of the save file, so the save stays
small no matter how long the game runs).

## Controls

The app is touch only.

| Gesture | Action |
| --- | --- |
| Tap an empty cell | Select it (the digits of the number bar write into the selected cell) |
| Tap a digit in the number bar | Arm the digit; tap a cell to write it there |
| Tap the same digit again on that cell | Clear the cell (the engine restores the candidates it had removed) |
| Notes | Toggle pencil-mark writing (unavailable while the hints are on) |
| Erase | Toggle erase mode: every tapped cell is cleared |
| Check | Mark the wrong entries on the board |
| Hint | Name the technique and frame its cells |
| Menu | Back to the launcher (the play timer pauses) |

The launcher's "Hints" item switches between the two ways to play: with the
hints on the board shows every candidate of every empty cell and the manual
notes are hidden; with the hints off the board shows only the pencil marks
the player wrote with the Notes tool. The choice is remembered.

## Build

See [BUILD.md](BUILD.md) for the verified build workflow (Docker, cross build
for armv7, packaging).

To try the app without a device, the Kindle simulator runs the app on a
virtual screen and serves it in the browser (scaled to fit the window):

```sh
scripts/kindle-sim.sh    # then open http://localhost:7900/vnc.html?resize=scale&autoconnect=true
scripts/kindle-sim.sh --stop
```

```sh
scripts/build.sh              # the native build, the tests and the parity oracle
scripts/build.sh --kindlehf   # the cross build for the Kindle (armv7)
scripts/build.sh --all        # both, plus the packages in dist/
scripts/build.sh --docker     # the same, inside the build container
```

The steps of the native build on their own:

```sh
meson setup builddir_native && meson compile -C builddir_native
meson test -C builddir_native          # the unit tests
sh scripts/parity.sh builddir_native/kindlesudokuplus   # the parity oracle
```

The parity oracle runs the plugin's Lua core and the native port over the same
cases and compares the results byte for byte, so a difference between the port
and the original shows up as a failing diff.

## Project layout

```
src/engine/   pure logic: board, masks, candidates, solver, techniques,
               generator, hints (no GTK, no globals)
src/game/     game state, save format, statistics, JSON codec
src/storage/  paths, settings, file IO
src/ui/       layout, board rendering, screens, translations
tests/ctest/  unit tests (meson test)
tests/reference/  the plugin's Lua core, used as the parity oracle
doc/screenshots/  the screenshots of this file
```

## Credits

- [Sudoku+](https://github.com/bvonloesch/sudokuplus.koplugin) by Boris von
  Loesch and the Sudoku+ contributors — the gameplay, the difficulty tiers,
  the technique set, the hint system and the save format this app is a port
  of (AGPL-3.0). Its Lua core is vendored in `tests/reference/lua` and is
  used as the parity oracle during development.
- [rustoku](THIRD_PARTY_NOTICES) by Samuel Huang — the algorithmic basis of
  the solver, the solving techniques and the generator (MIT).
- [HoDoKu](THIRD_PARTY_NOTICES) by Bernhard Hobiger — the technique workload
  scores (GPL-3.0).
- [koxtoolchain](https://github.com/koreader/koxtoolchain) and
  [KOReader](https://github.com/koreader/koreader) — the Kindle cross
  toolchain and the platform this app builds on.

## Licence

AGPL-3.0-only, see [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).
