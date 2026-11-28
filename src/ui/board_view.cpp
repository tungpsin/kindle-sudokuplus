#include "ui/board_view.h"

#include <algorithm>
#include <cmath>
#include <ctime>

#include "engine/candidates.h"
#include "engine/techniques/flags.h"
#include "engine/util.h"
#include "game/stats.h"
#include "ui/i18n.h"
#include "ui/theme.h"

namespace ksp {
namespace {

void setGrey(cairo_t* context, double value) { cairo_set_source_rgb(context, value, value, value); }

// Draws a text centred in a rectangle. The font shrinks until the text fits,
// so a large font setting never overflows its button.
void drawTextCentered(cairo_t* context, const std::string& text, const layout::Rect& rect, double fontSize, double grey,
                      bool bold) {
    setGrey(context, grey);
    cairo_select_font_face(context, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    double size = fontSize;
    while (size > 8.0) {
        cairo_set_font_size(context, size);
        cairo_text_extents_t extents;
        cairo_text_extents(context, text.c_str(), &extents);
        if (extents.width <= rect.w - 4) {
            break;
        }
        size -= 1.0;
    }
    cairo_text_extents_t extents;
    cairo_text_extents(context, text.c_str(), &extents);
    cairo_font_extents_t fontExtents;
    cairo_font_extents(context, &fontExtents);
    const double baseline = rect.y + (rect.h + fontExtents.ascent - fontExtents.descent) / 2.0;
    cairo_move_to(context, rect.x + (rect.w - extents.width) / 2.0 - extents.x_bearing, baseline);
    cairo_show_text(context, text.c_str());
}

void drawTextLeft(cairo_t* context, const std::string& text, double x, double y, double fontSize, double grey) {
    setGrey(context, grey);
    cairo_select_font_face(context, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(context, fontSize);
    cairo_move_to(context, x, y);
    cairo_show_text(context, text.c_str());
}

// A bar across a cell: the strikethrough of a wrong entry.
void drawStrike(cairo_t* context, const layout::Rect& rect, double grey) {
    setGrey(context, grey);
    cairo_rectangle(context, rect.x + 2, rect.y + rect.h / 2.0 - 1.0, rect.w - 4, 2.0);
    cairo_fill(context);
}

// A frame drawn as four filled rectangles: the strokes of the device's cairo
// render slowly and spill over the cell border, so every frame of the board
// is filled instead. The frame stays inside the cell.
void drawFrame(cairo_t* context, const layout::Rect& rect, double thickness, double grey) {
    const double inset = 1.0;
    const double x = rect.x + inset;
    const double y = rect.y + inset;
    const double w = rect.w - 2 * inset;
    const double h = rect.h - 2 * inset;
    const double t = std::min(thickness, std::min(w, h) / 2.0);

    setGrey(context, grey);
    cairo_rectangle(context, x, y, w, t);
    cairo_rectangle(context, x, y + h - t, w, t);
    cairo_rectangle(context, x, y, t, h);
    cairo_rectangle(context, x + w - t, y, t, h);
    cairo_fill(context);
}

void drawGrid(cairo_t* context, const layout::Layout& layout) {
    // The strokes of the device's cairo are pathologically slow for long
    // lines (the grid took half a second on a Paperwhite), so the lines are
    // drawn as thin filled rectangles instead: one path for all the thin
    // lines and one for the thick ones.
    {
        setGrey(context, theme::kGridThin);
        for (int index = 0; index < 8; ++index) {
            if (index % 3 == 2) {
                continue;
            }
            const int offset = layout::cellOffset(index, layout.cell, layout.thin, layout.thick) + layout.cell;
            cairo_rectangle(context, layout.grid.x, layout.grid.y + offset, layout.grid.w, layout.thin);
            cairo_rectangle(context, layout.grid.x + offset, layout.grid.y, layout.thin, layout.grid.h);
        }
        cairo_fill(context);
    }
    {
        setGrey(context, theme::kGridThick);
        for (int index = 0; index < 8; ++index) {
            if (index % 3 != 2) {
                continue;
            }
            const int offset = layout::cellOffset(index, layout.cell, layout.thin, layout.thick) + layout.cell;
            cairo_rectangle(context, layout.grid.x, layout.grid.y + offset - layout.thick / 2, layout.grid.w,
                            layout.thick);
            cairo_rectangle(context, layout.grid.x + offset - layout.thick / 2, layout.grid.y, layout.thick,
                            layout.grid.h);
        }
        cairo_fill(context);
    }
}

void drawNotes(cairo_t* context, const layout::Rect& rect, uint16_t mask, double fontSize) {
    const double third = rect.w / 3.0;
    cairo_select_font_face(context, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(context, fontSize);
    for (int digit = 1; digit <= 9; ++digit) {
        if ((mask & (1u << (digit - 1))) == 0) {
            continue;
        }
        const int index = digit - 1;
        const int column = index % 3;
        const int row = index / 3;
        const std::string text = std::string(1, static_cast<char>('0' + digit));
        cairo_text_extents_t extents;
        cairo_text_extents(context, text.c_str(), &extents);
        cairo_font_extents_t fontExtents;
        cairo_font_extents(context, &fontExtents);
        setGrey(context, theme::kNote);
        const double baseline =
            rect.y + row * third + (third + fontExtents.ascent - fontExtents.descent) / 2.0;
        cairo_move_to(context, rect.x + column * third + (third - extents.width) / 2.0 - extents.x_bearing, baseline);
        cairo_show_text(context, text.c_str());
    }
}

// The hint numbers: the candidates the app computes from the board, drawn
// into every empty cell while the hints are on. They follow the moves, so
// they are recomputed on every redraw.
void drawHintNumbers(cairo_t* context, const App& app) {
    const layout::Layout& layout = app.gameLayout;
    const Game& game = app.game;
    const Masks masks = constraintMasksFor(game.board());
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (game.get(row, col) != 0) {
                continue;
            }
            const uint16_t hintNumbers = masks.computeCandidates(row, col);
            if (hintNumbers != 0) {
                drawNotes(context, layout::cellRect(layout, row, col), hintNumbers, layout.fontNotes);
            }
        }
    }
}

// The user notes: the pencil marks the player wrote with the notes mode,
// shown while the hints are off. They stay in the game while the hints are
// on and come back when the hints are turned off again.
void drawUserNotes(cairo_t* context, const App& app) {
    const layout::Layout& layout = app.gameLayout;
    const Game& game = app.game;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (game.get(row, col) != 0) {
                continue;
            }
            const uint16_t userNotes = game.getNotes(row, col);
            if (userNotes != 0) {
                drawNotes(context, layout::cellRect(layout, row, col), userNotes, layout.fontNotes);
            }
        }
    }
}

void drawCells(cairo_t* context, const App& app) {
    const layout::Layout& layout = app.gameLayout;
    const Game& game = app.game;

    std::vector<int> digitCells;
    if (app.armedDigit != 0) {
        // Only the cells that hold the placed digit are framed: the pencil
        // marks of the empty cells stay clean.
        digitCells = game.placedDigitCells(app.armedDigit);
    }
    const std::vector<int>& hintCells = app.hintCells;

    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            const layout::Rect rect = layout::cellRect(layout, row, col);
            const uint8_t value = game.get(row, col);
            const bool selected = app.selectedRow == row && app.selectedCol == col;
            const bool wrong = app.revealedCells.count(row * 9 + col) > 0;

            if (selected) {
                setGrey(context, theme::kSelectionCell);
                cairo_rectangle(context, rect.x, rect.y, rect.w, rect.h);
                cairo_fill(context);
            }
            const bool hinted = std::find(hintCells.begin(), hintCells.end(), row * 9 + col) != hintCells.end();
            const bool matchesArmed =
                std::find(digitCells.begin(), digitCells.end(), row * 9 + col) != digitCells.end();
            if (hinted) {
                // The cells of the hint pattern carry a solid frame.
                drawFrame(context, rect, std::max(1.5, layout.cell * 0.022), theme::kDigit);
            } else if (matchesArmed) {
                // The cells that hold the armed digit carry a bold frame and
                // keep the colour of the board.
                drawFrame(context, rect, std::max(2.5, layout.cell * 0.035), theme::kGridThick);
            }

            if (value != 0) {
                const bool given = game.isGiven(row, col);
                const std::string text = std::string(1, static_cast<char>('0' + value));
                // The digits of the puzzle are grey and light, the digits
                // of the player are black and bold: the two must be easy to
                // tell apart at a glance on an e-ink screen.
                drawTextCentered(context, text, rect, given ? layout.fontGiven : layout.fontUser,
                                 given ? theme::kGiven : theme::kDigit, !given);
                if (wrong) {
                    drawStrike(context, rect, theme::kDigit);
                }
            }
        }
    }
}

