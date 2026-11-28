// The board screen.
//
// The drawing of the game: the grid, the cells, the number row, the tool row
// and the hint banner. It follows the plugin's sudokuview.lua: the digit bar
// is the "pen", the notes live in a 3x3 grid inside the cell and the wrong
// entries carry a strikethrough.

#pragma once

#include <cairo.h>
#include <string>
#include <vector>

#include "app.h"
#include "ui/layout.h"

namespace ksp {

// The rows of one page of the played games list.
constexpr int kGamesPerPage = 8;

// Draws the whole game screen.
void drawGameScreen(cairo_t* context, const App& app);

// Draws the launcher menu.
void drawLauncherScreen(cairo_t* context, const App& app);

// Draws the difficulty picker over the game screen.
void drawDifficultyPicker(cairo_t* context, const App& app);

// Draws the statistics screen.
void drawStatsScreen(cairo_t* context, const App& app);

// Draws the played games list (kGamesPerPage rows per page).
void drawGamesScreen(cairo_t* context, const App& app);

// Draws the read-only board of a played game.
void drawGameReviewScreen(cairo_t* context, const App& app);

// Draws the help screen.
void drawHelpScreen(cairo_t* context, const App& app);

// The rectangle of a launcher entry (for the touch handling).
layout::Rect launcherItemRect(const App& app, int index);

// The rectangle of a row of the difficulty picker.
layout::Rect pickerRow(const App& app, int index);

// The geometry of the played games screen (for the touch handling): the row
// of the current page and the two page buttons.
layout::Rect gamesRowRect(const App& app, int index);
layout::Rect gamesPrevRect(const App& app);
layout::Rect gamesNextRect(const App& app);

// The number of the launcher entries.
int launcherItemCount();

// The id of a launcher entry.
const char* launcherItemId(int index);

}  // namespace ksp
