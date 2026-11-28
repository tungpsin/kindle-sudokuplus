# Unit tests. They run inside the same container as the cross build, so they
# need no extra dependency beyond a C++ compiler.

engine_sources = files(
  '../src/engine/board.cpp',
  '../src/engine/candidates.cpp',
  '../src/engine/exact_search.cpp',
  '../src/engine/generator.cpp',
  '../src/engine/hints.cpp',
  '../src/engine/masks.cpp',
  '../src/engine/prng.cpp',
  '../src/engine/solve_path.cpp',
  '../src/engine/solver.cpp',
  '../src/engine/util.cpp',
  '../src/engine/techniques/aic.cpp',
  '../src/engine/techniques/fish.cpp',
  '../src/engine/techniques/flags.cpp',
  '../src/engine/techniques/locked_candidates.cpp',
  '../src/engine/techniques/propagator.cpp',
  '../src/engine/techniques/registry.cpp',
  '../src/engine/techniques/skyscraper.cpp',
  '../src/engine/techniques/singles.cpp',
  '../src/engine/techniques/subsets.cpp',
  '../src/engine/techniques/units.cpp',
  '../src/engine/techniques/wings.cpp',
  '../src/game/game_state.cpp',
  '../src/game/game_serialize.cpp',
  '../src/game/json.cpp',
  '../src/game/stats.cpp',
  '../src/storage/storage.cpp',
  '../src/game/note_suppression.cpp',
)

engine_test = executable(
  'engine_test',
  files('ctest/test_engine.cpp') + engine_sources,
  include_directories: include_directories('../src', 'ctest'),
)

test('engine', engine_test)

solver_test = executable(
  'solver_test',
  files('ctest/test_solver.cpp') + engine_sources,
  include_directories: include_directories('../src', 'ctest'),
)

test('solver', solver_test)

techniques_test = executable(
  'techniques_test',
  files('ctest/test_techniques.cpp') + engine_sources,
  include_directories: include_directories('../src', 'ctest'),
)

test('techniques', techniques_test)

generator_test = executable(
  'generator_test',
  files('ctest/test_generator.cpp') + engine_sources,
  include_directories: include_directories('../src', 'ctest'),
)

test('generator', generator_test)

hints_test = executable(
  'hints_test',
  files('ctest/test_hints.cpp') + engine_sources,
  include_directories: include_directories('../src', 'ctest'),
)

test('hints', hints_test)

game_test = executable(
  'game_test',
  files('ctest/test_game.cpp') + engine_sources,
  include_directories: include_directories('../src', 'ctest'),
)

test('game', game_test)

persistence_test = executable(
  'persistence_test',
  files('ctest/test_persistence.cpp') + engine_sources,
  include_directories: include_directories('../src', 'ctest'),
)

test('persistence', persistence_test)

# The touch flow of the app layer: needs the ui sources and cairo (through
# the gtk dependency), but no display server.
app_test = executable(
  'app_test',
  files('ctest/test_app.cpp') + engine_sources + [
    '../src/app.cpp',
    '../src/ui/board_view.cpp',
    '../src/ui/i18n.cpp',
    '../src/ui/layout.cpp',
  ],
  include_directories: include_directories('../src', 'ctest'),
  dependencies: [gtk_dep],
)

test('app', app_test)
