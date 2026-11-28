#include "app.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <sstream>

#include "engine/candidates.h"
#include "engine/generator.h"
#include "engine/util.h"
#include "game/game_serialize.h"
#include "game/stats.h"
#include "storage/storage.h"
#include "ui/board_view.h"
#include "ui/theme.h"

namespace ksp {
namespace {

double nowSeconds() {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration<double>(now).count();
}

// The wall clock time: the statistics date the games with it, while the
// engine clock of the timers stays monotonic.
double wallClockSeconds() { return static_cast<double>(std::time(nullptr)); }

// True when every empty cell of the game holds exactly the candidates of
// the board: the auto-fill of the earlier builds, which the hint numbers of
// the hints mode replace. Marks that were written by hand differ from the
// candidates somewhere and make this return false.
bool notesAreAutoFilled(const Game& game) {
    const Masks masks = constraintMasksFor(game.board());
    bool filled = false;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (game.board().get(row, col) != 0) {
                continue;
            }
            const uint16_t candidates = masks.computeCandidates(row, col);
            if (candidates == 0) {
                continue;
            }
            if (game.getNotes(row, col) != candidates) {
                return false;
            }
            filled = true;
        }
    }
    return filled;
}

// Builds the read-only game that the review screen shows from a statistics
// entry.
bool openReviewGame(App* app, const StatsEntry& entry) {
    Board puzzle;
    Board solution;
    Board board;
    std::string error;
    if (!Board::fromString(entry.puzzle, &puzzle, &error) ||
        !Board::fromString(entry.solution, &solution, &error) ||
        !Board::fromString(entry.board, &board, &error)) {
        app->statusText = translateMessage(error);
        return false;
    }
    Game::Options options;
    options.puzzle = puzzle;
    options.solution = solution;
    options.difficulty = entry.difficulty;
    options.now = nowSeconds;
    Game game;
    if (!Game::create(options, &game, &error)) {
        app->statusText = translateMessage(error);
        return false;
    }
    game.restoreState(board, NoteGrid(), NoteGrid(), NoteGrid(), {}, 0, 0, entry.mistakes, 0, {}, {}, true,
                      entry.duration, false, 0.0, false, 0.0);
    app->reviewGame = game;
    app->reviewEntry = entry;
    app->hasReviewGame = true;
    return true;
}

// The state and the move history are written in batches: after
// kSaveBatchMoves moves or kSaveBatchSeconds seconds, whichever comes
// first. Both files stay small, but each write costs a flash cycle, so the
// moves are grouped. Tools and screen changes always flush.
constexpr int kSaveBatchMoves = 8;
constexpr double kSaveBatchSeconds = 20.0;

void flushSave(App* app) {
    appSaveGame(*app, nullptr);
    app->unsavedMoves = 0;
    app->lastSaveAt = nowSeconds();
}

void clearHintState(App* app) {
    app->hintCells.clear();
    app->bannerText.clear();
}

// The message that ends the game: the time it took and the mistakes.
std::string completionText(const Game& game) {
    return std::string(tr("Solved!")) + "  " + formatTime(game.elapsed()) + "  ·  " +
           std::to_string(game.mistakes()) + " " + tr("mistakes");
}

bool writeDigit(App* app, int row, int col, int value, bool asNote, std::string* error) {
    if (asNote) {
        return app->game.toggleNote(row, col, value, error);
    }
    return app->game.place(row, col, value, error);
}

}  // namespace

// The settings file: simple key=value lines, like KindleChess keeps.
bool appLoadSettings(App* app) {
    app->showHints = false;
    app->notesMode = false;
    app->language = Language::English;
    setLanguage(app->language);
    std::string content;
    std::string error;
    if (!storage::readFile(storage::settingsPath(), &content, &error)) {
        return false;
    }
    std::istringstream stream(content);
    std::string line;
    while (std::getline(stream, line)) {
        const size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);
        if (key == "show_hints") {
            app->showHints = value == "1";
        }
        if (key == "notes_mode") {
            app->notesMode = value == "1";
        }
        if (key == "language") {
            app->language = value == "1" ? Language::Vietnamese : Language::English;
            setLanguage(app->language);
        }
    }
    return true;
}

