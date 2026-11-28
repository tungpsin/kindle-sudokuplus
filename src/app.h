// The state of the app and the actions of the touch interface.
//
// The app owns the game, the screen and the interaction state (the armed
// digit, the notes mode, the selected cell). The engine stays outside.

#pragma once

#include <cairo.h>
#include <set>
#include <string>
#include <vector>

#include "game/game_state.h"
#include "game/stats.h"
#include "ui/i18n.h"
#include "ui/layout.h"

namespace ksp {

// The screens of the app.
enum class Screen { Launcher, Game, Stats, Help, Games, GameReview };

// The launcher entries.
enum class LauncherAction {
    None,
    Continue,
    NewGame,
    Difficulty,
    Statistics,
    PlayedGames,
    Help,
    Language,
    NotesOption,
    Exit
};

struct App {
    Screen screen = Screen::Launcher;
    Language language = Language::English;
    double fontSize = 34.0;
    int width = 0;
    int height = 0;
    layout::Layout gameLayout;

    // The game screen.
    Game game;
    bool hasGame = false;
    int armedDigit = 0;  // 0 = nothing armed
    bool notesMode = false;
    int selectedRow = -1;
    int selectedCol = -1;
    std::set<int> revealedCells;
    std::vector<int> hintCells;
    std::string bannerText;
    // The message that ends the game ("Solved! 12:34 - 2 mistakes"). It has
    // its own field: a tap on the board must not wipe it.
    std::string completedText;
    std::string statusText;
    int menuIndex = 0;

    // The hint numbers: when set, the app draws the candidates it computes
    // from the board into every empty cell, and the pencil marks of the
    // player are hidden (they stay in the game and come back when the hints
    // are turned off). The "Ghi chú" tool is disabled while the hints are
    // on. The option is off by default and lives in the settings file.
    bool showHints = false;

    // The statistics, read once when the screen is entered.
    bool statsLoaded = false;
    Stats stats;
    bool statsValid = false;

    // The launcher.
    bool showDifficultyPicker = false;
    int difficultyIndex = 0;

    // Set when the player asked to leave; the main loop quits.
    bool shouldExit = false;

    // The erase mode: the cell taps clear the cell instead of writing.
    // Exclusive with the notes mode; off by default, not persisted.
    bool eraseMode = false;

    // The state file and the undo file (the last moves) are written in
    // batches: a killed app loses at most the last few moves. Tools, screen
    // changes and the exit always flush.
    int unsavedMoves = 0;
    double lastSaveAt = 0.0;

    // The wall clock moment the current game started at; the statistics log
    // dates the game with it.
    double gameWallStart = 0.0;

    // The played games screen: the page of the list (kGamesPerPage rows per
    // page) and the game shown by the review screen.
    int gamesPage = 0;
    int reviewIndex = -1;
    StatsEntry reviewEntry;
    bool hasReviewGame = false;
    Game reviewGame;

    // A generation in progress: the main loop runs it after the screen with
    // the notice has been drawn.
    bool generating = false;
    std::string pendingDifficulty;
};

// The difficulties of the picker.
extern const char* const kDifficultyNames[];
constexpr int kDifficultyCount = 6;

// Recomputes the layout for a new window size.
void appResize(App* app, int width, int height);

// The launcher entry at a point (for the touch handling).
LauncherAction launcherActionAt(const App& app, int x, int y);

// The entry of the difficulty picker at a point (-1 when there is none).
int difficultyPickerActionAt(const App& app, int x, int y);

// A touch on the screen. Returns true when the screen has to be redrawn.
bool appTouch(App* app, int x, int y);

// Runs a generation that was deferred by a touch. Returns true when a
// generation was due (the screen has to be redrawn).
bool appGenerateDue(App* app);

// True while a deferred generation is pending.
bool appIsGenerating(const App& app);

// Draws the current screen.
void appDraw(App* app, cairo_t* context);

// Starts a new game of the given difficulty.
bool appStartGame(App* app, const std::string& difficulty, std::string* error);

// Loads the saved game (the save file of the app).
bool appLoadGame(App* app, std::string* error);

// The settings file of the app.
bool appLoadSettings(App* app);
bool appSaveSettings(const App& app);

// Writes the game to the save file.
bool appSaveGame(const App& app, std::string* error);

}  // namespace ksp