void drawNumberRow(cairo_t* context, const App& app) {
    const layout::Layout& layout = app.gameLayout;
    const std::vector<int> completed = app.game.completedDigits();

    for (int digit = 1; digit <= 9; ++digit) {
        const layout::Rect& rect = layout.numberButtons[static_cast<size_t>(digit - 1)];
        const bool armed = app.armedDigit == digit;
        const bool done = std::find(completed.begin(), completed.end(), digit) != completed.end();

        if (armed) {
            setGrey(context, theme::kSelection);
            cairo_rectangle(context, rect.x, rect.y, rect.w, rect.h);
            cairo_fill(context);
        }
        const std::string text = std::string(1, static_cast<char>('0' + digit));
        drawTextCentered(context, text, rect, layout.fontDigit,
                         armed ? theme::kSelectionText : (done ? theme::kDisabled : theme::kDigit), true);
    }
}

void drawToolRow(cairo_t* context, const App& app) {
    const layout::Layout& layout = app.gameLayout;
    for (size_t index = 0; index < layout.toolButtons.size(); ++index) {
        const layout::Rect& rect = layout.toolButtons[index];
        const std::string id = layout::kToolIds[index];
        std::string label;
        if (id == "undo") {
            label = tr("Undo");
        } else if (id == "redo") {
            label = tr("Redo");
        } else if (id == "notes") {
            label = app.notesMode ? tr("Notes: on") : tr("Notes");
        } else if (id == "erase") {
            label = app.eraseMode ? tr("Erase: on") : tr("Erase");
        } else if (id == "check") {
            label = tr("Check");
        } else if (id == "hint") {
            label = tr("Hint");
        } else {
            label = tr("Menu");
        }
        bool enabled = true;
        if (id == "undo") {
            enabled = app.game.canUndo();
        } else if (id == "redo") {
            enabled = app.game.canRedo();
        } else if (id == "notes") {
            // The manual notes of the player are only available while the
            // hint numbers are off.
            enabled = !app.showHints;
        }
        drawTextCentered(context, label, rect, layout.fontLabel, enabled ? theme::kDigit : theme::kDisabled, false);
    }
}

