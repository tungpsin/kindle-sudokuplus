# AGENTS.md

Project rules for KindleSudokuPlus. They apply to every session and every
agent working in this repository.

## What this project is

A native C++17/GTK2 port of the KOReader plugin "Sudoku+". The port must be
behaviourally identical to the plugin, not merely similar:

- the same puzzles for the same seed and difficulty,
- the same hints for the same board,
- the same save file format, so a save crosses between the plugin and the app.

## Planning

- Work is organised in milestones, tracked in [PLAN.md](PLAN.md).
- Before implementing a milestone, plan it: break it into tasks and list the
  open questions it raises.
- Resolve open questions with the user *before* writing code.
- A milestone is done only when all of its exit criteria pass.

## Test-first

- Always write a failing test before the implementation, per milestone and per
  unit of work.
- Never declare work done without green tests.

## Engine discipline

- `src/engine/` is pure logic: no GTK, no Cairo, no globals, no file IO.
- Keep it deterministic: randomness and time are injected, never taken from
  `rand()` or the wall clock.
- The PRNG is the xorshift32 of the Lua reference and must stay bit
  identical; the parity oracle depends on it.

## Parity oracle

`tests/reference/lua` holds the plugin's Lua core (vendored, never shipped).
Both implementations print canonical JSON for the same case file and the
streams must be byte identical.

```sh
sh scripts/parity.sh builddir_native/kindlesudokuplus
```

- Every new oracle mode needs a matching Lua mode in
  `tests/reference/tools/oracle.lua` and a case file in
  `tests/reference/cases/`.
- A behavioural difference is a bug in the port, not a licence to change the
  reference. If a difference is intentional, it is recorded in PLAN.md and the
  reference is updated in the same commit.

## Save format

- The save file carries the state of a game: the plugin's JSON v3 format
  minus the move history. The history of the last moves lives in the
  separate undo file `undo.json` (an app format, see
  `src/game/game_serialize.h`), so neither file grows with the length of
  the game.
- The state keys are the plugin's: same keys, same order (sorted), same
  number formatting. The parity oracle drops the plugin's `history` and
  `undo_ptr` keys on the Lua side, and the rest of the save is compared byte
  for byte.
- A save that still carries a history (the plugin, an older build of the
  app) loads unchanged: the history is restored with the game.
- `src/game/json.cpp` mirrors `tests/reference/lua/sudokuplus/json.lua`; any
  change to one needs the same change in the other.

## Interaction

- Touch only. There is no keyboard, d-pad or page-turn handling.
- A tap on the number bar arms a digit; arming never mutates the board, and
  tapping the same digit again keeps it armed.
- The notes mode of the tool row decides whether a cell tap writes a value
  or a pencil mark. There is no long press: a slow frame must never change
  what a tap wrote.
- Tapping the armed digit on its own cell clears that cell (the engine
  restores the candidates and records the erase, so undo and redo work);
  a different digit replaces the value.
- The hints toggle of the launcher switches the board between the computed
  hint numbers and the pencil marks of the player; the marks are kept in
  the game in both modes. The notes mode persists in the settings and
  survives the app restart.
- A placement that conflicts with the current board is still allowed (the
  engine counts the mistake, like the plugin) and is reported right away in
  the status line of the game screen.

## Kindle device pitfalls

The device (an e-ink reader, GTK2 over the Kindle display stack) punishes
two things: slow stroke rendering and timing that depends on the speed of a
frame. These rules come from bugs measured on a real device (a Paperwhite
12, 1236x1648); the numbers below are from that device, the same code
measured in the simulator took a thousand times less.

Drawing:

- Never draw with `cairo_stroke`. The display stack strokes long lines
  pathologically slowly: the sixteen grid lines took 570 ms per redraw on
  the device and 0.1 ms in the simulator. Draw every line and every frame
  as filled rectangles (`cairo_rectangle` + `cairo_fill`): fills are fast,
  crisp, and stay inside the cell. An antialiased stroke also spills over
  the shape border, which made the frames of the board look bigger than the
  cell, and since every frame is drawn identically the spill never went
  away.
- Keep the drawing of one frame under ~50 ms on the device. The main loop
  cannot process touches while a frame is drawn: every extra millisecond
  delays the taps and the input starts to feel like taps are lost. Measure
  on the device, never in the simulator (the simulator has no e-ink and no
  slow display stack, so it hides exactly the problems that matter).
- The digits of the puzzle are drawn in a lighter grey of their own
  (without the bold face) and the digits of the player in black (bold): the
  player must be able to tell their own digits from the givens at a glance
  on an e-ink screen. Every new mark on the board needs a visual that the
  existing marks do not use.
- Text only uses the dark grey levels (levels 0-5 of the sixteen grey
  levels of an e-ink display). The middle levels (6-11) dither into noise
  on a real screen and make glyphs look washed out; the light levels are
  reserved for backgrounds.

Touch:

- Act on the touch down, never on the release: the release of a touch
  screen arrives late and irregularly.
- Never gate a behaviour on a timer that starts at the press. While a frame
  is drawn the release arrives after such a timer expires, and the timer
  flips or undoes what the tap just did: the player sees taps that "do not
  stick". (This is why there is no hold-to-flip gesture.)
- Do not toggle a state off on a repeated tap of the same target: while the
  feedback is slow the player taps twice, and a toggle cancels their first
  tap (arming the same digit twice keeps it armed instead).
- The notes mode is part of the settings file and survives the app restart.
  Resuming a game must not silently switch the taps back to writing values:
  that overwrites the pencil marks of the resumed cell and looks like the
  marks were lost.
- Write the save files in batches (8 moves or 20 seconds here) and flush
  when leaving the game screen or the app. A write per move costs a flash
  cycle; keep the files small so a batch never carries stale content.

## Milestone exit criteria

Every milestone ends with all of:

1. `meson test` green,
2. `sh scripts/parity.sh` clean,
3. the cross build for armv7 succeeds,
4. a clear commit.

## Style

- 4 spaces, 120 columns, braces on the same line.
- `snake_case` for functions and variables, `PascalCase` for types,
  `UPPER_SNAKE` for constants.
- Comments in English; the user interface text lives in `src/ui/i18n.cpp`.
