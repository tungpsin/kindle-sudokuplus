#include "engine/board.h"

namespace ksp {

bool Board::fromString(const std::string& text, Board* out, std::string* error) {
    auto fail = [error](const char* message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (text.size() != static_cast<size_t>(kSize)) {
        return fail("input string must be exactly 81 characters long");
    }
    Board board;
    for (int i = 0; i < kSize; ++i) {
        const char ch = text[static_cast<size_t>(i)];
        if (ch == '.' || ch == '_') {
            board.cells_[static_cast<size_t>(i)] = 0;
        } else if (ch >= '0' && ch <= '9') {
            board.cells_[static_cast<size_t>(i)] = static_cast<uint8_t>(ch - '0');
        } else {
            return fail("input string must contain only digits '0'-'9'");
        }
    }
    *out = board;
    return true;
}

std::string Board::toString() const {
    std::string out;
    out.reserve(kSize);
    for (int i = 0; i < kSize; ++i) {
        out.push_back(static_cast<char>('0' + cells_[static_cast<size_t>(i)]));
    }
    return out;
}

int Board::countClues() const {
    int count = 0;
    for (int i = 0; i < kSize; ++i) {
        if (cells_[static_cast<size_t>(i)] != 0) {
            ++count;
        }
    }
    return count;
}

bool Board::preservesGivens(const Board& solution) const {
    for (int i = 0; i < kSize; ++i) {
        const uint8_t given = cells_[static_cast<size_t>(i)];
        if (given != 0 && solution.cells_[static_cast<size_t>(i)] != given) {
            return false;
        }
    }
    return true;
}

}  // namespace ksp
