#include "ucc/codegen_common.hpp"

#include <sstream>

#include "ucc/tokens.hpp"

namespace ucc {

namespace {

void indent(std::ostream& out, int depth) {
  for (int i = 0; i < depth; ++i) out << "  ";
}

const char* opText(TokenKind k) {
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

// Maps ucc built-ins to a target expression. Dimension must be a literal 0..2.
std::string builtinExpr(const CallExpr& c, BuiltinStyle style) {
  if (c.callee == "sync") return style == BuiltinStyle::Cpu ? "(void)0" : "__syncthreads()";
  std::string dim = "0";
  if (!c.args.empty()) {
    if (auto* lit = dynamic_cast<const IntLit*>(c.args[0].get())) {
      dim = std::to_string(lit->value);
    }
  }
  static const char* axes[] = {"x", "y", "z"};
  std::string axis = axes[(dim == "1") ? 1 : (dim == "2") ? 2 : 0];

  if (style == BuiltinStyle::Cpu) {
    if (c.callee == "global_id" || c.callee == "thread_id") return "ucc_gid";
    if (c.callee == "block_size") return "ucc_count";
    if (c.callee == "block_id") return "0";
    return "0";
  }
  if (c.callee == "global_id") {
    return "(blockIdx." + axis + " * blockDim." + axis + " + threadIdx." + axis + ")";
  }
  if (c.callee == "thread_id") return "threadIdx." + axis;
  if (c.callee == "block_id") return "blockIdx." + axis;
  if (c.callee == "block_size") return "blockDim." + axis;
  return "0";
}

std::string exprToString(const Expr* e, BuiltinStyle style);

std::string exprToString(const Expr* e, BuiltinStyle style) {
  if (!e) return "";
  if (auto* n = dynamic_cast<const IntLit*>(e)) return std::to_string(n->value);
  if (auto* f = dynamic_cast<const FloatLit*>(e)) {
    std::ostringstream os;
    os.precision(9);
    os << f->value;
    std::string s = os.str();
    if (s.find_first_of(".eE") == std::string::npos) s += ".0";
    return s + "f";
  }
  if (auto* b = dynamic_cast<const BoolLit*>(e)) return b->value ? "true" : "false";
  if (auto* v = dynamic_cast<const VarRef*>(e)) return v->name;
  if (auto* idx = dynamic_cast<const IndexExpr*>(e)) {
    return exprToString(idx->base.get(), style) + "[" +
           exprToString(idx->index.get(), style) + "]";
  }
  if (auto* u = dynamic_cast<const UnaryExpr*>(e)) {
    return std::string("(") + opText(u->op) + exprToString(u->operand.get(), style) + ")";
  }
  if (auto* bin = dynamic_cast<const BinaryExpr*>(e)) {
    return "(" + exprToString(bin->lhs.get(), style) + " " + opText(bin->op) + " " +
           exprToString(bin->rhs.get(), style) + ")";
  }
  if (auto* c = dynamic_cast<const CallExpr*>(e)) {
    bool isBuiltin = c->callee == "global_id" || c->callee == "thread_id" ||
                     c->callee == "block_id" || c->callee == "block_size" ||
                     c->callee == "sync";
    if (isBuiltin) return builtinExpr(*c, style);
    std::string s = c->callee + "(";
    for (std::size_t i = 0; i < c->args.size(); ++i) {
      if (i) s += ", ";
      s += exprToString(c->args[i].get(), style);
    }
    return s + ")";
  }
  return "";
}

void emitStmt(std::ostream& out, const Stmt& s, BuiltinStyle style, int depth);

void emitStmtInline(std::ostream& out, const Stmt& s, BuiltinStyle style, int depth) {
  // Used for for-loop init/step, which must stay on one line without ';'.
  if (auto* v = dynamic_cast<const VarDeclStmt*>(&s)) {
    out << cType(v->type) << " " << v->name;
    if (v->init) out << " = " << exprToString(v->init.get(), style);
  } else if (auto* a = dynamic_cast<const AssignStmt*>(&s)) {
    out << exprToString(a->target.get(), style) << " " << opText(a->op) << " "
        << exprToString(a->value.get(), style);
  } else if (auto* es = dynamic_cast<const ExprStmt*>(&s)) {
    out << exprToString(es->expr.get(), style);
  }
  (void)depth;
}

void emitStmt(std::ostream& out, const Stmt& s, BuiltinStyle style, int depth) {
  if (auto* b = dynamic_cast<const BlockStmt*>(&s)) {
    indent(out, depth);
    out << "{\n";
    for (const auto& st : b->body) emitStmt(out, *st, style, depth + 1);
    indent(out, depth);
    out << "}\n";
  } else if (auto* v = dynamic_cast<const VarDeclStmt*>(&s)) {
    indent(out, depth);
    emitStmtInline(out, *v, style, depth);
    out << ";\n";
  } else if (auto* a = dynamic_cast<const AssignStmt*>(&s)) {
    indent(out, depth);
    emitStmtInline(out, *a, style, depth);
    out << ";\n";
  } else if (auto* es = dynamic_cast<const ExprStmt*>(&s)) {
    indent(out, depth);
    emitStmtInline(out, *es, style, depth);
    out << ";\n";
  } else if (auto* i = dynamic_cast<const IfStmt*>(&s)) {
    indent(out, depth);
    out << "if (" << exprToString(i->cond.get(), style) << ")\n";
    emitStmt(out, *i->thenBranch, style, depth);
    if (i->elseBranch) {
      indent(out, depth);
      out << "else\n";
      emitStmt(out, *i->elseBranch, style, depth);
    }
  } else if (auto* f = dynamic_cast<const ForStmt*>(&s)) {
    indent(out, depth);
    out << "for (";
    if (f->init) emitStmtInline(out, *f->init, style, depth);
    out << "; ";
    if (f->cond) out << exprToString(f->cond.get(), style);
    out << "; ";
    if (f->step) emitStmtInline(out, *f->step, style, depth);
    out << ")\n";
    emitStmt(out, *f->body, style, depth);
  } else if (auto* r = dynamic_cast<const ReturnStmt*>(&s)) {
    indent(out, depth);
    out << "return";
    if (r->value) out << " " << exprToString(r->value.get(), style);
    out << ";\n";
  }
}

}  // namespace

std::string cType(const Type& t) {
  std::string base;
  switch (t.base) {
    case BaseType::Void: base = "void"; break;
    case BaseType::Int: base = "int"; break;
    case BaseType::Float: base = "float"; break;
    case BaseType::Bool: base = "bool"; break;
  }
  return t.isPointer ? base + "*" : base;
}

void emitBody(std::ostream& out, const BlockStmt& body, BuiltinStyle style, int depth) {
  out << "\n";
  emitStmt(out, body, style, depth);
}

}  // namespace ucc