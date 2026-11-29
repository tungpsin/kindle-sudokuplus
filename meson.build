project('kindlesudokuplus', 'cpp', version: '1.0.1',
  default_options: ['cpp_std=c++17', 'warning_level=2'], meson_version: '>=1.1')

gtk_dep = dependency('gtk+-2.0')

# The app has no embedded assets: unlike KindleChess there is no engine and
# no artwork to compile in, so a single binary is enough.
sources = files(
  'src/main.cpp',
  'src/app.cpp',
  'src/oracle.cpp',
  'src/engine/board.cpp',
  'src/engine/candidates.cpp',
  'src/engine/exact_search.cpp',
  'src/engine/generator.cpp',
  'src/engine/hints.cpp',
  'src/engine/masks.cpp',
  'src/engine/prng.cpp',
  'src/engine/solve_path.cpp',
  'src/engine/solver.cpp',
  'src/engine/util.cpp',
  'src/engine/techniques/aic.cpp',
  'src/engine/techniques/fish.cpp',
  'src/engine/techniques/flags.cpp',
  'src/engine/techniques/locked_candidates.cpp',
  'src/engine/techniques/propagator.cpp',
  'src/engine/techniques/registry.cpp',
  'src/engine/techniques/skyscraper.cpp',
  'src/engine/techniques/singles.cpp',
  'src/engine/techniques/subsets.cpp',
  'src/engine/techniques/units.cpp',
  'src/engine/techniques/wings.cpp',
  'src/game/game_state.cpp',
  'src/game/game_serialize.cpp',
  'src/game/json.cpp',
  'src/game/stats.cpp',
  'src/game/note_suppression.cpp',
  'src/storage/storage.cpp',
  'src/ui/board_view.cpp',
  'src/ui/i18n.cpp',
  'src/ui/layout.cpp',
)

executable(
  'kindlesudokuplus',
  sources,
  include_directories: include_directories('src'),
  dependencies: [gtk_dep],
  cpp_args: ['-static-libstdc++'],
  link_args: ['-static-libstdc++'],
  install: true,
)

subdir('tests')
