// Minimal self-contained test harness (GoogleTest-like TEST/CHECK macros, no dependencies).
// SPDX-License-Identifier: MIT
#pragma once

#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace tl {

struct Case {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> r;
    return r;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

struct Failure : std::runtime_error {
    Failure(const char* file, int line, const std::string& what)
        : std::runtime_error(std::string(file) + ":" + std::to_string(line) + ": " + what) {}
};

}  // namespace tl

#define TL_CAT2(a, b) a##b
#define TL_CAT(a, b) TL_CAT2(a, b)
#define TEST(name)                                                         \
    static void name();                                                    \
    static tl::Registrar TL_CAT(tl_reg_, name)(#name, name);               \
    static void name()

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) throw tl::Failure(__FILE__, __LINE__, "CHECK(" #cond ")"); \
    } while (0)

#define CHECK_MSG(cond, msg)                                               \
    do {                                                                   \
        if (!(cond)) throw tl::Failure(__FILE__, __LINE__, std::string("CHECK(" #cond ") ") + (msg)); \
    } while (0)

#define CHECK_THROWS(expr)                                                 \
    do {                                                                   \
        bool tl_threw = false;                                             \
        try {                                                              \
            (void)(expr);                                                  \
        } catch (...) {                                                    \
            tl_threw = true;                                               \
        }                                                                  \
        if (!tl_threw) throw tl::Failure(__FILE__, __LINE__, "expected exception: " #expr); \
    } while (0)
