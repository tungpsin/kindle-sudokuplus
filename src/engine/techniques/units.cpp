#include "engine/techniques/units.h"

#include "engine/masks.h"
#include "engine/techniques/flags.h"

namespace ksp {
namespace units {

const std::array<Cell, 9>& rowCells(int row) {
    static const std::array<std::array<Cell, 9>, 9> rows = [] {
        std::array<std::array<Cell, 9>, 9> result{};
        for (int index = 0; index < 9; ++index) {
            for (int position = 0; position < 9; ++position) {
                result[static_cast<size_t>(index)][static_cast<size_t>(position)] = Cell{index, position};
            }
        }
        return result;
    }();
    return rows[static_cast<size_t>(row)];
}

const std::array<Cell, 9>& colCells(int col) {
    static const std::array<std::array<Cell, 9>, 9> cols = [] {
        std::array<std::array<Cell, 9>, 9> result{};
        for (int index = 0; index < 9; ++index) {
            for (int position = 0; position < 9; ++position) {
                result[static_cast<size_t>(index)][static_cast<size_t>(position)] = Cell{position, index};
            }
        }
        return result;
    }();
    return cols[static_cast<size_t>(col)];
}

const std::array<Cell, 9>& boxCells(int boxIndex) {
    static const std::array<std::array<Cell, 9>, 9> boxes = [] {
        std::array<std::array<Cell, 9>, 9> result{};
        for (int index = 0; index < 9; ++index) {
            const int startRow = (index / 3) * 3;
            const int startCol = (index % 3) * 3;
            for (int position = 0; position < 9; ++position) {
                result[static_cast<size_t>(index)][static_cast<size_t>(position)] =
                    Cell{startRow + position / 3, startCol + position % 3};
            }
        }
        return result;
    }();
    return boxes[static_cast<size_t>(boxIndex)];
}

Unit rowUnit(int row) { return Unit{"row", row}; }
Unit colUnit(int col) { return Unit{"col", col}; }
Unit boxUnit(int boxIndex) { return Unit{"box", boxIndex}; }

void forEachUnit(const std::function<void(const Unit&, const std::array<Cell, 9>&)>& fn) {
    for (int index = 0; index < 9; ++index) {
        fn(rowUnit(index), rowCells(index));
    }
    for (int index = 0; index < 9; ++index) {
        fn(colUnit(index), colCells(index));
    }
    for (int index = 0; index < 9; ++index) {
        fn(boxUnit(index), boxCells(index));
    }
}

bool sees(int row1, int col1, int row2, int col2) {
    return row1 == row2 || col1 == col2 || Masks::boxIndex(row1, col1) == Masks::boxIndex(row2, col2);
}

void forEachCombination(int count, int size, const std::function<void(const std::vector<int>&)>& fn) {
    if (size <= 0 || count < size) {
        return;
    }
    std::vector<int> combo;
    std::function<void(int)> recurse = [&](int start) {
        if (static_cast<int>(combo.size()) == size) {
            fn(combo);
            return;
        }
        for (int index = start; index < count; ++index) {
            combo.push_back(index);
            recurse(index + 1);
            combo.pop_back();
        }
    };
    recurse(0);
}

std::vector<std::array<int, 3>> bivalueCells(const CandidateGrid& candidates, const Board& board) {
    std::vector<std::array<int, 3>> result;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (!board.isEmpty(row, col)) {
                continue;
            }
            const uint16_t mask = candidates.get(row, col);
            if (flags::count(mask) == 2) {
                result.push_back({row, col, static_cast<int>(mask)});
            }
        }
    }
    return result;
}

void eachPeer(int row, int col, const std::function<void(int, int)>& visitor) {
    for (int peerCol = 0; peerCol < 9; ++peerCol) {
        if (peerCol != col) {
            visitor(row, peerCol);
        }
    }
    for (int peerRow = 0; peerRow < 9; ++peerRow) {
        if (peerRow != row) {
            visitor(peerRow, col);
        }
    }
    const int boxRow = (row / 3) * 3;
    const int boxCol = (col / 3) * 3;
    for (int peerRow = boxRow; peerRow < boxRow + 3; ++peerRow) {
        for (int peerCol = boxCol; peerCol < boxCol + 3; ++peerCol) {
            if (peerRow != row && peerCol != col) {
                visitor(peerRow, peerCol);
            }
        }
    }
}

std::vector<Cell> peersOf(int row, int col) {
    std::vector<Cell> result;
    eachPeer(row, col, [&](int peerRow, int peerCol) { result.push_back(Cell{peerRow, peerCol}); });
    return result;
}

std::array<uint16_t, 9> buildPosMask(const CandidateGrid& candidates, const Board& board,
                                     const std::array<Cell, 9>& unitCells) {
    std::array<uint16_t, 9> posMask{};
    posMask.fill(0);
    for (size_t index = 0; index < unitCells.size(); ++index) {
        const Cell& cell = unitCells[index];
        if (!board.isEmpty(cell.row, cell.col)) {
            continue;
        }
        const uint16_t mask = candidates.get(cell.row, cell.col);
        for (int digit = 1; digit <= 9; ++digit) {
            if ((mask & (1u << (digit - 1))) != 0) {
                posMask[static_cast<size_t>(digit - 1)] =
                    static_cast<uint16_t>(posMask[static_cast<size_t>(digit - 1)] | (1u << index));
            }
        }
    }
    return posMask;
}

void updatePosMask(std::array<uint16_t, 9>* posMask, int cellIndex, uint16_t eliminationMask) {
    for (int digit = 1; digit <= 9; ++digit) {
        if ((eliminationMask & (1u << (digit - 1))) != 0) {
            posMask->at(static_cast<size_t>(digit - 1)) =
                static_cast<uint16_t>(posMask->at(static_cast<size_t>(digit - 1)) & ~(1u << cellIndex));
        }
    }
}

std::vector<UnitPositions> findUnitsWithCandidateCountRange(uint16_t candidateBit, int minCount, int maxCount,
                                                             const CandidateGrid& candidates, const Board& board,
                                                             const std::string& unitType) {
    std::vector<UnitPositions> result;
    const bool isRow = unitType == "row";
    for (int index = 0; index < 9; ++index) {
        const std::array<Cell, 9>& cells = isRow ? rowCells(index) : colCells(index);
        UnitPositions entry;
        entry.index = index;
        for (const Cell& cell : cells) {
            if (!board.isEmpty(cell.row, cell.col)) {
                continue;
            }
            if ((candidates.get(cell.row, cell.col) & candidateBit) == 0) {
                continue;
            }
            entry.positions.push_back(isRow ? cell.col : cell.row);
        }
        if (static_cast<int>(entry.positions.size()) >= minCount &&
            static_cast<int>(entry.positions.size()) <= maxCount) {
            result.push_back(entry);
        }
    }
    return result;
}

}  // namespace units
}  // namespace ksp
