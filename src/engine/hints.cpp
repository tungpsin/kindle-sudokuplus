#include "engine/hints.h"

#include <algorithm>

#include "engine/solve_path.h"
#include "engine/solver.h"
#include "engine/techniques/flags.h"

namespace ksp {
namespace hints {
namespace {

// The cells of a cell list.
std::vector<std::pair<int, int>> toCellList(const std::vector<Pattern::Cell>& cells) {
    std::vector<std::pair<int, int>> result;
    result.reserve(cells.size());
    for (const Pattern::Cell& cell : cells) {
        result.emplace_back(cell.row, cell.col);
    }
    return result;
}

// The cells of a pattern, without duplicates.
std::vector<std::pair<int, int>> copyCells(const std::vector<Pattern::Cell>& cells) {
    std::vector<std::pair<int, int>> result;
    for (const Pattern::Cell& cell : cells) {
        const std::pair<int, int> key(cell.row, cell.col);
        if (std::find(result.begin(), result.end(), key) == result.end()) {
            result.push_back(key);
        }
    }
    return result;
}

// The cells of a pattern, or the cells of the chain nodes.
std::vector<std::pair<int, int>> patternCells(const Pattern& pattern) {
    if (!pattern.cells.empty()) {
        return copyCells(pattern.cells);
    }
    std::vector<std::pair<int, int>> result;
    for (const Pattern::ChainNode& node : pattern.nodes) {
        const std::pair<int, int> key(node.row, node.col);
        if (std::find(result.begin(), result.end(), key) == result.end()) {
            result.push_back(key);
        }
    }
    return result;
}

// The identifier of a hint: the technique, the step and the pattern kind.
std::string hintId(const SolveStep& step, const flags::Technique& technique, const std::string& patternKind) {
    return technique.id + std::string(":") + (step.type == SolveStep::Type::Place ? "place" : "elim") +
           std::string(":") + std::to_string(step.row) + std::string(":") + std::to_string(step.col) +
           std::string(":") + std::to_string(step.value) + std::string(":") + patternKind;
}

// Two cell lists hold the same cells, whatever their order.
bool sameCellSet(const std::vector<std::pair<int, int>>& a, const std::vector<std::pair<int, int>>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (const auto& cell : a) {
        if (std::find(b.begin(), b.end(), cell) == b.end()) {
            return false;
        }
    }
    return true;
}

// Two digit lists hold the same digits, whatever their order.
bool sameNumberSet(const std::vector<int>& a, const std::vector<int>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    std::vector<int> sortedA = a;
    std::vector<int> sortedB = b;
    std::sort(sortedA.begin(), sortedA.end());
    std::sort(sortedB.begin(), sortedB.end());
    return sortedA == sortedB;
}

// The canonical comparison of two pattern tables: the cells and the digits
// are compared as sets, everything else element by element.
bool canonicalEqual(const Pattern& a, const Pattern& b) {
    if (a.kind != b.kind) {
        return false;
    }
    if (!sameCellSet(patternCells(a), patternCells(b))) {
        return false;
    }
    if (!sameNumberSet(a.values, b.values)) {
        return false;
    }
    if (a.hasUnit != b.hasUnit || (a.hasUnit && (a.unit.type != b.unit.type || a.unit.index != b.unit.index))) {
        return false;
    }
    if (a.hasTarget != b.hasTarget ||
        (a.hasTarget && (a.target.type != b.target.type || a.target.index != b.target.index))) {
        return false;
    }
    if (a.baseUnits.size() != b.baseUnits.size() || a.coverUnits.size() != b.coverUnits.size()) {
        return false;
    }
    for (size_t index = 0; index < a.baseUnits.size(); ++index) {
        if (a.baseUnits[index].type != b.baseUnits[index].type ||
            a.baseUnits[index].index != b.baseUnits[index].index) {
            return false;
        }
    }
    for (size_t index = 0; index < a.coverUnits.size(); ++index) {
        if (a.coverUnits[index].type != b.coverUnits[index].type ||
            a.coverUnits[index].index != b.coverUnits[index].index) {
            return false;
        }
    }
    if (!sameCellSet(toCellList(a.baseCells), toCellList(b.baseCells))) {
        return false;
    }
    if (!sameCellSet(toCellList(a.roofCells), toCellList(b.roofCells))) {
        return false;
    }
    if (a.hasPivot != b.hasPivot || (a.hasPivot && (a.pivot.row != b.pivot.row || a.pivot.col != b.pivot.col))) {
        return false;
    }
    if (!sameCellSet(toCellList(a.pincers), toCellList(b.pincers))) {
        return false;
    }
    if (a.bridgeValue != b.bridgeValue) {
        return false;
    }
    if (a.nodes.size() != b.nodes.size()) {
        return false;
    }
    for (size_t index = 0; index < a.nodes.size(); ++index) {
        if (a.nodes[index].row != b.nodes[index].row || a.nodes[index].col != b.nodes[index].col ||
            a.nodes[index].value != b.nodes[index].value) {
            return false;
        }
    }
    return true;
}

// Two steps belong to the same deduction when they use the same technique,
// the same kind of step and the same pattern.
bool samePatternInstance(const SolveStep& first, const SolveStep& other) {
    if (other.flags != first.flags || other.type != first.type) {
        return false;
    }
    static const Pattern emptyPattern;
    const Pattern& a = first.pattern ? *first.pattern : emptyPattern;
    const Pattern& b = other.pattern ? *other.pattern : emptyPattern;
    return canonicalEqual(a, b);
}

// The technique of a step.
const flags::Technique* techniqueForFlag(uint32_t flag) {
    for (const flags::Technique& technique : flags::techniques()) {
        if (technique.flag == flag) {
            return &technique;
        }
    }
    return nullptr;
}

// Checks the notes of the player and collects the problems.
bool collectNoteErrors(const HintState& state, const Masks& masks, std::vector<NoteError>* errors,
                       std::string* error) {
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            const uint16_t mask = state.notes.get(row, col);
            if (mask > Masks::kFullMask) {
                if (error) {
                    *error = "note masks must be integers in the range 0..511";
                }
                return false;
            }
            if (!state.board.isEmpty(row, col)) {
                if (mask != 0) {
                    NoteError noteError;
                    noteError.reason = "given_cell_has_notes";
                    noteError.row = row;
                    noteError.col = col;
                    errors->push_back(noteError);
                }
                continue;
            }
            const uint16_t legal = masks.computeCandidates(row, col);
            const uint16_t illegal = static_cast<uint16_t>(mask & static_cast<uint16_t>(~legal));
            if (illegal != 0) {
                NoteError noteError;
                noteError.reason = "illegal_candidate";
                noteError.row = row;
                noteError.col = col;
                noteError.values = candidatesFromMask(illegal);
                errors->push_back(noteError);
            }
            // An empty mask is legitimate state, not an error: the game layer
            // substitutes board legal candidates for untouched cells, and a
            // user cleared cell is ground truth.
            if (state.hasSolution) {
                const int value = state.solution.get(row, col);
                if ((mask & (1u << (value - 1))) == 0) {
                    NoteError noteError;
                    noteError.reason = "solution_candidate_removed";
                    noteError.row = row;
                    noteError.col = col;
                    noteError.value = value;
                    errors->push_back(noteError);
                }
            }
        }
    }
    return true;
}

}  // namespace

