#pragma once

#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace ucc_test {

struct TestCase {
  std::string name;
  std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
  static std::vector<TestCase> tests;
  return tests;
}

struct Registrar {
  Registrar(const char* name, std::function<void()> fn) {
    registry().push_back({name, std::move(fn)});
  }
};

inline void check(bool cond, const std::string& msg) {
  if (!cond) throw std::runtime_error(msg);
}

inline void checkContains(const std::string& haystack, const std::string& needle) {
  if (haystack.find(needle) == std::string::npos) {
    throw std::runtime_error("expected output to contain: " + needle +
                             "\n--- got ---\n" + haystack);
  }
}

}  // namespace ucc_test

#define UCC_TEST(name)                                                  \
  static void name();                                                   \
  static ucc_test::Registrar name##_registrar(#name, &name);            \
  static void name()