#pragma once

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace smashset::test {

struct TestFailure final : public std::runtime_error {
    explicit TestFailure(const std::string& msg) : std::runtime_error(msg) {}
};

struct TestCase {
    const char* name;
    void (*fn)();
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> cases;
    return cases;
}

inline int& current_check_failures() {
    static int failures = 0;
    return failures;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back(TestCase{name, fn}); }
};

inline int run_all_tests() {
    int passed = 0;
    int failed = 0;

    for (const TestCase& tc : registry()) {
        current_check_failures() = 0;
        try {
            tc.fn();
            if (current_check_failures() == 0) {
                std::cout << "[PASS] " << tc.name << '\n';
                ++passed;
            } else {
                std::cout << "[FAIL] " << tc.name << " (" << current_check_failures()
                          << " check failures)\n";
                ++failed;
            }
        } catch (const TestFailure& ex) {
            std::cout << "[FAIL] " << tc.name << ": " << ex.what() << '\n';
            ++failed;
        } catch (const std::exception& ex) {
            std::cout << "[FAIL] " << tc.name << ": unexpected exception: " << ex.what() << '\n';
            ++failed;
        }
    }

    std::cout << "Summary: " << passed << " passed, " << failed << " failed (total "
              << (passed + failed) << ")\n";
    return failed == 0 ? 0 : 1;
}

}  // namespace smashset::test

#define SMASHSET_CONCAT_INNER(a, b) a##b
#define SMASHSET_CONCAT(a, b) SMASHSET_CONCAT_INNER(a, b)

#define TEST_CASE(test_name)                                                                     \
    static void SMASHSET_CONCAT(test_fn_, __LINE__)();                                           \
    static ::smashset::test::Registrar SMASHSET_CONCAT(test_reg_, __LINE__)(                     \
        test_name, &SMASHSET_CONCAT(test_fn_, __LINE__));                                        \
    static void SMASHSET_CONCAT(test_fn_, __LINE__)()

#define CHECK(expr)                                                                              \
    do {                                                                                         \
        if (!(expr)) {                                                                           \
            ++::smashset::test::current_check_failures();                                        \
            std::cerr << "  CHECK failed at " << __FILE__ << ":" << __LINE__ << ": " << #expr    \
                      << '\n';                                                                   \
        }                                                                                        \
    } while (false)

#define REQUIRE(expr)                                                                            \
    do {                                                                                         \
        if (!(expr)) {                                                                           \
            std::ostringstream oss;                                                              \
            oss << "REQUIRE failed at " << __FILE__ << ":" << __LINE__ << ": " << #expr;         \
            throw ::smashset::test::TestFailure(oss.str());                                      \
        }                                                                                        \
    } while (false)
