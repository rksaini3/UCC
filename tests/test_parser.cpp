#include "test_util.hpp"
#include "ucc/ast.hpp"
#include "ucc/lexer.hpp"
#include "ucc/parser.hpp"
#include "ucc/semantic.hpp"

namespace {

ucc::Program parse(const std::string& src) {
  ucc::Lexer lx(src);
  ucc::Parser p(lx.tokenize());
  return p.parseProgram();
}

}  // namespace

UCC_TEST(parser_vec_add_kernel) {
  auto prog = parse(R"(
    kernel void vec_add(float* a, float* b, float* c, int n) {
      int i = global_id(0);
      if (i < n) {
        c[i] = a[i] + b[i];
      }
    }
  )");
  ucc_test::check(prog.kernels.size() == 1, "one kernel");
  ucc_test::check(prog.kernels[0].name == "vec_add", "name");
  ucc_test::check(prog.kernels[0].params.size() == 4, "four params");
  ucc_test::check(prog.kernels[0].params[0].type.isPointer, "a is pointer");
}

UCC_TEST(parser_rejects_non_void_kernel) {
  bool threw = false;
  try {
    parse("kernel int bad(int n) { return n; }");
  } catch (const ucc::CompileError&) {
    threw = true;
  }
  ucc_test::check(threw, "non-void kernel must be rejected");
}

UCC_TEST(semantic_flags_undeclared_variable) {
  auto prog = parse("kernel void k(int n) { x = n; }");
  auto diags = ucc::checkProgram(prog);
  ucc_test::check(!diags.empty(), "expected an error for undeclared 'x'");
}

UCC_TEST(semantic_accepts_valid_kernel) {
  auto prog = parse(R"(
    kernel void k(float* a, int n) {
      int i = global_id(0);
      if (i < n) { a[i] = 1.0; }
    }
  )");
  auto diags = ucc::checkProgram(prog);
  ucc_test::check(diags.empty(), "valid kernel should have no diagnostics");
}

UCC_TEST(parser_for_loop_structure) {
  auto prog = parse("kernel void k(int n) { for (int i = 0; i < n; i += 1) { } }");
  auto* f = dynamic_cast<ucc::ForStmt*>(prog.kernels[0].body->body[0].get());
  ucc_test::check(f != nullptr, "for statement parsed");
  ucc_test::check(f->init && f->cond && f->step, "init, cond and step present");
}

UCC_TEST(semantic_rejects_bad_builtin_dim) {
  auto prog = parse("kernel void k(int n) { int i = global_id(3); }");
  ucc_test::check(!ucc::checkProgram(prog).empty(), "dimension 3 must be rejected");
}

UCC_TEST(semantic_rejects_builtin_arg_count) {
  auto prog = parse("kernel void k(int n) { int i = global_id(); }");
  ucc_test::check(!ucc::checkProgram(prog).empty(), "global_id() without dim must be rejected");
}