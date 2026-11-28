#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ucc/tokens.hpp"

namespace ucc {

// ---------- Types ----------

enum class BaseType { Void, Int, Float, Bool };

struct Type {
  BaseType base = BaseType::Void;
  bool isPointer = false;

  std::string toString() const;
};

// ---------- Expressions ----------

struct Expr {
  SourceLocation loc;
  virtual ~Expr() = default;
};
using ExprPtr = std::unique_ptr<Expr>;

struct IntLit : Expr {
  long long value = 0;
};

struct FloatLit : Expr {
  double value = 0.0;
};

struct BoolLit : Expr {
  bool value = false;
};

struct VarRef : Expr {
  std::string name;
};

struct IndexExpr : Expr {
  ExprPtr base;
  ExprPtr index;
};

struct UnaryExpr : Expr {
  TokenKind op = TokenKind::Invalid;
  ExprPtr operand;
};

struct BinaryExpr : Expr {
  TokenKind op = TokenKind::Invalid;
  ExprPtr lhs;
  ExprPtr rhs;
};

struct CallExpr : Expr {
  std::string callee;
  std::vector<ExprPtr> args;
};

// ---------- Statements ----------

struct Stmt {
  SourceLocation loc;
  virtual ~Stmt() = default;
};
using StmtPtr = std::unique_ptr<Stmt>;

struct BlockStmt : Stmt {
  std::vector<StmtPtr> body;
};

struct VarDeclStmt : Stmt {
  Type type;
  std::string name;
  ExprPtr init;  // may be null
};

struct AssignStmt : Stmt {
  ExprPtr target;  // VarRef or IndexExpr
  TokenKind op = TokenKind::Assign;
  ExprPtr value;
};

struct ExprStmt : Stmt {
  ExprPtr expr;
};

struct IfStmt : Stmt {
  ExprPtr cond;
  StmtPtr thenBranch;
  StmtPtr elseBranch;  // may be null
};

struct ForStmt : Stmt {
  StmtPtr init;   // may be null
  ExprPtr cond;   // may be null
  StmtPtr step;   // may be null
  StmtPtr body;
};

struct ReturnStmt : Stmt {
  ExprPtr value;  // may be null
};

// ---------- Declarations ----------

struct Param {
  Type type;
  std::string name;
};

struct KernelDecl {
  SourceLocation loc;
  std::string name;
  std::vector<Param> params;
  std::unique_ptr<BlockStmt> body;
};

struct Program {
  std::vector<KernelDecl> kernels;
};

// Pretty-printer used by --dump-ast.
std::string dumpProgram(const Program& program);

}  // namespace ucc