bool appSaveSettings(const App& app) {
    std::string content = "KINDLESUDOKUPLUS_SETTINGS 1\n";
    content += "show_hints=" + std::string(app.showHints ? "1" : "0") + "\n";
    content += "notes_mode=" + std::string(app.notesMode ? "1" : "0") + "\n";
    content += "language=" + std::string(app.language == Language::Vietnamese ? "1" : "0") + "\n";
    const bool saved = storage::writeFile(storage::settingsPath(), content, nullptr);
    return saved;
}

const char* const kDifficultyNames[] = {"beginner", "easy", "medium", "hard", "master", "expert"};

namespace {

// The statistics file of the app (the file may not exist yet).
bool loadStats(Stats* stats) {
    JsonValue data;
    bool backedUp = false;
    std::string backupPath;
    std::string error;
    if (!storage::loadJson(storage::statsPath(), &data, &backedUp, &backupPath, &error)) {
        return false;
    }
    return Stats::fromJson(data, stats, &error);
}

bool saveStats(const Stats& stats) {
    return storage::saveJson(storage::statsPath(), stats.toJson(), nullptr);
}

// Records the finished game in the statistics and retires the games that the
// player left behind.
void updateStats(App* app, bool finished) {
    Stats stats;
    if (!loadStats(&stats)) {
        stats = Stats();
    }
    if (finished) {
        GameRecord record;
        if (!app->game.finish(&record, nullptr)) {
            return;
        }
        StatsEntry entry = Stats::entryFromRecord(record);
        entry.hasId = true;
        entry.id = stats.reserveId();
        // The log dates the game with the wall clock: the engine clock of
        // the timer is monotonic and useless as a calendar date.
        entry.hasStartedAt = app->gameWallStart > 0;
        entry.startedAt = app->gameWallStart;
        entry.hasEndedAt = true;
        entry.endedAt = wallClockSeconds();
        std::string error;
        if (!stats.add(entry, &error)) {
            return;
        }
    } else {
        // A new game replaces the live one: the old game is abandoned.
        stats.abandonInProgress(nowSeconds());
    }
    saveStats(stats);
}

}  // namespace

void appResize(App* app, int width, int height) {
    app->width = width;
    app->height = height;
    app->gameLayout = layout::compute(width, height, layout::scaleFor(width, height));
}

LauncherAction launcherActionAt(const App& app, int x, int y) {
    for (int index = 0; index < launcherItemCount(); ++index) {
        if (launcherItemRect(app, index).contains(x, y)) {
            const std::string id = launcherItemId(index);
            if (id == "continue") {
                return LauncherAction::Continue;
            }
            if (id == "new") {
                return LauncherAction::NewGame;
            }
            if (id == "difficulty") {
                return LauncherAction::Difficulty;
            }
            if (id == "stats") {
                return LauncherAction::Statistics;
            }
            if (id == "games") {
                return LauncherAction::PlayedGames;
            }
            if (id == "help") {
                return LauncherAction::Help;
            }
            if (id == "language") {
                return LauncherAction::Language;
            }
            if (id == "notesopt") {
                return LauncherAction::NotesOption;
            }
            return LauncherAction::Exit;
        }
    }
    return LauncherAction::None;
}

