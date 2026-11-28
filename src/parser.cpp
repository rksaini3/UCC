#include "ucc/parser.hpp"

#include <cstdlib>

namespace ucc {

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

const Token& Parser::peek(std::size_t offset) const {
  std::size_t p = pos_ + offset;
  if (p >= tokens_.size()) return tokens_.back();
  return tokens_[p];
}

const Token& Parser::previous() const { return tokens_[pos_ - 1]; }

bool Parser::check(TokenKind kind) const { return peek().kind == kind; }

bool Parser::atEnd() const { return peek().kind == TokenKind::EndOfFile; }

bool Parser::match(TokenKind kind) {
  if (!check(kind)) return false;
  ++pos_;
  return true;
}

const Token& Parser::expect(TokenKind kind, const char* what) {
  if (!check(kind)) {
    throw CompileError(std::string("expected ") + what + ", got " +
                           tokenKindName(peek().kind) + " '" + peek().text + "'",
                       peek().loc);
  }
  return tokens_[pos_++];
}

Program Parser::parseProgram() {
  Program program;
  while (!atEnd()) {
    program.kernels.push_back(parseKernel());
  }
  return program;
}

bool Parser::isTypeStart() const {
  switch (peek().kind) {
    case TokenKind::KwInt:
    case TokenKind::KwFloat:
    case TokenKind::KwBool:
    case TokenKind::KwVoid:
      return true;
    default:
      return false;
  }
}

Type Parser::parseType() {
  Type t;
  switch (peek().kind) {
    case TokenKind::KwInt: t.base = BaseType::Int; break;
    case TokenKind::KwFloat: t.base = BaseType::Float; break;
    case TokenKind::KwBool: t.base = BaseType::Bool; break;
    case TokenKind::KwVoid: t.base = BaseType::Void; break;
    default:
      throw CompileError("expected a type", peek().loc);
  }
  ++pos_;
  if (match(TokenKind::Star)) t.isPointer = true;
  return t;
}

KernelDecl Parser::parseKernel() {
  expect(TokenKind::KwKernel, "'kernel'");
  KernelDecl k;
  k.loc = previous().loc;

  // Return type must be void for kernels.
  Type ret = parseType();
  if (ret.base != BaseType::Void || ret.isPointer) {
    throw CompileError("kernel must return 'void'", previous().loc);
  }

  k.name = expect(TokenKind::Identifier, "kernel name").text;
  expect(TokenKind::LParen, "'('");
  if (!check(TokenKind::RParen)) {
    do {
      Param p;
      p.type = parseType();
      p.name = expect(TokenKind::Identifier, "parameter name").text;
      k.params.push_back(std::move(p));
    } while (match(TokenKind::Comma));
  }
  expect(TokenKind::RParen, "')'");
  k.body = parseBlock();
  return k;
}

std::unique_ptr<BlockStmt> Parser::parseBlock() {
  auto block = std::make_unique<BlockStmt>();
  block->loc = peek().loc;
  expect(TokenKind::LBrace, "'{'");
  while (!check(TokenKind::RBrace) && !atEnd()) {
    block->body.push_back(parseStatement());
  }
  expect(TokenKind::RBrace, "'}'");
  return block;
}

StmtPtr Parser::parseStatement() {
  if (check(TokenKind::LBrace)) return parseBlock();
  if (check(TokenKind::KwIf)) return parseIf();
  if (check(TokenKind::KwFor)) return parseFor();
  if (check(TokenKind::KwReturn)) return parseReturn();
  if (isTypeStart()) return parseVarDecl();
  return parseAssignOrExprStmt();
}

StmtPtr Parser::parseIf() {
  auto s = std::make_unique<IfStmt>();
  s->loc = peek().loc;
  expect(TokenKind::KwIf, "'if'");
  expect(TokenKind::LParen, "'('");
  s->cond = parseExpression();
  expect(TokenKind::RParen, "')'");
  s->thenBranch = parseStatement();
  if (match(TokenKind::KwElse)) {
    s->elseBranch = parseStatement();
  }
  return s;
}

StmtPtr Parser::parseFor() {
  auto s = std::make_unique<ForStmt>();
  s->loc = peek().loc;
  expect(TokenKind::KwFor, "'for'");
  expect(TokenKind::LParen, "'('");
  if (!check(TokenKind::Semicolon)) {
    s->init = isTypeStart() ? parseVarDecl() : parseAssignOrExprStmt();
  } else {
    expect(TokenKind::Semicolon, "';'");
  }
  if (!check(TokenKind::Semicolon)) s->cond = parseExpression();
  expect(TokenKind::Semicolon, "';'");
  if (!check(TokenKind::RParen)) {
    s->step = parseAssignOrExprStmt(false);
  }
  expect(TokenKind::RParen, "')'");
  s->body = parseStatement();
  return s;
}

StmtPtr Parser::parseReturn() {
  auto s = std::make_unique<ReturnStmt>();
  s->loc = peek().loc;
  expect(TokenKind::KwReturn, "'return'");
  if (!check(TokenKind::Semicolon)) s->value = parseExpression();
  expect(TokenKind::Semicolon, "';'");
  return s;
}

StmtPtr Parser::parseVarDecl() {
  auto s = std::make_unique<VarDeclStmt>();
  s->loc = peek().loc;
  s->type = parseType();
  s->name = expect(TokenKind::Identifier, "variable name").text;
  if (match(TokenKind::Assign)) {
    s->init = parseExpression();
  }
  expect(TokenKind::Semicolon, "';'");
  return s;
}

StmtPtr Parser::parseAssignOrExprStmt(bool requireSemi) {
  SourceLocation loc = peek().loc;
  ExprPtr lhs = parseExpression();

  if (check(TokenKind::Assign) || check(TokenKind::PlusAssign) ||
      check(TokenKind::MinusAssign) || check(TokenKind::StarAssign)) {
    auto s = std::make_unique<AssignStmt>();
    s->loc = loc;
    s->target = std::move(lhs);
    s->op = peek().kind;
    ++pos_;
    s->value = parseExpression();
    if (requireSemi) expect(TokenKind::Semicolon, "';'");
    return s;
  }

  auto s = std::make_unique<ExprStmt>();
  s->loc = loc;
  s->expr = std::move(lhs);
  if (requireSemi) expect(TokenKind::Semicolon, "';'");
  return s;
}

// ---------- Expressions (precedence climbing by hand) ----------

ExprPtr Parser::parseExpression() { return parseOr(); }

ExprPtr Parser::parseOr() {
  ExprPtr lhs = parseAnd();
  while (check(TokenKind::OrOr)) {
    auto b = std::make_unique<BinaryExpr>();
    b->loc = peek().loc;
    b->op = peek().kind;
    ++pos_;
    b->lhs = std::move(lhs);
    b->rhs = parseAnd();
    lhs = std::move(b);
  }
  return lhs;
}

ExprPtr Parser::parseAnd() {
  ExprPtr lhs = parseEquality();
  while (check(TokenKind::AndAnd)) {
    auto b = std::make_unique<BinaryExpr>();
    b->loc = peek().loc;
    b->op = peek().kind;
    ++pos_;
    b->lhs = std::move(lhs);
    b->rhs = parseEquality();
    lhs = std::move(b);
  }
  return lhs;
}

ExprPtr Parser::parseEquality() {
  ExprPtr lhs = parseComparison();
  while (check(TokenKind::EqEq) || check(TokenKind::NotEq)) {
    auto b = std::make_unique<BinaryExpr>();
    b->loc = peek().loc;
    b->op = peek().kind;
    ++pos_;
    b->lhs = std::move(lhs);
    b->rhs = parseComparison();
    lhs = std::move(b);
  }
  return lhs;
}

ExprPtr Parser::parseComparison() {
  ExprPtr lhs = parseAdditive();
  while (check(TokenKind::Less) || check(TokenKind::LessEq) ||
         check(TokenKind::Greater) || check(TokenKind::GreaterEq)) {
    auto b = std::make_unique<BinaryExpr>();
    b->loc = peek().loc;
    b->op = peek().kind;
    ++pos_;
    b->lhs = std::move(lhs);
    b->rhs = parseAdditive();
    lhs = std::move(b);
  }
  return lhs;
}

ExprPtr Parser::parseAdditive() {
  ExprPtr lhs = parseMultiplicative();
  while (check(TokenKind::Plus) || check(TokenKind::Minus)) {
    auto b = std::make_unique<BinaryExpr>();
    b->loc = peek().loc;
    b->op = peek().kind;
    ++pos_;
    b->lhs = std::move(lhs);
    b->rhs = parseMultiplicative();
    lhs = std::move(b);
  }
  return lhs;
}

ExprPtr Parser::parseMultiplicative() {
  ExprPtr lhs = parseUnary();
  while (check(TokenKind::Star) || check(TokenKind::Slash) || check(TokenKind::Percent)) {
    auto b = std::make_unique<BinaryExpr>();
    b->loc = peek().loc;
    b->op = peek().kind;
    ++pos_;
    b->lhs = std::move(lhs);
    b->rhs = parseUnary();
    lhs = std::move(b);
  }
  return lhs;
}

ExprPtr Parser::parseUnary() {
  if (check(TokenKind::Minus) || check(TokenKind::Not)) {
    auto u = std::make_unique<UnaryExpr>();
    u->loc = peek().loc;
    u->op = peek().kind;
    ++pos_;
    u->operand = parseUnary();
    return u;
  }
  return parsePostfix();
}

ExprPtr Parser::parsePostfix() {
  ExprPtr expr = parsePrimary();
  while (check(TokenKind::LBracket)) {
    auto idx = std::make_unique<IndexExpr>();
    idx->loc = peek().loc;
    ++pos_;
    idx->base = std::move(expr);
    idx->index = parseExpression();
    expect(TokenKind::RBracket, "']'");
    expr = std::move(idx);
  }
  return expr;
}

ExprPtr Parser::parsePrimary() {
  const Token& tok = peek();
  switch (tok.kind) {
    case TokenKind::IntLiteral: {
      auto n = std::make_unique<IntLit>();
      n->loc = tok.loc;
      n->value = std::strtoll(tok.text.c_str(), nullptr, 10);
      ++pos_;
      return n;
    }
    case TokenKind::FloatLiteral: {
      auto f = std::make_unique<FloatLit>();
      f->loc = tok.loc;
      f->value = std::strtod(tok.text.c_str(), nullptr);
      ++pos_;
      return f;
    }
    case TokenKind::KwTrue:
    case TokenKind::KwFalse: {
      auto b = std::make_unique<BoolLit>();
      b->loc = tok.loc;
      b->value = tok.kind == TokenKind::KwTrue;
      ++pos_;
      return b;
    }
    case TokenKind::Identifier: {
      SourceLocation loc = tok.loc;
      std::string name = tok.text;
      ++pos_;
      if (match(TokenKind::LParen)) {
        auto c = std::make_unique<CallExpr>();
        c->loc = loc;
        c->callee = name;
        if (!check(TokenKind::RParen)) {
          do {
            c->args.push_back(parseExpression());
          } while (match(TokenKind::Comma));
        }
        expect(TokenKind::RParen, "')'");
        return c;
      }
      auto v = std::make_unique<VarRef>();
      v->loc = loc;
      v->name = std::move(name);
      return v;
    }
    case TokenKind::LParen: {
      ++pos_;
      ExprPtr inner = parseExpression();
      expect(TokenKind::RParen, "')'");
      return inner;
    }
    default:
      throw CompileError("expected an expression, got " +
                             std::string(tokenKindName(tok.kind)) + " '" + tok.text + "'",
                         tok.loc);
  }
}

}  // namespace ucc