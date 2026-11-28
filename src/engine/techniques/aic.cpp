// Alternating Inference Chain.
//
// A port of the plugin's aic.lua.
//
// A chain of alternating strong and weak links between candidate nodes. If
// the first candidate is false, the chain forces the last candidate true, so
// any candidate seeing both ends must be false. Chains that start and end on
// the same value eliminate that value from the mutual peers of the ends;
// chains closing on the same cell (a discontinuous nice loop) eliminate the
// other candidates of that cell.
//
// The chain nodes are encoded as single integers ((row * 9 + col) * 9 +
// (value - 1)), so the search allocates no per node tables.

#include <algorithm>
#include <deque>

#include "engine/candidates.h"
#include "engine/masks.h"
#include "engine/techniques/flags.h"
#include "engine/techniques/propagator.h"
#include "engine/techniques/registry.h"
#include "engine/techniques/units.h"

namespace ksp {
namespace {

// The maximum number of nodes explored in one chain.
constexpr int kMaxDepth = 14;
// The bound of the worst case search cost of a single pass.
constexpr int kMaxExpansions = 10000;
const char* const kStatusSearchCapped = "search_capped";

int encode(int row, int col, int value) { return (row * 9 + col) * 9 + (value - 1); }

void decode(int node, int* row, int* col, int* value) {
    *value = node % 9 + 1;
    const int rest = node / 9;
    *col = rest % 9;
    *row = rest / 9;
}

// The link counts of the board: how many cells hold a digit in a cell, a row,
// a column or a box.
struct LinkCounts {
    int cell[9][9] = {};
    int row[9][9] = {};
    int col[9][9] = {};
    int box[9][9] = {};
};

LinkCounts buildLinkCounts(const Propagator* propagator) {
    LinkCounts counts;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            const uint16_t mask = propagator->cand(row, col);
            counts.cell[row][col] = flags::count(mask);
            if (!propagator->isEmpty(row, col)) {
                continue;
            }
            const int boxIndex = Masks::boxIndex(row, col);
            for (int value = 1; value <= 9; ++value) {
                if ((mask & (1u << (value - 1))) == 0) {
                    continue;
                }
                ++counts.row[row][value - 1];
                ++counts.col[col][value - 1];
                ++counts.box[boxIndex][value - 1];
            }
        }
    }
    return counts;
}

bool isWeakLink(int node1, int node2) {
    int row1 = 0;
    int col1 = 0;
    int value1 = 0;
    int row2 = 0;
    int col2 = 0;
    int value2 = 0;
    decode(node1, &row1, &col1, &value1);
    decode(node2, &row2, &col2, &value2);
    return value1 == value2 && units::sees(row1, col1, row2, col2);
}

bool isStrongLink(int node1, int node2, const LinkCounts& counts) {
    int row1 = 0;
    int col1 = 0;
    int value1 = 0;
    int row2 = 0;
    int col2 = 0;
    int value2 = 0;
    decode(node1, &row1, &col1, &value1);
    decode(node2, &row2, &col2, &value2);

    if (row1 == row2 && col1 == col2) {
        return value1 != value2 && counts.cell[row1][col1] == 2;
    }
    if (value1 != value2) {
        return false;
    }
    if (row1 == row2 && counts.row[row1][value1 - 1] == 2) {
        return true;
    }
    if (col1 == col2 && counts.col[col1][value1 - 1] == 2) {
        return true;
    }
    if (Masks::boxIndex(row1, col1) == Masks::boxIndex(row2, col2)) {
        return counts.box[Masks::boxIndex(row1, col1)][value1 - 1] == 2;
    }
    return false;
}

// A candidate that is not part of any strong link can never start a valid
// chain, so the search does not start there.
bool isStrongLinked(int node, const LinkCounts& counts) {
    int row = 0;
    int col = 0;
    int value = 0;
    decode(node, &row, &col, &value);
    if (counts.cell[row][col] == 2) {
        return true;
    }
    if (counts.row[row][value - 1] == 2) {
        return true;
    }
    if (counts.col[col][value - 1] == 2) {
        return true;
    }
    return counts.box[Masks::boxIndex(row, col)][value - 1] == 2;
}

struct ChainPath {
    int node = 0;
    int start = 0;
    int parent = -1;  // the index of the parent chain, -1 for the root
    int depth = 0;
    bool lastLinkStrong = false;
};

bool chainContains(const std::vector<ChainPath>& chains, int chainIndex, int node) {
    int index = chainIndex;
    while (index >= 0) {
        if (chains[static_cast<size_t>(index)].node == node) {
            return true;
        }
        index = chains[static_cast<size_t>(index)].parent;
    }
    return false;
}

