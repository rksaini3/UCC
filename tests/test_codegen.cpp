#include "test_util.hpp"
#include "ucc/backend.hpp"
#include "ucc/lexer.hpp"
#include "ucc/parser.hpp"

namespace {

const char* kVecAdd = R"(
kernel void vec_add(float* a, float* b, float* c, int n) {
  int i = global_id(0);
  if (i < n) {
    c[i] = a[i] + b[i];
  }
}
)";

ucc::Program parseVecAdd() {
  ucc::Lexer lx(kVecAdd);
  ucc::Parser p(lx.tokenize());
  return p.parseProgram();
}

}  // namespace

UCC_TEST(codegen_cuda_emits_global_kernel) {
  auto out = ucc::emitCuda(parseVecAdd());
  ucc_test::checkContains(out, "__global__ void vec_add(");
  ucc_test::checkContains(out, "blockIdx.x * blockDim.x + threadIdx.x");
  ucc_test::checkContains(out, "#include <cuda_runtime.h>");
}

UCC_TEST(codegen_hip_emits_hip_header) {
  auto out = ucc::emitHip(parseVecAdd());
  ucc_test::checkContains(out, "#include <hip/hip_runtime.h>");
  ucc_test::checkContains(out, "__global__ void vec_add(");
}

UCC_TEST(codegen_cpu_emits_thread_function_and_launcher) {
  auto out = ucc::emitCpu(parseVecAdd());
  ucc_test::checkContains(out, "vec_add_thread(");
  ucc_test::checkContains(out, "void vec_add_launch(");
  ucc_test::checkContains(out, "#pragma omp parallel for");
}

UCC_TEST(backend_parse_names) {
  ucc_test::check(ucc::parseBackend("cuda") == ucc::Backend::Cuda, "cuda");
  ucc_test::check(ucc::parseBackend("hip") == ucc::Backend::Hip, "hip");
  ucc_test::check(ucc::parseBackend("cpu") == ucc::Backend::Cpu, "cpu");
  bool threw = false;
  try {
    ucc::parseBackend("opencl");
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  ucc_test::check(threw, "unknown backend must throw");
}

UCC_TEST(codegen_for_loop_and_sync) {
  ucc::Lexer lx(R"(
kernel void scale(float* a, int n) {
  for (int i = 0; i < n; i += 1) {
    a[i] = a[i] * 2.0;
  }
  sync();
}
)");
  ucc::Parser p(lx.tokenize());
  auto prog = p.parseProgram();
  ucc_test::checkContains(ucc::emitCuda(prog), "for (int i = 0; (i < n); i += 1)");
  ucc_test::checkContains(ucc::emitCuda(prog), "__syncthreads();");
  ucc_test::checkContains(ucc::emitCpu(prog), "(void)0;");
  ucc_test::checkContains(ucc::emitCuda(prog), "2.0f");
}