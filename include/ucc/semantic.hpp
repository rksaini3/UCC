#pragma once

#include <string>
#include <vector>

#include "ucc/ast.hpp"

namespace ucc {

struct Diagnostic {
  SourceLocation loc;
  std::string message;
};

// Checks names, types and built-in usage. Returns the list of errors (empty if OK).
std::vector<Diagnostic> checkProgram(const Program& program);

}  // namespace ucc