// The rows of a list screen: the title, the entries and a footer line.
layout::Rect listRow(const App& app, int index, int count) {
    layout::Rect rect;
    const int top = app.gameLayout.margin * 3;
    const int available = app.height - top - app.gameLayout.margin * 3;
    const int height = std::max(36, available / std::max(1, count + 1));
    rect.x = app.gameLayout.margin * 3;
    rect.w = app.width - 6 * app.gameLayout.margin;
    rect.y = top + index * height;
    rect.h = height - app.gameLayout.gap;
    return rect;
}

}  // namespace

layout::Rect pickerRow(const App& app, int index) {
    return listRow(app, index, kDifficultyCount + 1);
}

void drawGameScreen(cairo_t* context, const App& app) {
    const layout::Layout& layout = app.gameLayout;

    setGrey(context, theme::kPage);
    cairo_rectangle(context, 0, 0, layout.width, layout.height);
    cairo_fill(context);

    setGrey(context, theme::kBoard);
    cairo_rectangle(context, layout.grid.x, layout.grid.y, layout.grid.w, layout.grid.h);
    cairo_fill(context);

    drawGrid(context, layout);
    drawCells(context, app);
    if (app.showHints) {
        drawHintNumbers(context, app);
    } else {
        drawUserNotes(context, app);
    }
    drawNumberRow(context, app);
    drawToolRow(context, app);

    if (!app.completedText.empty()) {
        // The end of the game has the priority: it must stay visible.
        drawTextCentered(context, app.completedText, layout.banner, layout.fontLabel, theme::kDigit, false);
    } else if (!app.bannerText.empty()) {
        drawTextCentered(context, app.bannerText, layout.banner, layout.fontLabel, theme::kDigit, false);
    } else if (!app.statusText.empty()) {
        // The last message of the app (a rejected move, the result of a
        // check) takes the place of the hint banner.
        drawTextCentered(context, app.statusText, layout.banner, layout.fontLabel, theme::kDigit, false);
    } else {
        // The play timer and the difficulty of the current game.
        const std::string line =
            std::string(difficultyLabel(app.game.difficulty())) + "  ·  " + formatTime(app.game.elapsed());
        drawTextCentered(context, line, layout.banner, layout.fontLabel, theme::kNote, false);
    }
}

