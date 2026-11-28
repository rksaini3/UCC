#pragma once

#include <ostream>
#include <string>

#include "ucc/ast.hpp"

namespace ucc {

// How built-in functions are spelled in the target language.
enum class BuiltinStyle { Cuda, Hip, Cpu };

// C/C++ spelling of a ucc type (pointers keep the '*').
std::string cType(const Type& t);

// Emits a '{ ... }' block for a kernel body, with indentation.
void emitBody(std::ostream& out, const BlockStmt& body, BuiltinStyle style, int depth);

}  // namespace ucc