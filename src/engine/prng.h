// Deterministic PRNG: xorshift32.
//
// A port of sudokuplus.koplugin/sudokuplus/core/prng.lua. The exact bit
// pattern matters: the parity oracle compares generated puzzles against the
// Lua reference, so the state update and the modulo reduction must stay
// identical.
//
// The engine never uses math.random(): every random decision goes through an
// injected Prng so that a seed reproduces a game exactly.

#pragma once

#include <cstdint>
#include <vector>

namespace ksp {

class Prng {
public:
    static constexpr uint32_t kDefaultSeed = 0x9E3779B9u;

    // A zero seed is replaced by the default one (xorshift would be stuck).
    explicit Prng(uint32_t seed = kDefaultSeed) : state_(seed != 0 ? seed : kDefaultSeed) {}

    uint32_t next() {
        uint32_t x = state_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state_ = x;
        return state_;
    }

    // Returns a value in 1..n, like the Lua reference (mt:int(n)).
    int intn(int n);

    // Fisher-Yates shuffle, same order as the Lua reference (mt:shuffle).
    template <typename T>
    void shuffle(std::vector<T>* list) {
        for (int i = static_cast<int>(list->size()); i >= 2; --i) {
            const int j = intn(i) - 1;
            std::swap((*list)[static_cast<size_t>(i - 1)], (*list)[static_cast<size_t>(j)]);
        }
    }

    uint32_t state() const { return state_; }
    void setState(uint32_t state) { state_ = state; }

private:
    uint32_t state_;
};

}  // namespace ksp