int launcherItemCount() { return 9; }

const char* launcherItemId(int index) {
    static const char* const kIds[] = {"continue", "new", "difficulty", "stats", "games",
                                        "help",    "language", "notesopt",  "exit"};
    if (index < 0 || index >= launcherItemCount()) {
        return "";
    }
    return kIds[index];
}

layout::Rect launcherItemRect(const App& app, int index) {
    layout::Rect rect;
    const int count = launcherItemCount();
    const int height = std::max(40, (app.height - 4 * app.gameLayout.margin) / (count + 1));
    const int top = app.gameLayout.margin + height / 2;
    rect.x = app.gameLayout.margin * 2;
    rect.w = app.width - 4 * app.gameLayout.margin;
    rect.y = top + index * height;
    rect.h = height - app.gameLayout.gap;
    return rect;
}

void drawDifficultyPicker(cairo_t* context, const App& app) {
    // The picker covers the screen with its own page.
    setGrey(context, theme::kPage);
    cairo_rectangle(context, 0, 0, app.width, app.height);
    cairo_fill(context);

    for (int index = 0; index < kDifficultyCount; ++index) {
        const layout::Rect rect = listRow(app, index, kDifficultyCount + 1);
        const std::string label = difficultyLabel(kDifficultyNames[index]);
        drawTextCentered(context, label, rect, 34.0, theme::kDigit, index == app.difficultyIndex);
    }
    const layout::Rect cancel = listRow(app, kDifficultyCount, kDifficultyCount + 1);
    drawTextCentered(context, tr("Cancel"), cancel, 34.0, theme::kDigit, false);
}

void drawStatsScreen(cairo_t* context, const App& app) {
    setGrey(context, theme::kPage);
    cairo_rectangle(context, 0, 0, app.width, app.height);
    cairo_fill(context);

    const Stats& stats = app.stats;
    const StatsSummary summary = stats.summary();

    drawTextCentered(context, tr("Statistics"), layout::Rect{0, app.gameLayout.margin, app.width, 60}, 40.0,
                     theme::kDigit, true);

    std::vector<std::string> lines;
    lines.push_back(std::string(tr("Games played")) + ": " + std::to_string(summary.gamesPlayed));
    lines.push_back(std::string(tr("Finished")) + ": " + std::to_string(summary.finishedCount));
    lines.push_back(std::string(tr("Given up")) + ": " + std::to_string(summary.givenUpCount));
    lines.push_back(std::string(tr("Best streak")) + ": " + std::to_string(summary.bestStreak));
    if (summary.hasAvgDuration) {
        lines.push_back(std::string(tr("Average time")) + ": " + formatTime(summary.avgDuration));
    }
    if (summary.hasAvgMistakes) {
        lines.push_back(std::string(tr("Average mistakes")) + ": " +
                        std::to_string(static_cast<int>(summary.avgMistakes)));
    }
    for (const auto& item : summary.hintsPerTechnique) {
        lines.push_back(techniqueLabel(item.first) + ": " + std::to_string(item.second));
    }

    double y = app.gameLayout.margin * 4.0 + 60.0;
    for (const std::string& line : lines) {
        drawTextLeft(context, line, app.gameLayout.margin * 3, y, 26.0, theme::kDigit);
        y += 38.0;
        if (y > app.height - app.gameLayout.margin * 3) {
            break;
        }
    }
    drawTextCentered(context, tr("Touch to go back"),
                     layout::Rect{0, app.height - 60, app.width, 50}, 24.0, theme::kDisabled, false);
}

