#pragma once

#include <stdexcept>
#include <string>
#include <vector>

#include "ucc/ast.hpp"
#include "ucc/tokens.hpp"

namespace ucc {

struct CompileError : std::runtime_error {
  SourceLocation loc;
  CompileError(const std::string& msg, SourceLocation l)
      : std::runtime_error(msg), loc(l) {}
};

class Parser {
 public:
  explicit Parser(std::vector<Token> tokens);

  Program parseProgram();

 private:
  const Token& peek(std::size_t offset = 0) const;
  const Token& previous() const;
  bool check(TokenKind kind) const;
  bool match(TokenKind kind);
  const Token& expect(TokenKind kind, const char* what);
  bool atEnd() const;

  KernelDecl parseKernel();
  Type parseType();
  bool isTypeStart() const;

  StmtPtr parseStatement();
  std::unique_ptr<BlockStmt> parseBlock();
  StmtPtr parseIf();
  StmtPtr parseFor();
  StmtPtr parseReturn();
  StmtPtr parseVarDecl();
  StmtPtr parseAssignOrExprStmt(bool requireSemi = true);

  ExprPtr parseExpression();
  ExprPtr parseOr();
  ExprPtr parseAnd();
  ExprPtr parseEquality();
  ExprPtr parseComparison();
  ExprPtr parseAdditive();
  ExprPtr parseMultiplicative();
  ExprPtr parseUnary();
  ExprPtr parsePostfix();
  ExprPtr parsePrimary();

  std::vector<Token> tokens_;
  std::size_t pos_ = 0;
};

}  // namespace ucc