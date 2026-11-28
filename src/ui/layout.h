// The layout of the game screen.
//
// A port of sudokuplus.koplugin/sudokuplus/ui/layout.lua.
//
// The geometry is computed from the size of the window, so the screen fits
// every Kindle resolution: the grid is width constrained and centred, the
// number row and the tool row sit above the hint banner at the bottom.

#pragma once

#include <string>
#include <vector>

namespace ksp {
namespace layout {

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    bool contains(int pointX, int pointY) const {
        return pointX >= x && pointX < x + w && pointY >= y && pointY < y + h;
    }
};

// The density independent sizes of the plugin. The bars and the banner of
// the app grow with the cell instead of these (see compute), so they stay
// readable on the high resolution Kindles.
constexpr int kMarginDp = 8;
constexpr int kBarGapDp = 4;
constexpr int kThickBorderDp = 3;
constexpr int kThinBorderDp = 1;
constexpr int kFontGivenDp = 38;
constexpr int kFontUserDp = 34;
constexpr int kFontNotesDp = 18;
constexpr int kFontDigitDp = 26;
constexpr int kFontLabelDp = 20;

// The tools of the tool row, in the order of the plugin.
extern const char* const kToolIds[];
constexpr int kToolCount = 7;
constexpr int kNumberCount = 9;

struct Layout {
    int width = 0;
    int height = 0;
    int margin = 0;
    int barHeight = 0;
    int gap = 0;
    int thin = 0;
    int thick = 0;
    Rect grid;
    int cell = 0;
    double scale = 1.0;  // kept for the stroke widths of the overlays
    Rect numberRow;
    std::vector<Rect> numberButtons;
    Rect toolRow;
    std::vector<Rect> toolButtons;
    Rect banner;

    // The font sizes in points: the board fonts derive from the cell, the
    // bar fonts from the bar height (see compute).
    double fontGiven = kFontGivenDp;
    double fontUser = kFontUserDp;
    double fontNotes = kFontNotesDp;
    double fontDigit = kFontDigitDp;
    double fontLabel = kFontLabelDp;
};

// The scale of the density independent sizes for a window.
int scaleFor(int width, int height);

// Computes the layout of a window.
Layout compute(int width, int height, int scale);

// The offset of a column (or a row) inside the grid.
int cellOffset(int index, int cell, int thin, int thick);

// The rectangle of a cell.
Rect cellRect(const Layout& layout, int row, int col);

// The row and the column of a point, or false when the point is outside the
// grid.
bool cellAt(const Layout& layout, int x, int y, int* row, int* col);

// The bounding box of a set of cells (the keys are row * 9 + column).
bool cellsRegion(const Layout& layout, const std::vector<int>& keys, Rect* out);

enum class HitKind { None, Cell, Number, Tool };

struct Hit {
    HitKind kind = HitKind::None;
    int row = 0;
    int col = 0;
    int index = 0;   // the digit of the number row, the tool index
    std::string id;  // the tool id
};

// What a touch hits.
Hit hitTest(const Layout& layout, int x, int y);

}  // namespace layout
}  // namespace ksp
