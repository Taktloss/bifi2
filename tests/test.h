// Bi-Fi 2 source port – minimal test framework.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace bifi::test {

struct Case {
    const char* name;
    std::function<void()> fn;
};

std::vector<Case>& registry();

struct Register {
    Register(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

// Thrown by SKIP(): test needs data that is not available (e.g. BIFI_DATA not set).
struct Skip {
    std::string why;
};

struct Failure {
    std::string what;
};

} // namespace bifi::test

#define TEST_CAT2(a, b) a##b
#define TEST_CAT(a, b) TEST_CAT2(a, b)
#define TEST(name)                                                                   \
    static void TEST_CAT(test_fn_, __LINE__)();                                      \
    static ::bifi::test::Register TEST_CAT(test_reg_, __LINE__)(name, TEST_CAT(test_fn_, __LINE__)); \
    static void TEST_CAT(test_fn_, __LINE__)()

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            std::ostringstream os_;                                                  \
            os_ << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond ") failed";       \
            throw ::bifi::test::Failure{os_.str()};                                  \
        }                                                                            \
    } while (0)

#define CHECK_EQ(a, b)                                                               \
    do {                                                                             \
        auto va_ = (a);                                                              \
        auto vb_ = (b);                                                              \
        if (!(va_ == vb_)) {                                                         \
            std::ostringstream os_;                                                  \
            os_ << __FILE__ << ":" << __LINE__ << ": " #a " == " #b " failed (" << va_ \
                << " vs " << vb_ << ")";                                             \
            throw ::bifi::test::Failure{os_.str()};                                  \
        }                                                                            \
    } while (0)

#define SKIP(why) throw ::bifi::test::Skip{why}
