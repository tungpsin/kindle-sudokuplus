#include "engine/candidates.h"

namespace ksp {
namespace {

int popcountMask(uint16_t mask) {
    int count = 0;
    for (int bit = 0; bit < 9; ++bit) {
        if (mask & (1u << bit)) {
            ++count;
        }
    }
    return count;
}

}  // namespace

bool candidatesSet(CandidateGrid* grid, int row, int col, uint16_t mask, CandidateTrail* trail) {
    const uint16_t previous = grid->get(row, col);
    if (previous == mask) {
        return false;
    }
    if (trail) {
        trail->entries.push_back(CandidateTrail::Entry{static_cast<uint8_t>(row), static_cast<uint8_t>(col), previous});
    }
    grid->assign(row, col, mask);
    return true;
}

std::vector<int> candidatesFromMask(uint16_t mask) {
    std::vector<int> result;
    for (int digit = 1; digit <= 9; ++digit) {
        if (mask & (1u << (digit - 1))) {
            result.push_back(digit);
        }
    }
    return result;
}

int candidatesCount(uint16_t mask) { return popcountMask(mask); }

void candidatesUpdateAffected(CandidateGrid* grid, int row, int col, int placedDigit, const Masks& masks,
                              const Board& board, CandidateTrail* trail) {
    if (placedDigit > 0) {
        candidatesSet(grid, row, col, 0, trail);
        const uint16_t valueBit = Masks::bitFor(placedDigit);

        for (int c = 0; c < 9; ++c) {
            if (c != col && board.isEmpty(row, c)) {
                const uint16_t old = grid->get(row, c);
                if (old & valueBit) {
                    candidatesSet(grid, row, c, static_cast<uint16_t>(old & ~valueBit), trail);
                }
            }
        }

        for (int r = 0; r < 9; ++r) {
            if (r != row && board.isEmpty(r, col)) {
                const uint16_t old = grid->get(r, col);
                if (old & valueBit) {
                    candidatesSet(grid, r, col, static_cast<uint16_t>(old & ~valueBit), trail);
                }
            }
        }

        const int boxIndex = Masks::boxIndex(row, col);
        const int startRow = Masks::boxStartRow(boxIndex);
        const int startCol = Masks::boxStartCol(boxIndex);
        for (int rOffset = 0; rOffset < 3; ++rOffset) {
            for (int cOffset = 0; cOffset < 3; ++cOffset) {
                const int curRow = startRow + rOffset;
                const int curCol = startCol + cOffset;
                if (curRow == row && curCol == col) {
                    continue;
                }
                if (!board.isEmpty(curRow, curCol)) {
                    continue;
                }
                const uint16_t old = grid->get(curRow, curCol);
                if (old & valueBit) {
                    candidatesSet(grid, curRow, curCol, static_cast<uint16_t>(old & ~valueBit), trail);
                }
            }
        }
        return;
    }

    if (board.isEmpty(row, col)) {
        candidatesSet(grid, row, col, masks.computeCandidates(row, col), trail);
    } else {
        candidatesSet(grid, row, col, 0, trail);
    }

    for (int c = 0; c < 9; ++c) {
        if (c != col && board.isEmpty(row, c)) {
            candidatesSet(grid, row, c, masks.computeCandidates(row, c), trail);
        }
    }
    for (int r = 0; r < 9; ++r) {
        if (r != row && board.isEmpty(r, col)) {
            candidatesSet(grid, r, col, masks.computeCandidates(r, col), trail);
        }
    }

    const int boxIndex = Masks::boxIndex(row, col);
    const int startRow = Masks::boxStartRow(boxIndex);
    const int startCol = Masks::boxStartCol(boxIndex);
    for (int rOffset = 0; rOffset < 3; ++rOffset) {
        for (int cOffset = 0; cOffset < 3; ++cOffset) {
            const int curRow = startRow + rOffset;
            const int curCol = startCol + cOffset;
            if (curRow == row && curCol == col) {
                continue;
            }
            if (!board.isEmpty(curRow, curCol)) {
                continue;
            }
            candidatesSet(grid, curRow, curCol, masks.computeCandidates(curRow, curCol), trail);
        }
    }
}

}  // namespace ksp