bool appStartGame(App* app, const std::string& difficulty, std::string* error) {
    GeneratorOptions options;
    options.difficulty = difficulty;
    options.rng = Prng(static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count()));
    options.hasSeed = true;
    options.seed = options.rng.state();
    options.maxAttempts = 100;

    GeneratedGame generated;
    if (!Generator::generateGame(options, &generated, error)) {
        return false;
    }

    Game::Options gameOptions;
    gameOptions.puzzle = generated.board;
    gameOptions.solution = generated.solution;
    gameOptions.difficulty = generated.difficulty;
    gameOptions.now = nowSeconds;
    // The pencil marks of the player start empty: they write the numbers
    // they need to remember themselves. The hint numbers of the hints mode
    // are computed from the board on every redraw instead.
    gameOptions.autofillNotes = false;
    gameOptions.hasSeed = generated.hasSeed;
    gameOptions.seed = generated.seed;
    gameOptions.hasId = true;
    gameOptions.id = 1;
    gameOptions.hasTechniques = !generated.techniques.empty();
    gameOptions.techniques = generated.techniques;

    Game game;
    if (!Game::create(gameOptions, &game, error)) {
        return false;
    }
    // The game that was in progress is retired in the statistics.
    updateStats(app, false);

    app->game = game;
    app->hasGame = true;
    app->armedDigit = 0;
    app->eraseMode = false;
    app->completedText.clear();
    app->selectedRow = -1;
    app->selectedCol = -1;
    app->revealedCells.clear();
    // The wall clock time when the game started; the statistics use it to
    // date the game (the engine clock of the timer is monotonic).
    app->gameWallStart = wallClockSeconds();
    app->screen = Screen::Game;
    app->game.resume(nullptr);
    clearHintState(app);
    app->statusText = difficultyLabel(generated.difficulty);
    appSaveGame(*app, nullptr);
    return true;
}


bool appLoadGame(App* app, std::string* error) {
    JsonValue data;
    bool backedUp = false;
    std::string backupPath;
    if (!storage::loadJson(storage::savePath(), &data, &backedUp, &backupPath, error)) {
        return false;
    }
    Game game;
    if (!restoreGame(data, nowSeconds, &game, error)) {
        return false;
    }
    app->game = game;
    // The saves of the earlier builds carried the candidate numbers of
    // every empty cell (the old auto-fill); the hint numbers replace them,
    // so such a grid is dropped when the game is loaded. Marks that were
    // written by hand differ from the candidates and are kept.
    if (notesAreAutoFilled(app->game)) {
        app->game.clearPencilMarks();
    }
    app->hasGame = true;
    app->armedDigit = 0;
    app->eraseMode = false;
    app->selectedRow = -1;
    app->selectedCol = -1;
    app->revealedCells.clear();
    // The undo history file restores the stack of the last moves; a stale
    // or broken file only means the older moves cannot be undone.
    JsonValue historyData;
    if (storage::loadJson(storage::undoPath(), &historyData, &backedUp, &backupPath, nullptr)) {
        std::string historyError;
        if (!restoreHistory(historyData, &app->game, &historyError)) {
            std::fprintf(stderr, "kindlesudokuplus: the undo history was not restored: %s\n",
                         historyError.c_str());
        }
    }
    // The game started some time before now: the wall clock moment is
    // approximated from the seconds the game has already run.
    app->gameWallStart = wallClockSeconds() - app->game.elapsed();
    app->screen = Screen::Game;
    app->game.resume(nullptr);
    clearHintState(app);
    return true;
}

bool appSaveGame(const App& app, std::string* error) {
    // A finished game has no save: the files were removed when it was won,
    // and no later flush may bring them back.
    if (!app.hasGame || app.game.isFinished()) {
        return true;
    }
    // The state and the move history are written together; both files stay
    // small no matter how long the game runs.
    if (!storage::saveJson(storage::savePath(), serializeGame(app.game), error)) {
        return false;
    }
    return storage::saveJson(storage::undoPath(), serializeHistory(app.game), error);
}

bool appIsGenerating(const App& app) { return app.generating; }

bool appGenerateDue(App* app) {
    if (!app->generating) {
        return false;
    }
    app->generating = false;
    std::string error;
    bool started = false;
    if (!app->pendingDifficulty.empty()) {
        started = appStartGame(app, app->pendingDifficulty, &error);
    }
    if (!started && !error.empty()) {
        app->statusText = translateMessage(error);
    }
    return true;
}

