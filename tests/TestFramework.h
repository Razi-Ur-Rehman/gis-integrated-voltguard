#pragma once
/**
 * @file TestFramework.h
 * @brief Tiny self-registering assertion harness (no external dependencies).
 *
 *   TEST_CASE("name") { CHECK(x); CHECK_EQ(a, b); CHECK_NEAR(a, b, eps); CHECK_THROWS(expr, Type); }
 *
 * A failing CHECK records the failure and the test continues, so one run
 * reports every broken expectation. The process exit code is the number of
 * failed test cases (0 = all passed).
 */

#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace vgtest {

struct TestCase {
    std::string name;
    std::function<void()> body;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& currentFailures() {
    static int failures = 0;
    return failures;
}

struct Registrar {
    Registrar(const std::string& name, std::function<void()> body) { registry().push_back({name, std::move(body)}); }
};

inline void reportFailure(const char* file, int line, const std::string& message) {
    ++currentFailures();
    std::cerr << "    FAILED " << file << ":" << line << "  " << message << '\n';
}

template <typename A, typename B>
void checkEqual(const A& a, const B& b, const char* exprA, const char* exprB, const char* file, int line) {
    if (!(a == b)) {
        std::ostringstream os;
        os << exprA << " == " << exprB << "  (got " << a << " vs " << b << ")";
        reportFailure(file, line, os.str());
    }
}

inline int runAll(const std::string& suiteName) {
    int failedCases = 0;
    std::cout << "Running " << registry().size() << " " << suiteName << " test case(s)\n";
    for (const auto& t : registry()) {
        currentFailures() = 0;
        try {
            t.body();
        } catch (const std::exception& e) {
            reportFailure("<exception>", 0, std::string("unexpected exception: ") + e.what());
        } catch (...) {
            reportFailure("<exception>", 0, "unexpected non-standard exception");
        }
        if (currentFailures() == 0) {
            std::cout << "  [PASS] " << t.name << '\n';
        } else {
            std::cout << "  [FAIL] " << t.name << " (" << currentFailures() << " failed check(s))\n";
            ++failedCases;
        }
    }
    std::cout << (failedCases == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED") << ": "
              << registry().size() - static_cast<std::size_t>(failedCases) << "/" << registry().size()
              << " test cases passed\n";
    return failedCases;
}

}  // namespace vgtest

#define VG_CONCAT_INNER(a, b) a##b
#define VG_CONCAT(a, b) VG_CONCAT_INNER(a, b)

#define TEST_CASE(name)                                                                       \
    static void VG_CONCAT(vg_test_fn_, __LINE__)();                                           \
    static const vgtest::Registrar VG_CONCAT(vg_test_reg_, __LINE__)(name, &VG_CONCAT(vg_test_fn_, __LINE__)); \
    static void VG_CONCAT(vg_test_fn_, __LINE__)()

#define CHECK(expr)                                                       \
    do {                                                                  \
        if (!(expr)) vgtest::reportFailure(__FILE__, __LINE__, "CHECK(" #expr ")"); \
    } while (0)

#define CHECK_EQ(a, b) vgtest::checkEqual((a), (b), #a, #b, __FILE__, __LINE__)

#define CHECK_NEAR(a, b, eps)                                                                        \
    do {                                                                                             \
        const double vg_a = static_cast<double>(a);                                                  \
        const double vg_b = static_cast<double>(b);                                                  \
        if (std::fabs(vg_a - vg_b) > (eps)) {                                                        \
            std::ostringstream vg_os;                                                                \
            vg_os << #a " ~= " #b "  (got " << vg_a << " vs " << vg_b << ")";                         \
            vgtest::reportFailure(__FILE__, __LINE__, vg_os.str());                                  \
        }                                                                                            \
    } while (0)

#define CHECK_THROWS(expr, ExceptionType)                                                              \
    do {                                                                                               \
        bool vg_thrown = false;                                                                        \
        try {                                                                                          \
            (void)(expr);                                                                              \
        } catch (const ExceptionType&) {                                                               \
            vg_thrown = true;                                                                          \
        } catch (...) {                                                                                \
        }                                                                                              \
        if (!vg_thrown) vgtest::reportFailure(__FILE__, __LINE__, "expected " #ExceptionType " from " #expr); \
    } while (0)

#define CHECK_NOTHROW(expr)                                                                          \
    do {                                                                                             \
        try {                                                                                        \
            (void)(expr);                                                                            \
        } catch (const std::exception& vg_e) {                                                       \
            vgtest::reportFailure(__FILE__, __LINE__, std::string("unexpected exception from " #expr ": ") + vg_e.what()); \
        }                                                                                            \
    } while (0)
