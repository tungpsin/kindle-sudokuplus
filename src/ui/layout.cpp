#include "ui/layout.h"

#include <algorithm>
#include <cmath>

namespace ksp {
namespace layout {

const char* const kToolIds[] = {"undo", "redo", "notes", "erase", "check", "hint", "menu"};

int scaleFor(int width, int height) {
    const int smaller = std::min(width, height);
    const int scale = static_cast<int>(std::lround(static_cast<double>(smaller) / 1072.0));
    return std::max(1, scale);
}

Layout compute(int width, int height, int scale) {
    Layout layout;
    layout.width = width;
    layout.height = height;
    layout.scale = scale;
    if (scale < 1) {
        scale = 1;
    }

    layout.margin = kMarginDp * scale;
    layout.gap = kBarGapDp * scale;
    layout.thin = std::max(1, kThinBorderDp * scale);
    layout.thick = std::max(1, kThickBorderDp * scale);

    // The bars and the banner are derived from the cell the grid can reach
    // on the window width. The integer scale of the plugin is 1 for every
    // Kindle screen up to 1607 px, which left the bars unreadably small on
    // the real devices; the cell already tracks the resolution.
    const int widthCell =
        std::max(0, (width - 2 * layout.margin - 6 * layout.thin - 4 * layout.thick) / 9);
    layout.barHeight =
        static_cast<int>(std::clamp(std::lround(widthCell * 0.62), 60L, 180L));
    const int bannerHeight =
        static_cast<int>(std::clamp(std::lround(widthCell * 0.50), 48L, 150L));

    // The hint banner is always reserved (it shows the technique of a
    // progressive hint); the grid yields only when the vertical space is too
    // tight.
    const int numberY = height - layout.margin - layout.barHeight;
    const int toolY = numberY - layout.gap - layout.barHeight;
    const int bannerY = toolY - layout.gap - bannerHeight;

    const int gridMaxWidth = width - 2 * layout.margin;
    const int gridMaxHeight = bannerY - layout.gap - layout.margin;
    const int side = std::max(0, std::min(gridMaxWidth, gridMaxHeight));
    layout.cell = std::max(0, (side - 6 * layout.thin - 4 * layout.thick) / 9);
    const int gridWidth = 9 * layout.cell + 6 * layout.thin + 4 * layout.thick;

    layout.grid.x = layout.margin + (width - 2 * layout.margin - gridWidth) / 2;
    // The grid centres itself in the space between the margins and the
    // banner, so a tall window does not pile the slack under the board.
    layout.grid.y = layout.margin + std::max(0, (gridMaxHeight - gridWidth) / 2);
    layout.grid.w = gridWidth;
    layout.grid.h = gridWidth;

    auto barRow = [&](Rect* row, std::vector<Rect>* buttons, int y, int count) {
        const int buttonWidth = (width - 2 * layout.margin) / count;
        const int leftover = (width - 2 * layout.margin) - buttonWidth * count;
        row->x = layout.margin + leftover / 2;
        row->y = y;
        row->w = buttonWidth * count;
        row->h = layout.barHeight;
        buttons->clear();
        for (int index = 0; index < count; ++index) {
            Rect button;
            button.x = row->x + index * buttonWidth;
            button.y = y;
            button.w = buttonWidth;
            button.h = layout.barHeight;
            buttons->push_back(button);
        }
    };

    barRow(&layout.numberRow, &layout.numberButtons, numberY, kNumberCount);
    barRow(&layout.toolRow, &layout.toolButtons, toolY, kToolCount);

    layout.banner.x = layout.margin;
    layout.banner.y = bannerY;
    layout.banner.w = width - 2 * layout.margin;
    layout.banner.h = bannerHeight;

    // The board fonts follow the cell, the bar fonts follow the bar height:
    // the proportions stay readable on every screen.
    layout.fontGiven = layout.cell * 0.40;
    layout.fontUser = layout.cell * 0.36;
    layout.fontNotes = layout.cell * 0.22;
    layout.fontDigit = layout.barHeight * 0.55;
    layout.fontLabel = layout.barHeight * 0.50;

    return layout;
}

int cellOffset(int index, int cell, int thin, int thick) {
    const int box = index / 3;
    return (box + 1) * thick + (index - box) * thin + index * cell;
}

Rect cellRect(const Layout& layout, int row, int col) {
    Rect rect;
    rect.x = layout.grid.x + cellOffset(col, layout.cell, layout.thin, layout.thick);
    rect.y = layout.grid.y + cellOffset(row, layout.cell, layout.thin, layout.thick);
    rect.w = layout.cell;
    rect.h = layout.cell;
    return rect;
}

bool cellAt(const Layout& layout, int x, int y, int* row, int* col) {
    if (!layout.grid.contains(x, y)) {
        return false;
    }
    const int innerX = x - layout.grid.x;
    const int innerY = y - layout.grid.y;
    auto indexAt = [&](int offset) {
        for (int index = 0; index < 9; ++index) {
            const int start = cellOffset(index, layout.cell, layout.thin, layout.thick);
            if (offset >= start && offset < start + layout.cell) {
                return index;
            }
        }
        return -1;
    };
    const int foundRow = indexAt(innerY);
    const int foundCol = indexAt(innerX);
    if (foundRow < 0 || foundCol < 0) {
        return false;
    }
    *row = foundRow;
    *col = foundCol;
    return true;
}

bool cellsRegion(const Layout& layout, const std::vector<int>& keys, Rect* out) {
    int minX = 0;
    int minY = 0;
    int maxX = 0;
    int maxY = 0;
    bool found = false;
    for (const int key : keys) {
        const int row = key / 9;
        const int col = key % 9;
        if (row < 0 || row > 8 || col < 0 || col > 8) {
            continue;
        }
        const Rect rect = cellRect(layout, row, col);
        if (!found) {
            minX = rect.x;
            minY = rect.y;
            maxX = rect.x + rect.w;
            maxY = rect.y + rect.h;
            found = true;
        } else {
            minX = std::min(minX, rect.x);
            minY = std::min(minY, rect.y);
            maxX = std::max(maxX, rect.x + rect.w);
            maxY = std::max(maxY, rect.y + rect.h);
        }
    }
    if (!found) {
        return false;
    }
    out->x = minX;
    out->y = minY;
    out->w = maxX - minX;
    out->h = maxY - minY;
    return true;
}

Hit hitTest(const Layout& layout, int x, int y) {
    Hit hit;
    int row = 0;
    int col = 0;
    if (cellAt(layout, x, y, &row, &col)) {
        hit.kind = HitKind::Cell;
        hit.row = row;
        hit.col = col;
        return hit;
    }
    for (size_t index = 0; index < layout.numberButtons.size(); ++index) {
        if (layout.numberButtons[index].contains(x, y)) {
            hit.kind = HitKind::Number;
            hit.index = static_cast<int>(index) + 1;
            return hit;
        }
    }
    for (size_t index = 0; index < layout.toolButtons.size(); ++index) {
        if (layout.toolButtons[index].contains(x, y)) {
            hit.kind = HitKind::Tool;
            hit.index = static_cast<int>(index);
            hit.id = kToolIds[index];
            return hit;
        }
    }
    return hit;
}

}  // namespace layout
}  // namespace ksp
