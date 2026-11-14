// Minimal host test framework for the Controller core.
// Register tests with TEST("name") { ... } and assert with CHECK / CHECK_EQ.
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace testing {

struct TestCase {
  const char* name;
  std::function<void()> body;
};

inline std::vector<TestCase>& registry() {
  static std::vector<TestCase> tests;
  return tests;
}

inline int& failures() {
  static int count = 0;
  return count;
}

struct Registrar {
  Registrar(const char* name, std::function<void()> body) {
    registry().push_back(TestCase{name, body});
  }
};

inline void fail(const char* file, int line, const std::string& message) {
  std::printf("  %s:%d: %s\n", file, line, message.c_str());
  ++failures();
}

// Renders a value for a failure message.
template <typename T>
std::string describe(const T& value) {
  return std::to_string(value);
}
inline std::string describe(const std::string& value) {
  return "\"" + value + "\"";
}
inline std::string describe(const char* value) {
  return describe(std::string(value));
}

inline int runAll() {
  int failedTests = 0;
  for (const TestCase& test : registry()) {
    const int before = failures();
    test.body();
    const bool passed = failures() == before;
    std::printf("[%s] %s\n", passed ? "PASS" : "FAIL", test.name);
    if (!passed) ++failedTests;
  }
  std::printf("\n%u tests, %d failed\n",
              static_cast<unsigned>(registry().size()), failedTests);
  return failedTests == 0 ? 0 : 1;
}

}  // namespace testing

#define TESTING_CONCAT_INNER(a, b) a##b
#define TESTING_CONCAT(a, b) TESTING_CONCAT_INNER(a, b)
#define TEST(name)                                                        \
  static void TESTING_CONCAT(test_fn_, __LINE__)();                       \
  static ::testing::Registrar TESTING_CONCAT(test_reg_, __LINE__)(        \
      name, TESTING_CONCAT(test_fn_, __LINE__));                          \
  static void TESTING_CONCAT(test_fn_, __LINE__)()

#define CHECK(cond)                                                 \
  do {                                                              \
    if (!(cond)) ::testing::fail(__FILE__, __LINE__, "CHECK(" #cond ")"); \
  } while (0)

#define CHECK_EQ(actual, expected)                                          \
  do {                                                                      \
    const auto testing_a = (actual);                                        \
    const auto testing_e = (expected);                                      \
    if (!(testing_a == testing_e))                                          \
      ::testing::fail(__FILE__, __LINE__,                                   \
                      "CHECK_EQ(" #actual ", " #expected ") failed: got " + \
                          ::testing::describe(testing_a) + ", expected " +  \
                          ::testing::describe(testing_e));                  \
  } while (0)
