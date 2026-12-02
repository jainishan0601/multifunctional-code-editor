// A deliberately tiny, dependency-free unit-test harness.
//
//   TEST(name) { CHECK(cond); CHECK_EQ(actual, expected); }
//
// Tests self-register at static-initialisation time; test_main.cpp runs them.
#pragma once

#include <sstream>
#include <string>
#include <vector>

namespace mtest {

struct TestCase {
    const char* name;
    void (*fn)();
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back(TestCase{name, fn}); }
};

struct Failure {
    std::string message;
};

inline long& checkCount() {
    static long count = 0;
    return count;
}

}  // namespace mtest

#define MTEST_CAT_(a, b) a##b
#define MTEST_CAT(a, b) MTEST_CAT_(a, b)

#define TEST(name)                                                              \
    static void name();                                                         \
    static ::mtest::Registrar MTEST_CAT(mtest_reg_, name)(#name, &name);        \
    static void name()

#define CHECK(cond)                                                             \
    do {                                                                        \
        ++::mtest::checkCount();                                                \
        if (!(cond)) {                                                          \
            std::ostringstream mtest_os_;                                       \
            mtest_os_ << __FILE__ << ':' << __LINE__ << ": CHECK(" #cond ")";   \
            throw ::mtest::Failure{mtest_os_.str()};                            \
        }                                                                       \
    } while (0)

#define CHECK_EQ(actual, expected)                                              \
    do {                                                                        \
        ++::mtest::checkCount();                                                \
        const auto& mtest_a_ = (actual);                                        \
        const auto& mtest_e_ = (expected);                                      \
        if (!(mtest_a_ == mtest_e_)) {                                          \
            std::ostringstream mtest_os_;                                       \
            mtest_os_ << __FILE__ << ':' << __LINE__ << ": CHECK_EQ(" #actual   \
                      << ", " #expected ")\n      expected: " << mtest_e_       \
                      << "\n        actual: " << mtest_a_;                      \
            throw ::mtest::Failure{mtest_os_.str()};                            \
        }                                                                       \
    } while (0)
