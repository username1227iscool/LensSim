#pragma once
// Tiny dependency-free test harness. Swap for Catch2/doctest later if desired.
#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

namespace test {
struct Case { const char* name; std::function<void()> fn; };
inline std::vector<Case>& Registry() { static std::vector<Case> r; return r; }
inline int& Failures() { static int f = 0; return f; }
struct Registrar { Registrar(const char* n, std::function<void()> f) { Registry().push_back({n, std::move(f)}); } };
}

#define TEST(name) static void name(); static test::Registrar reg_##name(#name, name); static void name()
#define CHECK(cond) do { if (!(cond)) { std::printf("    FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++test::Failures(); } } while (0)
#define CHECK_NEAR(a, b, eps) CHECK(std::abs((a) - (b)) <= (eps))
