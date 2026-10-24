// Bi-Fi 2 source port – test runner.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdio>
#include <exception>

#include "test.h"

namespace bifi::test {
std::vector<Case>& registry()
{
    static std::vector<Case> r;
    return r;
}
} // namespace bifi::test

int main()
{
    int failed = 0, skipped = 0;
    for (const auto& c : bifi::test::registry()) {
        try {
            c.fn();
            std::printf("ok    %s\n", c.name);
        } catch (const bifi::test::Skip& s) {
            ++skipped;
            std::printf("skip  %s (%s)\n", c.name, s.why.c_str());
        } catch (const bifi::test::Failure& f) {
            ++failed;
            std::printf("FAIL  %s\n      %s\n", c.name, f.what.c_str());
        } catch (const std::exception& e) {
            ++failed;
            std::printf("FAIL  %s\n      exception: %s\n", c.name, e.what());
        }
    }
    std::printf("%zu tests, %d failed, %d skipped\n", bifi::test::registry().size(), failed, skipped);
    return failed ? 1 : 0;
}