bool next(const HintState& state, const HintOptions& options, HintResult* out, std::string* error) {
    Masks masks;
    if (!Solver::validate(state.board, &masks, error)) {
        return false;
    }
    if (state.hasSolution) {
        Masks solutionMasks;
        if (!Solver::validate(state.solution, &solutionMasks, error)) {
            if (error) {
                *error = "invalid solution: " + *error;
            }
            return false;
        }
        if (state.solution.countClues() != 81) {
            if (error) {
                *error = "solution must contain 81 values";
            }
            return false;
        }
        if (!state.board.preservesGivens(state.solution)) {
            if (error) {
                *error = "solution does not preserve the puzzle givens";
            }
            return false;
        }
    }

    std::vector<NoteError> noteErrors;
    if (!collectNoteErrors(state, masks, &noteErrors, error)) {
        return false;
    }
    if (!noteErrors.empty()) {
        out->status = HintResult::Status::NoteError;
        out->revision = state.revision;
        out->errors = noteErrors;
        return true;
    }

    Solver::Options solverOptions;
    solverOptions.techniques = options.techniques;
    solverOptions.aicMaxDepth = options.aicMaxDepth;
    solverOptions.aicMaxExpansions = options.aicMaxExpansions;
    Solver solver;
    if (!Solver::createCandidateState(state.board, state.notes, solverOptions, &solver, error)) {
        return false;
    }

    SolvePath path;
    std::string status;
    const bool propagated = solver.propagateNext(&path, &status);
    if (!propagated || path.size() == 0) {
        out->status = HintResult::Status::None;
        out->revision = state.revision;
        if (solver.isSolved()) {
            out->reason = "solved";
        } else if (status == "search_capped") {
            out->reason = "search_capped";
        } else if (!propagated) {
            out->reason = "contradiction";
        } else {
            out->reason = "no_applicable_technique";
        }
        return true;
    }

    const SolveStep& firstStep = path.steps().front();
    const flags::Technique* technique = techniqueForFlag(firstStep.flags);
    if (technique == nullptr) {
        if (error) {
            *error = "unknown technique flag: " + std::to_string(firstStep.flags);
        }
        return false;
    }

    const std::string patternKind = firstStep.pattern ? firstStep.pattern->kind : technique->id;

    HintAction action;
    action.type = firstStep.type == SolveStep::Type::Place ? "place" : "elim";
    action.row = firstStep.row;
    action.col = firstStep.col;
    action.value = firstStep.value;
    action.revision = state.revision;

    std::vector<HintAction> actions;
    for (const SolveStep& step : path.steps()) {
        if (!samePatternInstance(firstStep, step)) {
            continue;
        }
        HintAction stepAction;
        stepAction.type = step.type == SolveStep::Type::Place ? "place" : "elim";
        stepAction.row = step.row;
        stepAction.col = step.col;
        stepAction.value = step.value;
        stepAction.revision = state.revision;
        actions.push_back(stepAction);
    }

    out->status = HintResult::Status::Available;
    out->revision = state.revision;
    out->hintId = hintId(firstStep, *technique, patternKind);
    out->technique.id = technique->id;
    out->technique.name = technique->name;
    out->technique.flag = technique->flag;
    out->technique.difficulty = flags::difficulty(technique->flag);
    out->missedStrategyId = technique->id;
    out->missedStrategyFlag = technique->flag;
    out->pattern.kind = patternKind;
    out->pattern.cells = firstStep.pattern ? patternCells(*firstStep.pattern) : std::vector<std::pair<int, int>>{};
    out->action = action;
    out->actions = actions;
    return true;
}

}  // namespace hints
}  // namespace ksp
