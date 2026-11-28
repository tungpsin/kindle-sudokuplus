#include "engine/prng.h"

namespace ksp {

int Prng::intn(int n) {
    if (n <= 0) {
        return 0;
    }
    return static_cast<int>(next() % static_cast<uint32_t>(n)) + 1;
}

}  // namespace ksp
