#include "ucc/backend.hpp"

#include <stdexcept>

namespace ucc {

Backend parseBackend(const std::string& name) {
  if (name == "cuda") return Backend::Cuda;
  if (name == "hip") return Backend::Hip;
  if (name == "cpu") return Backend::Cpu;
  throw std::invalid_argument("unknown backend '" + name + "' (use cuda, hip, or cpu)");
}

std::string generateCode(const Program& program, Backend backend) {
  switch (backend) {
    case Backend::Cuda: return emitCuda(program);
    case Backend::Hip: return emitHip(program);
    case Backend::Cpu: return emitCpu(program);
  }
  throw std::logic_error("unhandled backend");
}

}  // namespace ucc