// The nodes the chain can continue with.
std::vector<int> findNextNodes(const Propagator* propagator, int current, bool needStrong,
                                const LinkCounts& counts) {
    std::vector<int> nextNodes;
    // The Lua reference deduplicates the nodes of one call; a cell of the row
    // can also be a cell of the box.
    auto addNode = [&nextNodes](int node) {
        for (const int existing : nextNodes) {
            if (existing == node) {
                return;
            }
        }
        nextNodes.push_back(node);
    };
    int currentRow = 0;
    int currentCol = 0;
    int currentValue = 0;
    decode(current, &currentRow, &currentCol, &currentValue);

    const uint16_t mask = propagator->cand(currentRow, currentCol);
    for (int value = 1; value <= 9; ++value) {
        if (value == currentValue || (mask & (1u << (value - 1))) == 0) {
            continue;
        }
        const int next = encode(currentRow, currentCol, value);
        if (!needStrong || isStrongLink(current, next, counts)) {
            addNode(next);
        }
    }

    const uint16_t valueBit = static_cast<uint16_t>(1u << (currentValue - 1));
    for (int col = 0; col < 9; ++col) {
        if (col == currentCol || (propagator->cand(currentRow, col) & valueBit) == 0) {
            continue;
        }
        const int next = encode(currentRow, col, currentValue);
        if (!needStrong || isStrongLink(current, next, counts)) {
            addNode(next);
        }
    }
    for (int row = 0; row < 9; ++row) {
        if (row == currentRow || (propagator->cand(row, currentCol) & valueBit) == 0) {
            continue;
        }
        const int next = encode(row, currentCol, currentValue);
        if (!needStrong || isStrongLink(current, next, counts)) {
            addNode(next);
        }
    }
    const int boxIndex = Masks::boxIndex(currentRow, currentCol);
    for (const units::Cell& cell : units::boxCells(boxIndex)) {
        if ((cell.row == currentRow && cell.col == currentCol) ||
            (propagator->cand(cell.row, cell.col) & valueBit) == 0) {
            continue;
        }
        const int next = encode(cell.row, cell.col, currentValue);
        if (!needStrong || isStrongLink(current, next, counts)) {
            addNode(next);
        }
    }

    return nextNodes;
}

// The chain nodes from the root to the current one.
std::vector<Pattern::ChainNode> decodeChain(const std::vector<ChainPath>& chains, int chainIndex) {
    std::vector<Pattern::ChainNode> nodes;
    int index = chainIndex;
    while (index >= 0) {
        const ChainPath& chain = chains[static_cast<size_t>(index)];
        int row = 0;
        int col = 0;
        int value = 0;
        decode(chain.node, &row, &col, &value);
        nodes.push_back(Pattern::ChainNode{row, col, value});
        index = chain.parent;
    }
    std::reverse(nodes.begin(), nodes.end());
    return nodes;
}

// The kind of a chain: an X-Chain keeps the same digit, an XY-Chain alternates
// between two cells.
void classifyChain(const std::vector<Pattern::ChainNode>& nodes, uint32_t* chainFlag, const char** kind) {
    const int firstValue = nodes.front().value;
    bool isXChain = true;
    for (size_t index = 1; index < nodes.size(); ++index) {
        if (nodes[index].value != firstValue) {
            isXChain = false;
            break;
        }
    }
    if (isXChain) {
        *chainFlag = flags::kXChain;
        *kind = "x_chain";
        return;
    }

    bool isXyChain = true;
    for (size_t index = 0; index + 1 < nodes.size(); index += 2) {
        if (nodes[index].row != nodes[index + 1].row || nodes[index].col != nodes[index + 1].col) {
            isXyChain = false;
            break;
        }
    }
    if (isXyChain) {
        *chainFlag = flags::kXYChain;
        *kind = "xy_chain";
        return;
    }

    *chainFlag = flags::kAlternatingInferenceChain;
    *kind = "aic";
}

