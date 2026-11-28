#pragma once

#include <string>

#include "ucc/ast.hpp"

namespace ucc {

enum class Backend { Cuda, Hip, Cpu };

// Parse a backend name ("cuda", "hip", "cpu"). Throws std::invalid_argument on unknown names.
Backend parseBackend(const std::string& name);

// Generate target source code for a checked program.
std::string generateCode(const Program& program, Backend backend);

// Individual backends (also exposed for tests).
std::string emitCuda(const Program& program);
std::string emitHip(const Program& program);
std::string emitCpu(const Program& program);

}  // namespace ucc