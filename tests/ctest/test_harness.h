// Minimal test harness.
//
// The port has no external test dependency: a couple of macros and a counter
// are enough for the engine unit tests, and they run in the same container as
// the cross build.

#pragma once

#include <cstdio>
#include <sstream>
#include <string>

namespace ksp {
namespace test {

template <typename T>
std::string toText(const T& value) {
    std::ostringstream stream;
    stream << value;
    return stream.str();
}

inline int& failureCount() {
    static int count = 0;
    return count;
}

inline void reportFailure(const char* file, int line, const std::string& message) {
    ++failureCount();
    std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, message.c_str());
}

inline int summary(const char* suite) {
    if (failureCount() == 0) {
        std::fprintf(stderr, "ok %s\n", suite);
        return 0;
    }
    std::fprintf(stderr, "FAILED %s (%d failures)\n", suite, failureCount());
    return 1;
}

}  // namespace test
}  // namespace ksp

#define KSP_CHECK(expression)                                                                        \
    do {                                                                                              \
        if (!(expression)) {                                                                          \
            ksp::test::reportFailure(__FILE__, __LINE__, "expected: " #expression);                  \
        }                                                                                             \
    } while (false)

#define KSP_CHECK_EQ(actual, expected)                                                               \
    do {                                                                                              \
        const auto kspActual = (actual);                                                             \
        const auto kspExpected = (expected);                                                         \
        if (!(kspActual == kspExpected)) {                                                           \
            ksp::test::reportFailure(__FILE__, __LINE__,                                            \
                                     std::string(#actual) + " != " + #expected + " (" +              \
                                         ksp::test::toText(kspActual) + " vs " +                   \
                                         ksp::test::toText(kspExpected) + ")");                         \
        }                                                                                             \
    } while (false)