namespace {

// The wall clock moment of a log entry, in the day/month hour:minute form.
std::string formatDateTime(double epochSeconds) {
    const std::time_t seconds = static_cast<std::time_t>(epochSeconds);
    std::tm broken = {};
    localtime_r(&seconds, &broken);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%d/%m %H:%M", &broken);
    return buffer;
}

std::string gameRowLabel(const StatsEntry& entry) {
    std::string line = entry.hasStartedAt ? formatDateTime(entry.startedAt) : std::string("--/-- --:--");
    line += "  ·  " + std::string(difficultyLabel(entry.difficulty));
    line += "  ·  " + formatTime(entry.duration);
    line += "  ·  " + std::to_string(entry.mistakes) + " " + tr("mistakes");
    return line;
}

}  // namespace

layout::Rect gamesRowRect(const App& app, int index) {
    layout::Rect rect;
    const int top = app.gameLayout.margin * 3 + 64;
    const int footer = 100;
    const int available = app.height - top - footer - app.gameLayout.margin * 2;
    const int height = std::max(36, available / kGamesPerPage);
    rect.x = app.gameLayout.margin * 2;
    rect.w = app.width - 4 * app.gameLayout.margin;
    rect.y = top + index * height;
    rect.h = height - app.gameLayout.gap;
    return rect;
}

layout::Rect gamesPrevRect(const App& app) {
    layout::Rect rect;
    const int width = app.width - 4 * app.gameLayout.margin;
    rect.x = app.gameLayout.margin * 2;
    rect.w = width / 2 - app.gameLayout.gap;
    rect.y = app.height - 100;
    rect.h = 44;
    return rect;
}

layout::Rect gamesNextRect(const App& app) {
    layout::Rect rect;
    const int width = app.width - 4 * app.gameLayout.margin;
    rect.x = app.gameLayout.margin * 2 + width / 2 + app.gameLayout.gap;
    rect.w = width / 2 - app.gameLayout.gap;
    rect.y = app.height - 100;
    rect.h = 44;
    return rect;
}

void drawGamesScreen(cairo_t* context, const App& app) {
    setGrey(context, theme::kPage);
    cairo_rectangle(context, 0, 0, app.width, app.height);
    cairo_fill(context);

    drawTextCentered(context, tr("Played games"), layout::Rect{0, app.gameLayout.margin, app.width, 60}, 40.0,
                     theme::kDigit, true);

    const std::vector<StatsEntry> games = app.stats.list();
    const int pages = static_cast<int>((games.size() + kGamesPerPage - 1) / kGamesPerPage);
    const int page = std::min(app.gamesPage, std::max(0, pages - 1));
    if (games.empty()) {
        drawTextCentered(context, tr("No games yet"), layout::Rect{0, app.height / 3, app.width, 60}, 28.0,
                         theme::kNote, false);
    }
    const int first = page * kGamesPerPage;
    const int last = std::min(static_cast<int>(games.size()), first + kGamesPerPage);
    for (int index = first; index < last; ++index) {
        drawTextCentered(context, gameRowLabel(games[static_cast<size_t>(index)]), gamesRowRect(app, index - first),
                         24.0, theme::kDigit, false);
    }

    if (page > 0) {
        drawTextCentered(context, tr("Previous page"), gamesPrevRect(app), 26.0, theme::kDigit, false);
    }
    if (page + 1 < pages) {
        drawTextCentered(context, tr("Next page"), gamesNextRect(app), 26.0, theme::kDigit, false);
    }
    if (!app.statusText.empty()) {
        // A failed review (a broken statistics entry) reports its reason.
        drawTextCentered(context, app.statusText, layout::Rect{0, app.height - 150, app.width, 36}, 22.0,
                         theme::kNote, false);
    }
    drawTextCentered(context, tr("Touch to go back"),
                     layout::Rect{0, app.height - 48, app.width, 40}, 22.0, theme::kDisabled, false);
}

