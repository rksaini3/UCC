#include "ucc/semantic.hpp"

#include <unordered_map>
#include <unordered_set>

namespace ucc {

namespace {

const std::unordered_set<std::string>& builtins() {
  static const std::unordered_set<std::string> names = {
      "global_id", "thread_id", "block_id", "block_size", "sync"};
  return names;
}

class Checker {
 public:
  std::vector<Diagnostic> run(const Program& program) {
    for (const auto& k : program.kernels) {
      scopes_.clear();
      pushScope();
      for (const auto& p : k.params) {
        declare(p.name, p.type, k.loc);
      }
      checkBlock(*k.body, /*newScope=*/false);
      popScope();
    }
    return std::move(diags_);
  }

 private:
  struct Symbol {
    Type type;
  };

  void pushScope() { scopes_.emplace_back(); }
  void popScope() { scopes_.pop_back(); }

  void error(SourceLocation loc, std::string msg) {
    diags_.push_back(Diagnostic{loc, std::move(msg)});
  }

  void declare(const std::string& name, const Type& t, SourceLocation loc) {
    if (scopes_.back().count(name)) {
      error(loc, "redefinition of '" + name + "'");
      return;
    }
    scopes_.back()[name] = Symbol{t};
  }

  const Symbol* lookup(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
      auto f = it->find(name);
      if (f != it->end()) return &f->second;
    }
    return nullptr;
  }

  void checkBlock(const BlockStmt& block, bool newScope) {
    if (newScope) pushScope();
    for (const auto& s : block.body) checkStmt(*s);
    if (newScope) popScope();
  }

  void checkStmt(const Stmt& s) {
    if (auto* b = dynamic_cast<const BlockStmt*>(&s)) {
      checkBlock(*b, true);
    } else if (auto* v = dynamic_cast<const VarDeclStmt*>(&s)) {
      if (v->type.base == BaseType::Void && !v->type.isPointer) {
        error(v->loc, "variable '" + v->name + "' cannot have type void");
      }
      if (v->init) checkExpr(*v->init);
      declare(v->name, v->type, v->loc);
    } else if (auto* a = dynamic_cast<const AssignStmt*>(&s)) {
      checkExpr(*a->target);
      checkExpr(*a->value);
      if (!isLvalue(*a->target)) {
        error(a->loc, "left-hand side of assignment is not assignable");
      }
    } else if (auto* es = dynamic_cast<const ExprStmt*>(&s)) {
      checkExpr(*es->expr);
    } else if (auto* i = dynamic_cast<const IfStmt*>(&s)) {
      checkExpr(*i->cond);
      checkStmt(*i->thenBranch);
      if (i->elseBranch) checkStmt(*i->elseBranch);
    } else if (auto* f = dynamic_cast<const ForStmt*>(&s)) {
      pushScope();
      if (f->init) checkStmt(*f->init);
      if (f->cond) checkExpr(*f->cond);
      if (f->step) checkStmt(*f->step);
      checkStmt(*f->body);
      popScope();
    } else if (auto* r = dynamic_cast<const ReturnStmt*>(&s)) {
      if (r->value) checkExpr(*r->value);
    }
  }

  bool isLvalue(const Expr& e) const {
    if (dynamic_cast<const VarRef*>(&e)) return true;
    if (dynamic_cast<const IndexExpr*>(&e)) return true;
    return false;
  }

  void checkExpr(const Expr& e) {
    if (dynamic_cast<const IntLit*>(&e) || dynamic_cast<const FloatLit*>(&e) ||
        dynamic_cast<const BoolLit*>(&e)) {
      return;
    }
    if (auto* v = dynamic_cast<const VarRef*>(&e)) {
      if (!lookup(v->name)) {
        error(v->loc, "use of undeclared identifier '" + v->name + "'");
      }
    } else if (auto* idx = dynamic_cast<const IndexExpr*>(&e)) {
      checkExpr(*idx->base);
      checkExpr(*idx->index);
    } else if (auto* u = dynamic_cast<const UnaryExpr*>(&e)) {
      checkExpr(*u->operand);
    } else if (auto* bin = dynamic_cast<const BinaryExpr*>(&e)) {
      checkExpr(*bin->lhs);
      checkExpr(*bin->rhs);
    } else if (auto* c = dynamic_cast<const CallExpr*>(&e)) {
      if (!builtins().count(c->callee)) {
        error(c->loc, "unknown function '" + c->callee + "'");
      } else {
        checkBuiltinCall(*c);
      }
      for (const auto& a : c->args) checkExpr(*a);
    }
  }

  void checkBuiltinCall(const CallExpr& c) {
    if (c.callee == "sync") {
      if (!c.args.empty()) error(c.loc, "sync() takes no arguments");
      return;
    }
    if (c.args.size() != 1) {
      error(c.loc, c.callee + "() takes exactly one dimension argument");
      return;
    }
    auto* lit = dynamic_cast<const IntLit*>(c.args[0].get());
    if (!lit || lit->value < 0 || lit->value > 2) {
      error(c.loc, c.callee + "() dimension must be a literal 0, 1 or 2");
    }
  }

  std::vector<std::unordered_map<std::string, Symbol>> scopes_;
  std::vector<Diagnostic> diags_;
};

}  // namespace

std::vector<Diagnostic> checkProgram(const Program& program) {
  Checker checker;
  return checker.run(program);
}

}  // namespace ucc