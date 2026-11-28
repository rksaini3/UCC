#include "ucc/ast.hpp"

#include <sstream>

#include "ucc/tokens.hpp"

namespace ucc {
namespace {
// Plain operator text for the AST dump (no quotes).
const char* opSymbol(TokenKind k) {
  switch (k) {
    case TokenKind::Plus: return "+";
    case TokenKind::Minus: return "-";
    case TokenKind::Star: return "*";
    case TokenKind::Slash: return "/";
    case TokenKind::Percent: return "%";
    case TokenKind::EqEq: return "==";
    case TokenKind::NotEq: return "!=";
    case TokenKind::Less: return "<";
    case TokenKind::LessEq: return "<=";
    case TokenKind::Greater: return ">";
    case TokenKind::GreaterEq: return ">=";
    case TokenKind::AndAnd: return "&&";
    case TokenKind::OrOr: return "||";
    case TokenKind::Not: return "!";
    case TokenKind::Assign: return "=";
    case TokenKind::PlusAssign: return "+=";
    case TokenKind::MinusAssign: return "-=";
    case TokenKind::StarAssign: return "*=";
    default: return "?";
  }
}
}  // namespace
}  // namespace ucc

namespace ucc {

std::string Type::toString() const {
  std::string base;
  switch (this->base) {
    case BaseType::Void: base = "void"; break;
    case BaseType::Int: base = "int"; break;
    case BaseType::Float: base = "float"; break;
    case BaseType::Bool: base = "bool"; break;
  }
  return isPointer ? base + "*" : base;
}

namespace {

class AstPrinter {
 public:
  std::string result() const { return out_.str(); }

  void printProgram(const Program& p) {
    for (const auto& k : p.kernels) {
      out_ << "Kernel " << k.name << "(";
      for (std::size_t i = 0; i < k.params.size(); ++i) {
        if (i) out_ << ", ";
        out_ << k.params[i].type.toString() << " " << k.params[i].name;
      }
      out_ << ")\n";
      printStmt(*k.body, 1);
    }
  }

 private:
  void indent(int depth) {
    for (int i = 0; i < depth; ++i) out_ << "  ";
  }

  void printExpr(const Expr* e) {
    if (!e) {
      out_ << "<null>";
      return;
    }
    if (auto* n = dynamic_cast<const IntLit*>(e)) {
      out_ << n->value;
    } else if (auto* f = dynamic_cast<const FloatLit*>(e)) {
      out_ << f->value;
    } else if (auto* b = dynamic_cast<const BoolLit*>(e)) {
      out_ << (b->value ? "true" : "false");
    } else if (auto* v = dynamic_cast<const VarRef*>(e)) {
      out_ << v->name;
    } else if (auto* idx = dynamic_cast<const IndexExpr*>(e)) {
      printExpr(idx->base.get());
      out_ << "[";
      printExpr(idx->index.get());
      out_ << "]";
    } else if (auto* u = dynamic_cast<const UnaryExpr*>(e)) {
      out_ << "(" << opSymbol(u->op) << " ";
      printExpr(u->operand.get());
      out_ << ")";
    } else if (auto* bin = dynamic_cast<const BinaryExpr*>(e)) {
      out_ << "(";
      printExpr(bin->lhs.get());
      out_ << " " << opSymbol(bin->op) << " ";
      printExpr(bin->rhs.get());
      out_ << ")";
    } else if (auto* c = dynamic_cast<const CallExpr*>(e)) {
      out_ << c->callee << "(";
      for (std::size_t i = 0; i < c->args.size(); ++i) {
        if (i) out_ << ", ";
        printExpr(c->args[i].get());
      }
      out_ << ")";
    }
  }

  void printStmt(const Stmt& s, int depth) {
    indent(depth);
    if (auto* b = dynamic_cast<const BlockStmt*>(&s)) {
      out_ << "Block\n";
      for (const auto& st : b->body) printStmt(*st, depth + 1);
    } else if (auto* v = dynamic_cast<const VarDeclStmt*>(&s)) {
      out_ << "VarDecl " << v->type.toString() << " " << v->name;
      if (v->init) {
        out_ << " = ";
        printExpr(v->init.get());
      }
      out_ << "\n";
    } else if (auto* a = dynamic_cast<const AssignStmt*>(&s)) {
      printExpr(a->target.get());
      out_ << " " << opSymbol(a->op) << " ";
      printExpr(a->value.get());
      out_ << "\n";
    } else if (auto* es = dynamic_cast<const ExprStmt*>(&s)) {
      printExpr(es->expr.get());
      out_ << "\n";
    } else if (auto* i = dynamic_cast<const IfStmt*>(&s)) {
      out_ << "If ";
      printExpr(i->cond.get());
      out_ << "\n";
      printStmt(*i->thenBranch, depth + 1);
      if (i->elseBranch) {
        indent(depth);
        out_ << "Else\n";
        printStmt(*i->elseBranch, depth + 1);
      }
    } else if (auto* f = dynamic_cast<const ForStmt*>(&s)) {
      out_ << "For\n";
      if (f->init) printStmt(*f->init, depth + 1);
      indent(depth + 1);
      out_ << "cond: ";
      printExpr(f->cond.get());
      out_ << "\n";
      if (f->step) printStmt(*f->step, depth + 1);
      printStmt(*f->body, depth + 1);
    } else if (auto* r = dynamic_cast<const ReturnStmt*>(&s)) {
      out_ << "Return";
      if (r->value) {
        out_ << " ";
        printExpr(r->value.get());
      }
      out_ << "\n";
    }
  }

  std::ostringstream out_;
};

}  // namespace

std::string dumpProgram(const Program& program) {
  AstPrinter printer;
  printer.printProgram(program);
  return printer.result();
}

}  // namespace ucc