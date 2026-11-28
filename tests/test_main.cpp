#include <cstdlib>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

#include "test_util.hpp"

int main() {
  int failed = 0;
  for (const auto& t : ucc_test::registry()) {
    try {
      t.fn();
      std::cout << "[PASS] " << t.name << "\n";
    } catch (const std::exception& e) {
      ++failed;
      std::cout << "[FAIL] " << t.name << ": " << e.what() << "\n";
    }
  }
  std::cout << (ucc_test::registry().size() - failed) << "/"
            << ucc_test::registry().size() << " tests passed\n";
  return failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}