// Applies the eliminations a chain allows.
bool findEliminations(Propagator* propagator, SolvePath* path, const std::vector<ChainPath>& chains,
                      int chainIndex) {
    const ChainPath& chain = chains[static_cast<size_t>(chainIndex)];
    if (chain.depth < 4 || chain.depth % 2 != 0) {
        return false;
    }

    int startRow = 0;
    int startCol = 0;
    int startValue = 0;
    int lastRow = 0;
    int lastCol = 0;
    int lastValue = 0;
    decode(chain.start, &startRow, &startCol, &startValue);
    decode(chain.node, &lastRow, &lastCol, &lastValue);

    bool progress = false;
    PatternPtr pattern;
    uint32_t chainFlag = 0;
    const char* kind = nullptr;
    bool metaReady = false;

    auto ensureChainMeta = [&]() -> bool {
        if (!metaReady) {
            const std::vector<Pattern::ChainNode> nodes = decodeChain(chains, chainIndex);
            classifyChain(nodes, &chainFlag, &kind);
            metaReady = true;
        }
        const uint32_t chainFlags = flags::kAlternatingInferenceChain | flags::kXChain | flags::kXYChain;
        uint32_t allowed = propagator->techniques() & chainFlags;
        if (allowed == 0) {
            allowed = chainFlags;
        }
        return (allowed & chainFlag) != 0;
    };

    if (startValue == lastValue) {
        const uint16_t valueBit = static_cast<uint16_t>(1u << (startValue - 1));
        for (int row = 0; row < 9; ++row) {
            for (int col = 0; col < 9; ++col) {
                if ((row == startRow && col == startCol) || (row == lastRow && col == lastCol)) {
                    continue;
                }
                if ((propagator->cand(row, col) & valueBit) == 0) {
                    continue;
                }
                const int target = encode(row, col, startValue);
                if (!isWeakLink(chain.start, target) || !isWeakLink(chain.node, target)) {
                    continue;
                }
                if (!ensureChainMeta()) {
                    return false;
                }
                if (!pattern) {
                    pattern = std::make_shared<Pattern>();
                    pattern->kind = kind;
                    pattern->nodes = decodeChain(chains, chainIndex);
                    pattern->values.push_back(startValue);
                }
                progress = propagator->eliminateCandidate(row, col, valueBit, chainFlag, path, pattern) || progress;
            }
        }
    } else if (startRow == lastRow && startCol == lastCol) {
        const uint16_t mask = propagator->cand(startRow, startCol);
        const uint16_t keep = static_cast<uint16_t>((1u << (startValue - 1)) | (1u << (lastValue - 1)));
        const uint16_t remove = static_cast<uint16_t>(mask & static_cast<uint16_t>(~keep));
        if (remove != 0) {
            if (!ensureChainMeta()) {
                return false;
            }
            pattern = std::make_shared<Pattern>();
            pattern->kind = kind;
            pattern->nodes = decodeChain(chains, chainIndex);
            pattern->values = candidatesFromMask(remove);
            progress = propagator->eliminateMultipleCandidates(startRow, startCol, remove, chainFlag, path, pattern);
        }
    }

    return progress;
}

}  // namespace

bool applyAic(Propagator* propagator, SolvePath* path, std::string* status) {
    ++propagator->metrics().calls;

    const int maxDepth = propagator->aicMaxDepth() > 0 ? propagator->aicMaxDepth() : kMaxDepth;
    const int maxExpansions =
        propagator->aicMaxExpansions() > 0 ? propagator->aicMaxExpansions() : kMaxExpansions;

    const LinkCounts counts = buildLinkCounts(propagator);

    std::vector<int> starts;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            const uint16_t mask = propagator->cand(row, col);
            for (int value = 1; value <= 9; ++value) {
                if ((mask & (1u << (value - 1))) == 0) {
                    continue;
                }
                const int node = encode(row, col, value);
                if (isStrongLinked(node, counts)) {
                    starts.push_back(node);
                }
            }
        }
    }

    long long expansions = 0;
    bool depthCapped = false;

    for (const int start : starts) {
        std::vector<ChainPath> chains;
        ChainPath root;
        root.node = start;
        root.start = start;
        root.parent = -1;
        root.depth = 1;
        root.lastLinkStrong = false;
        chains.push_back(root);

        size_t head = 0;
        while (head < chains.size()) {
            const ChainPath current = chains[head];
            ++head;
            if (current.depth >= maxDepth) {
                depthCapped = true;
                continue;
            }
            ++expansions;
            ++propagator->metrics().expansions;
            if (expansions > maxExpansions) {
                ++propagator->metrics().caps;
                if (status != nullptr) {
                    *status = kStatusSearchCapped;
                }
                return false;
            }

            const bool needStrong = !current.lastLinkStrong;
            for (const int next : findNextNodes(propagator, current.node, needStrong, counts)) {
                if (chainContains(chains, static_cast<int>(head) - 1, next)) {
                    continue;
                }
                ChainPath child;
                child.node = next;
                child.start = current.start;
                child.parent = static_cast<int>(head) - 1;
                child.depth = current.depth + 1;
                child.lastLinkStrong = needStrong;
                chains.push_back(child);

                if (child.lastLinkStrong && child.depth >= 4) {
                    if (findEliminations(propagator, path, chains, static_cast<int>(chains.size()) - 1)) {
                        return true;
                    }
                }

                const long long live = static_cast<long long>(chains.size()) - static_cast<long long>(head) + 1;
                if (live > propagator->metrics().maxLiveQueue) {
                    propagator->metrics().maxLiveQueue = live;
                }
            }
        }
    }

    if (depthCapped) {
        ++propagator->metrics().caps;
        if (status != nullptr) {
            *status = kStatusSearchCapped;
        }
        return false;
    }

    return false;
}

}  // namespace ksp
