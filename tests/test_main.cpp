// Test runner: runs every registered test (optionally only those whose name contains argv[1]).
// SPDX-License-Identifier: MIT
#include <chrono>
#include <cstring>

#include "testlib.hpp"

int main(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int passed = 0, failed = 0;
    for (const auto& c : tl::registry()) {
        if (filter && c.name.find(filter) == std::string::npos) continue;
        const auto t0 = std::chrono::steady_clock::now();
        try {
            c.fn();
            ++passed;
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::printf("[ PASS ] %-48s %8.1f ms\n", c.name.c_str(), ms);
        } catch (const std::exception& e) {
            ++failed;
            std::printf("[ FAIL ] %s\n         %s\n", c.name.c_str(), e.what());
        }
    }
    std::printf("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
