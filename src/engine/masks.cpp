#include "engine/masks.h"

namespace ksp {

void Masks::addNumber(int row, int col, int digit) {
    const uint16_t bit = bitFor(digit);
    rowMask[static_cast<size_t>(row)] |= bit;
    colMask[static_cast<size_t>(col)] |= bit;
    boxMask[static_cast<size_t>(boxIndex(row, col))] |= bit;
}

void Masks::removeNumber(int row, int col, int digit) {
    const uint16_t keep = static_cast<uint16_t>(~bitFor(digit)) & kFullMask;
    rowMask[static_cast<size_t>(row)] &= keep;
    colMask[static_cast<size_t>(col)] &= keep;
    boxMask[static_cast<size_t>(boxIndex(row, col))] &= keep;
}

bool Masks::isSafe(int row, int col, int digit) const {
    const uint16_t bit = bitFor(digit);
    return (rowMask[static_cast<size_t>(row)] & bit) == 0 && (colMask[static_cast<size_t>(col)] & bit) == 0 &&
           (boxMask[static_cast<size_t>(boxIndex(row, col))] & bit) == 0;
}

uint16_t Masks::computeCandidates(int row, int col) const {
    const uint16_t used = static_cast<uint16_t>(rowMask[static_cast<size_t>(row)] |
                                                colMask[static_cast<size_t>(col)] |
                                                boxMask[static_cast<size_t>(boxIndex(row, col))]);
    return static_cast<uint16_t>(static_cast<uint16_t>(~used) & kFullMask);
}

}  // namespace ksp