void drawGameReviewScreen(cairo_t* context, const App& app) {
    setGrey(context, theme::kPage);
    cairo_rectangle(context, 0, 0, app.width, app.height);
    cairo_fill(context);

    if (!app.hasReviewGame) {
        drawTextCentered(context, tr("Touch to go back"),
                         layout::Rect{0, app.height - 48, app.width, 40}, 22.0, theme::kDisabled, false);
        return;
    }

    const layout::Layout& layout = app.gameLayout;
    setGrey(context, theme::kBoard);
    cairo_rectangle(context, layout.grid.x, layout.grid.y, layout.grid.w, layout.grid.h);
    cairo_fill(context);
    drawGrid(context, layout);

    // The read-only board: the digits of the finished game, no interaction.
    const Game& game = app.reviewGame;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            const uint8_t value = game.get(row, col);
            if (value == 0) {
                continue;
            }
            const bool given = game.isGiven(row, col);
            const layout::Rect rect = layout::cellRect(layout, row, col);
            const std::string text = std::string(1, static_cast<char>('0' + value));
            drawTextCentered(context, text, rect, given ? layout.fontGiven : layout.fontUser,
                             given ? theme::kGiven : theme::kDigit, !given);
        }
    }

    const StatsEntry& entry = app.reviewEntry;
    const std::string line = std::string(difficultyLabel(entry.difficulty)) + "  ·  " + formatTime(entry.duration) +
                             "  ·  " + std::to_string(entry.mistakes) + " " + tr("mistakes");
    drawTextCentered(context, line, layout.banner, layout.fontLabel, theme::kNote, false);

    drawTextCentered(context, tr("Touch to go back"),
                     layout::Rect{0, app.height - 48, app.width, 40}, 22.0, theme::kDisabled, false);
}

void drawHelpScreen(cairo_t* context, const App& app) {
    setGrey(context, theme::kPage);
    cairo_rectangle(context, 0, 0, app.width, app.height);
    cairo_fill(context);

    drawTextCentered(context, tr("Help"), layout::Rect{0, app.gameLayout.margin, app.width, 60}, 40.0, theme::kDigit,
                     true);

    const std::vector<std::string> lines = {
        tr("Tap a digit, then tap a cell."),
        tr("Tap the same digit again to clear the cell."),
        tr("Notes switches values and marks."),
        tr("Check marks the wrong entries."),
        tr("Hint shows the next technique."),
        tr("Tap anywhere to go back."),
    };
    double y = app.gameLayout.margin * 4.0 + 60.0;
    for (const std::string& line : lines) {
        drawTextLeft(context, line, app.gameLayout.margin * 3, y, 26.0, theme::kDigit);
        y += 52.0;
    }
    drawTextCentered(context, tr("Touch to go back"),
                     layout::Rect{0, app.height - 60, app.width, 50}, 24.0, theme::kDisabled, false);
}

void drawLauncherScreen(cairo_t* context, const App& app) {
    setGrey(context, theme::kPage);
    cairo_rectangle(context, 0, 0, app.width, app.height);
    cairo_fill(context);

    drawTextCentered(context, tr("Sudoku+"), layout::Rect{0, app.gameLayout.margin, app.width, 60}, 44.0,
                     theme::kDigit, true);

    if (!app.statusText.empty()) {
        // The last message (a failed generation, a missing save) sits at the
        // bottom of the menu, where the hint banner is on the game screen.
        drawTextCentered(context, app.statusText,
                         layout::Rect{0, app.height - 60, app.width, 50}, 24.0, theme::kNote, false);
    }

    for (int index = 0; index < launcherItemCount(); ++index) {
        const layout::Rect rect = launcherItemRect(app, index);
        const char* id = launcherItemId(index);
        std::string label;
        if (std::string(id) == "continue") {
            label = tr("Continue");
        } else if (std::string(id) == "new") {
            label = tr("New game");
        } else if (std::string(id) == "difficulty") {
            label = tr("Difficulty");
        } else if (std::string(id) == "stats") {
            label = tr("Statistics");
        } else if (std::string(id) == "games") {
            label = tr("Played games");
        } else if (std::string(id) == "help") {
            label = tr("Help");
        } else if (std::string(id) == "language") {
            label = std::string(tr("Language")) + ": " + languageLabel(app.language);
        } else if (std::string(id) == "notesopt") {
            label = std::string(tr("Hints")) + ": " + (app.showHints ? tr("on") : tr("off"));
        } else {
            label = tr("Exit");
        }
        const bool selected = index == app.menuIndex;
        if (selected) {
            setGrey(context, theme::kHighlight);
            cairo_rectangle(context, rect.x, rect.y, rect.w, rect.h);
            cairo_fill(context);
        }
        drawTextCentered(context, label, rect, 32.0, theme::kDigit, selected);
    }
}

}  // namespace ksp
