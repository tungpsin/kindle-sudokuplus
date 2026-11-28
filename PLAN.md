# PLAN.md

Milestones of the native port of the KOReader plugin "Sudoku+".

Status legend: `[x]` done, `[ ]` not started.

## Design decisions

1. **Full C++ rewrite.** The engine is reimplemented in C++17 so the app keeps
   KindleChess' zero-extra-dependency profile: no Lua runtime, no assets.
   The plugin's Lua core stays in the repository as the parity oracle only.
2. **GTK2 + Cairo**, the same stack as KindleChess, so the app runs on the
   same jailbroken Kindle devices with the same cross toolchain.
3. **Touch only.** No keyboard, d-pad or page-turn handling.
4. **Save format**: the state part of the plugin's JSON v3. The move history
   is not part of the save: it lives in a separate undo file of the app, so
   both files stay small no matter how long the game runs. A save that still
   carries a history (an older build or the plugin) loads as before.
5. **English + Vietnamese**, Vietnamese is the default language.
6. **Parity before features.** Every engine milestone ships with an oracle
   mode; a byte identical stream is the exit criterion.

## Milestones

| # | Status | Content |
| --- | --- | --- |
| M0 | [x] | Repository scaffold, meson build, GTK2 shell, CI, docs, licences, parity harness skeleton |
| M1 | [x] | Engine primitives: board, masks, candidates, PRNG, JSON codec, utilities + oracle modes `prng`, `board`, `masks`, `candidates` |
| M2 | [x] | Solver (backtracking with MRV and randomised order), exact search, solve path and classification + oracle modes `solve`, `exact` |
| M3 | [x] | The 17 human techniques and the tier ordered propagator + oracle mode `techniques` |
| M4 | [x] | Generator: uniqueness search, six difficulty tiers, custom tier + oracle mode `generate` |
| M5 | [x] | Hint system: the next deduction on the pencil marks of the player + oracle mode `hints` |
| M6 | [x] | Game state: notes, undo/redo, check, timer, win/give up/solve + oracle mode `game` |
| M7 | [x] | Persistence: the JSON v3 save file, the v2 statistics file, atomic writes, corrupt file recovery + oracle modes `save`, `stats` |
| M8 | [x] | GTK2 board screen: layout engine, grid, number bar, tool row, touch handling, launcher |
| M9 | [x] | Launcher, pause menu, difficulty picker, help topics |
| M10 | [x] | Statistics dashboard (the game log lands in it when a game is solved) |
| M11 | [x] | English/Vietnamese translations, packaging (standalone + KUAL), device smoke test |
| M12 | [x] | Split persistence: state-only `save.json` + the undo file of the last moves; played games screen (list with pages, read-only board) |
| M13 | [x] | Conflict warning: a placement conflicting with the current board is reported right away in the status line (the move stays allowed, like the plugin) |

## Known gaps

- The launcher offers the six standard tiers; the custom tier of the plugin
  (a tier plus a hand-picked technique set for the hints) has no entry yet —
  the engine keeps the API.
- The hint shows the technique and the cells of its pattern in one step; the
  plugin reveals the technique, then the cells, then the value. The engine
  already returns the resulting action (the cell to fill and the value), so
  this is a display change only.
- The app repaints the whole screen. The plugin only repaints the cells that
  changed, which saves battery on an e-ink screen and would also shorten the
  window in which touches can be lost during a full-screen refresh.
- The played games screen shows the list and the board of a finished game;
  the plugin also replays the moves of a game.

## Intentional differences from the plugin

- **The save file carries no move history.** The history of the last 10
  applied moves lives in `undo.json` next to `save.json` (an app format,
  `{version: 1, revision, undo_ptr, history}`), so neither file grows with
  the length of the game. The parity oracle drops the `history` and
  `undo_ptr` keys on the Lua side; the rest of the save format stays byte
  identical. A save with a history (the plugin, an older build) still loads.
- **The statistics log dates the games with the wall clock.** The engine
  clock of the timers stays monotonic; the app stamps the log entries with
  `started_at`/`ended_at` of the wall clock so the played games screen can
  show the day and the time.
- **The pencil marks of the player start empty.** The app does not use the
  plugin's auto fill: the marks are what the player wrote with the notes
  tool. While the hints toggle is on, the board shows the candidate numbers
  computed from the board instead of the marks; the marks are kept and come
  back when the hints are turned off. The notes mode lives in the settings
  and survives the app restart.
- **A repeated tap of the armed digit on its cell clears the cell** (the
  plugin replaces the value with the same digit, which changes nothing).
  The engine already has the erase (a port of the plugin's `mt:erase`, and
  covered by the parity oracle), so only the gesture of the app differs.
- **No hold-to-flip gesture.** On the device the slow frames made the flip
  timer fire after the release arrived, so it changed the move the tap had
  just written. The device rules live in AGENTS.md ("Kindle device
  pitfalls").

## Open questions

- Which Kindle resolutions to tune the layout for first? The layout is
  computed from the window size, so every resolution works, but the cell
  margins and font sizes are tuned for the 1072x1448 device until then.
- Should the app import the plugin's save and statistics files automatically
  from the KOReader data directory, or only on request? (M7)

## Notes

- The solver's technique based propagation is not part of M2: the solver runs
  as a plain backtracking search until M3 adds the propagator. The oracle
  modes compare the search itself (solution count, first solution, path
  classification), which is what M2 changed.
- The solver's search order is randomised through the injected PRNG, exactly
  like the Lua reference. The `solve` oracle mode therefore also checks that
  the randomisation stays bit identical.
- The technique fixtures of the oracle are the puzzle strings of the plugin's
  test suite (the HoDoKu examples of every technique and the rustoku
  inference chain puzzles). They are repository material under the FDL and
  the AGPL, they are not shipped with the app.
- A technique application shares one pattern object over all of its steps, so
  the steps of one deduction carry the same deduction id. The naked subsets
  create the pattern before their target loop, like the Lua reference.
- The weighted clue target of the generator uses one based weight indices:
  the low end of a difficulty range is the first weight, not the zeroth.