int difficultyPickerActionAt(const App& app, int x, int y) {
    for (int index = 0; index < kDifficultyCount + 1; ++index) {
        if (pickerRow(app, index).contains(x, y)) {
            return index;
        }
    }
    return -1;
}

bool appTouch(App* app, int x, int y) {
    // The difficulty picker sits over every screen and takes the touches
    // first.
    if (app->showDifficultyPicker) {
        const int choice = difficultyPickerActionAt(*app, x, y);
        if (choice < 0) {
            return false;
        }
        if (choice == kDifficultyCount) {
            // The cancel row below the entries.
            app->showDifficultyPicker = false;
            return true;
        }
        app->showDifficultyPicker = false;
        // The generation is run by the main loop after the notice has been
        // drawn: a hard tier can search for a while.
        app->generating = true;
        app->pendingDifficulty = kDifficultyNames[static_cast<size_t>(choice)];
        app->statusText = tr("Generating...");
        return true;
    }

    if (app->screen == Screen::Launcher) {
        const LauncherAction action = launcherActionAt(*app, x, y);
        switch (action) {
            case LauncherAction::Continue: {
                std::string error;
                if (appLoadGame(app, &error)) {
                    app->statusText.clear();
                    return true;
                }
                app->statusText = translateMessage(error);
                return true;
            }
            case LauncherAction::NewGame: {
                std::string error;
                if (!appStartGame(app, "easy", &error)) {
                    app->statusText = translateMessage(error);
                }
                return true;
            }
            case LauncherAction::Difficulty: {
                app->showDifficultyPicker = true;
                app->difficultyIndex = 2;
                return true;
            }
            case LauncherAction::Statistics: {
                app->statsValid = loadStats(&app->stats);
                app->statsLoaded = true;
                app->screen = Screen::Stats;
                return true;
            }
            case LauncherAction::PlayedGames: {
                app->statsValid = loadStats(&app->stats);
                app->statsLoaded = true;
                app->gamesPage = 0;
                app->screen = Screen::Games;
                return true;
            }
            case LauncherAction::NotesOption: {
                // The hints toggle: with the hints on the app draws the
                // candidate numbers of every empty cell and the manual
                // notes of the player are hidden; with the hints off the
                // player writes their own notes, which stay on the board.
                app->showHints = !app->showHints;
                app->notesMode = !app->showHints;
                appSaveSettings(*app);
                return true;
            }
            case LauncherAction::Help: {
                app->screen = Screen::Help;
                return true;
            }
            case LauncherAction::Language: {
                // The launcher speaks the language of the item itself, so the
                // cycle English -> Vietnamese -> English is one tap apart.
                app->language = app->language == Language::English ? Language::Vietnamese : Language::English;
                setLanguage(app->language);
                appSaveSettings(*app);
                return true;
            }
            case LauncherAction::Exit: {
                // The game is saved on the way out.
                flushSave(app);
                app->shouldExit = true;
                return true;
            }
            default:
                return false;
        }
    }

    if (app->screen == Screen::Stats || app->screen == Screen::Help) {
        // A touch anywhere goes back to the launcher.
        app->screen = Screen::Launcher;
        app->statsLoaded = false;
        return true;
    }

    if (app->screen == Screen::Games) {
        const std::vector<StatsEntry> games = app->stats.list();
        const int pages = static_cast<int>((games.size() + kGamesPerPage - 1) / kGamesPerPage);
        const int page = std::min(app->gamesPage, std::max(0, pages - 1));
        if (page > 0 && gamesPrevRect(*app).contains(x, y)) {
            app->gamesPage = page - 1;
            return true;
        }
        if (page + 1 < pages && gamesNextRect(*app).contains(x, y)) {
            app->gamesPage = page + 1;
            return true;
        }
        const int first = page * kGamesPerPage;
        const int last = std::min(static_cast<int>(games.size()), first + kGamesPerPage);
        for (int index = first; index < last; ++index) {
            if (gamesRowRect(*app, index - first).contains(x, y)) {
                if (openReviewGame(app, games[static_cast<size_t>(index)])) {
                    app->reviewIndex = index;
                    app->screen = Screen::GameReview;
                }
                return true;
            }
        }
        // A touch anywhere else goes back to the launcher.
        app->screen = Screen::Launcher;
        app->statsLoaded = false;
        return true;
    }

    if (app->screen == Screen::GameReview) {
        // A touch anywhere goes back to the list.
        app->screen = Screen::Games;
        app->hasReviewGame = false;
        app->reviewIndex = -1;
        return true;
    }

    if (!app->hasGame) {
        return false;
    }

    const layout::Hit hit = layout::hitTest(app->gameLayout, x, y);
    if (hit.kind == layout::HitKind::Number) {
        // The digit bar is the pen: a tap arms the digit and clears the
        // selection, so nothing on the board changes yet. Tapping the same
        // digit again keeps it armed, so a hasty double tap cannot cancel
        // the choice; the armed digit is written when the player taps a cell
        // afterwards.
        app->armedDigit = hit.index;
        app->selectedRow = -1;
        app->selectedCol = -1;
        return true;
    }
    if (hit.kind == layout::HitKind::Cell) {
        if (app->game.isFinished()) {
            // The game is over: the taps change nothing, so the message of
            // the end of the game stays on the board.
            return true;
        }
        // The erase mode clears the tapped cell: no armed digit needed.
        if (app->eraseMode) {
            std::string error;
            if (!app->game.erase(hit.row, hit.col, &error)) {
                app->statusText = translateMessage(error);
            } else {
                app->selectedRow = hit.row;
                app->selectedCol = hit.col;
                app->statusText.clear();
            }
            clearHintState(app);
            ++app->unsavedMoves;
            if (app->unsavedMoves >= kSaveBatchMoves ||
                nowSeconds() - app->lastSaveAt >= kSaveBatchSeconds) {
                flushSave(app);
            }
            return true;
        }
        if (app->armedDigit == 0) {
            app->selectedRow = hit.row;
            app->selectedCol = hit.col;
            return true;
        }
        // The write happens on the touch down: the release of a touch screen
        // can arrive late, and the app must not depend on its timing.
        const bool asNote = app->notesMode;
        std::string error;
        if (!writeDigit(app, hit.row, hit.col, app->armedDigit, asNote, &error)) {
            // A rejected move (a note on a filled cell, a given cell) shows
            // its reason in the status line.
            app->statusText = translateMessage(error);
        } else {
            // The timer takes the status line back, and the selection moves
            // to the cell that was written.
            app->selectedRow = hit.row;
            app->selectedCol = hit.col;
            app->statusText.clear();
            // A digit that is already present in its row, its column or its
            // box is reported right away: the move is still allowed (the
            // engine counts the mistake), but the player should not have to
            // hunt for the conflict themselves.
            if (!asNote) {
                const std::vector<std::pair<int, int>> conflicts = app->game.conflicts();
                const bool inConflict =
                    std::find(conflicts.begin(), conflicts.end(),
                              std::make_pair(hit.row, hit.col)) != conflicts.end();
                if (inConflict) {
                    app->statusText = tr("This digit is already in the row, the column or the box.");
                }
            }
        }
        clearHintState(app);
        // A solved board ends the game and lands in the statistics. The save
        // and the undo history are removed with the finished game, like the
        // plugin does.
        if (app->game.isWon() && !app->game.isFinished()) {
            updateStats(app, true);
            app->completedText = completionText(app->game);
            storage::removeFile(storage::savePath());
            storage::removeFile(storage::undoPath());
            return true;
        }
        // The save file and the undo file are written together in batches;
        // a killed app loses at most the last few moves.
        ++app->unsavedMoves;
        if (app->unsavedMoves >= kSaveBatchMoves ||
            nowSeconds() - app->lastSaveAt >= kSaveBatchSeconds) {
            flushSave(app);
        }
        return true;
    }
    if (hit.kind == layout::HitKind::Tool) {
        std::string error;
        if (hit.id == "undo") {
            app->game.undo(&error);
            clearHintState(app);
        } else if (hit.id == "redo") {
            app->game.redo(&error);
            clearHintState(app);
        } else if (hit.id == "notes") {
            // The manual notes of the player are only available while the
            // hint numbers are off (the tool is grey then). The modes are
            // exclusive: turning one on turns the other off.
            if (!app->showHints) {
                app->notesMode = !app->notesMode;
                app->eraseMode = false;
                appSaveSettings(*app);
            }
        } else if (hit.id == "erase") {
            app->eraseMode = !app->eraseMode;
            app->notesMode = false;
        } else if (hit.id == "check") {
            if (app->game.isFinished()) {
                // The game is over: the check repeats the message of the end
                // of the game instead of claiming that no cell is wrong.
                app->statusText = app->completedText;
            } else {
                // The check reports the state of the board: the cells that
                // are wrong, the cells that are still empty and, when the
                // board is solved, the end of the game.
                const std::vector<std::pair<int, int>> wrong = app->game.checkForErrors(&error);
                (void)error;
                app->revealedCells.clear();
                for (const auto& cell : wrong) {
                    app->revealedCells.insert(cell.first * 9 + cell.second);
                }
                const Game::Progress progress = app->game.progress();
                const int empty = progress.total - progress.filled;
                if (wrong.empty() && empty == 0) {
                    // The board is solved: the game ends here.
                    updateStats(app, true);
                    app->completedText = completionText(app->game);
                    app->statusText = app->completedText;
                    storage::removeFile(storage::savePath());
                    storage::removeFile(storage::undoPath());
                } else if (!wrong.empty()) {
                    app->statusText = std::string(tr("Some entries are wrong")) + ": " +
                                      std::to_string(wrong.size());
                } else {
                    app->statusText = std::string(tr("Empty cells")) + ": " + std::to_string(empty);
                }
            }
        } else if (hit.id == "hint") {
            // The hint only reads the board: it works in both modes, so the
            // player can ask for the next technique while writing their own
            // notes as well.
            HintResult result;
            if (!app->game.hint(&result, &error)) {
                app->statusText = translateMessage(error);
            } else if (result.status == HintResult::Status::Available) {
                app->hintCells.clear();
                for (const auto& cell : result.pattern.cells) {
                    app->hintCells.push_back(cell.first * 9 + cell.second);
                }
                app->bannerText = techniqueLabel(result.technique.id);
            } else {
                app->bannerText = tr("No hint available");
            }
        } else if (hit.id == "menu") {
            // The play timer stops while the player is in the menu.
            app->game.pause(nullptr);
            app->screen = Screen::Launcher;
            app->completedText.clear();
        }
        flushSave(app);
        return true;
    }
    return false;
}

void appDraw(App* app, cairo_t* context) {
    // The difficulty picker sits over every screen.
    if (app->showDifficultyPicker) {
        drawDifficultyPicker(context, *app);
        return;
    }

    switch (app->screen) {
        case Screen::Launcher:
            drawLauncherScreen(context, *app);
            break;
        case Screen::Game:
            if (!app->hasGame) {
                // No game to show (a failed start): the launcher stays.
                drawLauncherScreen(context, *app);
                break;
            }
            drawGameScreen(context, *app);
            break;
        case Screen::Stats:
            drawStatsScreen(context, *app);
            break;
        case Screen::Games:
            drawGamesScreen(context, *app);
            break;
        case Screen::GameReview:
            drawGameReviewScreen(context, *app);
            break;
        case Screen::Help:
            drawHelpScreen(context, *app);
            break;
    }
}

}  // namespace ksp
