#include "engine/techniques/propagator.h"

#include <algorithm>

#include "engine/techniques/flags.h"
#include "engine/techniques/registry.h"
#include "engine/techniques/units.h"

namespace ksp {

Propagator::Propagator(Board* board, Masks* masks, CandidateGrid* candidates, CandidateTrail* trail,
                       uint32_t techniques, Options options)
    : board_(board), masks_(masks), candidates_(candidates), trail_(trail), techniques_(techniques),
      options_(options), metrics_(options.metrics != nullptr ? options.metrics : &ownMetrics_) {}

int Propagator::countAffectedCells(int row, int col) const {
    int count = 0;
    for (int peerCol = 0; peerCol < 9; ++peerCol) {
        if (peerCol != col && board_->isEmpty(row, peerCol)) {
            ++count;
        }
    }
    for (int peerRow = 0; peerRow < 9; ++peerRow) {
        if (peerRow != row && board_->isEmpty(peerRow, col)) {
            ++count;
        }
    }
    const int boxRow = (row / 3) * 3;
    const int boxCol = (col / 3) * 3;
    for (int peerRow = boxRow; peerRow < boxRow + 3; ++peerRow) {
        for (int peerCol = boxCol; peerCol < boxCol + 3; ++peerCol) {
            if (peerRow != row && peerCol != col && board_->isEmpty(peerRow, peerCol)) {
                ++count;
            }
        }
    }
    return count;
}

int Propagator::countCandidatesEliminated(int row, int col, int value) const {
    int count = 0;
    const uint16_t valueBit = static_cast<uint16_t>(1u << (value - 1));
    for (int peerCol = 0; peerCol < 9; ++peerCol) {
        if (peerCol != col && (candidates_->get(row, peerCol) & valueBit) != 0) {
            ++count;
        }
    }
    for (int peerRow = 0; peerRow < 9; ++peerRow) {
        if (peerRow != row && (candidates_->get(peerRow, col) & valueBit) != 0) {
            ++count;
        }
    }
    const int boxRow = (row / 3) * 3;
    const int boxCol = (col / 3) * 3;
    for (int peerRow = boxRow; peerRow < boxRow + 3; ++peerRow) {
        for (int peerCol = boxCol; peerCol < boxCol + 3; ++peerCol) {
            if (peerRow != row && peerCol != col && (candidates_->get(peerRow, peerCol) & valueBit) != 0) {
                ++count;
            }
        }
    }
    return count;
}

bool Propagator::placeAndUpdate(int row, int col, int value, uint32_t techniqueFlags, SolvePath* path,
                                 PatternPtr pattern) {
    if (!board_->isEmpty(row, col)) {
        return false;
    }
    if (value < 1 || value > 9) {
        return false;
    }
    if (!masks_->isSafe(row, col, value)) {
        return false;
    }
    const uint16_t valueBit = static_cast<uint16_t>(1u << (value - 1));
    if ((candidates_->get(row, col) & valueBit) == 0) {
        return false;
    }

    const size_t marker = trail_->mark();
    board_->set(row, col, static_cast<uint8_t>(value));
    masks_->addNumber(row, col, value);

    const int affected = countAffectedCells(row, col);
    const int eliminated = countCandidatesEliminated(row, col, value);

    candidatesUpdateAffected(candidates_, row, col, value, *masks_, *board_, trail_);

    SolveStep step = SolvePath::placementStep(row, col, value, techniqueFlags, pattern);
    step.candidatesEliminated = eliminated;
    step.relatedCellCount = affected;
    step.difficultyPoint = flags::difficultyPoint(techniqueFlags);
    path->push(step);
    stepMarkers_.emplace_back(path->size() - 1, marker);
    return true;
}

bool Propagator::eliminateCandidate(int row, int col, uint16_t candidateBit, uint32_t techniqueFlags,
                                    SolvePath* path, PatternPtr pattern) {
    if (candidateBit == 0 || flags::count(candidateBit) != 1) {
        return false;
    }
    if (!board_->isEmpty(row, col)) {
        return false;
    }

    const size_t marker = trail_->mark();
    const uint16_t initial = candidates_->get(row, col);
    const uint16_t refined = static_cast<uint16_t>(initial & static_cast<uint16_t>(~candidateBit));
    candidatesSet(candidates_, row, col, refined, trail_);

    if (initial != refined) {
        const int value = flags::lowestBit(candidateBit) + 1;
        SolveStep step = SolvePath::eliminationStep(row, col, value, techniqueFlags, pattern);
        step.candidatesEliminated = 1;
        step.relatedCellCount = 1;
        step.difficultyPoint = flags::difficultyPoint(techniqueFlags);
        path->push(step);
        stepMarkers_.emplace_back(path->size() - 1, marker);
    }

    return initial != refined;
}

bool Propagator::eliminateMultipleCandidates(int row, int col, uint16_t eliminationMask, uint32_t techniqueFlags,
                                             SolvePath* path, PatternPtr pattern) {
    const size_t marker = trail_->mark();
    const uint16_t initial = candidates_->get(row, col);
    const uint16_t refined = static_cast<uint16_t>(initial & static_cast<uint16_t>(~eliminationMask));
    candidatesSet(candidates_, row, col, refined, trail_);

    const uint16_t eliminatedMask = static_cast<uint16_t>(initial & eliminationMask);
    for (int value = 1; value <= 9; ++value) {
        const uint16_t valueBit = static_cast<uint16_t>(1u << (value - 1));
        if ((eliminatedMask & valueBit) != 0) {
            SolveStep step = SolvePath::eliminationStep(row, col, value, techniqueFlags, pattern);
            step.candidatesEliminated = 1;
            step.relatedCellCount = 1;
            step.difficultyPoint = flags::difficultyPoint(techniqueFlags);
            path->push(step);
            stepMarkers_.emplace_back(path->size() - 1, marker);
        }
    }

    return initial != refined;
}

void Propagator::rollback(SolvePath* path, size_t initialPathLength) {
    size_t marker = 0;
    bool found = false;
    for (const auto& entry : stepMarkers_) {
        if (entry.first >= initialPathLength) {
            marker = entry.second;
            found = true;
            break;
        }
    }
    if (!found) {
        // Nothing new beyond the checkpoint: no steps and no candidate
        // changes to undo.
        return;
    }

    while (path->size() > initialPathLength) {
        path->resize(path->size() - 1);
    }
    stepMarkers_.erase(std::remove_if(stepMarkers_.begin(), stepMarkers_.end(),
                                      [initialPathLength](const std::pair<size_t, size_t>& entry) {
                                          return entry.first >= initialPathLength;
                                      }),
                       stepMarkers_.end());
    trail_->rollbackTo(candidates_, marker);
}

bool Propagator::propagateConstraints(SolvePath* path, size_t initialPathLength, bool stopAfterChange) {
    while (true) {
        bool changed = false;
        for (const Technique& technique : techniqueOrder()) {
            if ((techniques_ & technique.flags) == 0) {
                continue;
            }
            std::string status;
            const bool applied = technique.apply(this, path, &status);
            if (!status.empty()) {
                searchStatus_ = status;
            }
            if (applied) {
                changed = true;
                break;
            }
        }

        if (hasDeadEnd()) {
            rollback(path, initialPathLength);
            return false;
        }

        if (changed && stopAfterChange) {
            return true;
        }

        if (!changed) {
            break;
        }
    }
    return true;
}

bool Propagator::unitHasDeadEnd(const units::Cell* cells, size_t count, uint16_t used) const {
    for (int value = 1; value <= 9; ++value) {
        const uint16_t valueBit = static_cast<uint16_t>(1u << (value - 1));
        if ((used & valueBit) != 0) {
            continue;
        }
        bool hasPosition = false;
        for (size_t index = 0; index < count; ++index) {
            const units::Cell& cell = cells[index];
            if (board_->isEmpty(cell.row, cell.col) && (candidates_->get(cell.row, cell.col) & valueBit) != 0) {
                hasPosition = true;
                break;
            }
        }
        if (!hasPosition) {
            return true;
        }
    }
    return false;
}

bool Propagator::hasDeadEnd() const {
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (board_->isEmpty(row, col) && candidates_->get(row, col) == 0) {
                return true;
            }
        }
    }

    for (int index = 0; index < 9; ++index) {
        const std::array<units::Cell, 9>& row = units::rowCells(index);
        const std::array<units::Cell, 9>& col = units::colCells(index);
        const std::array<units::Cell, 9>& box = units::boxCells(index);
        if (unitHasDeadEnd(row.data(), row.size(), masks_->rowMask[static_cast<size_t>(index)]) ||
            unitHasDeadEnd(col.data(), col.size(), masks_->colMask[static_cast<size_t>(index)]) ||
            unitHasDeadEnd(box.data(), box.size(), masks_->boxMask[static_cast<size_t>(index)])) {
            return true;
        }
    }

    return false;
}

}  // namespace ksp
