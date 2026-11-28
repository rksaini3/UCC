#pragma once

#include <string>

namespace ucc {

enum class TokenKind {
  // Literals and identifiers
  Identifier,
  IntLiteral,
  FloatLiteral,

  // Keywords
  KwKernel,
  KwInt,
  KwFloat,
  KwBool,
  KwVoid,
  KwIf,
  KwElse,
  KwFor,
  KwReturn,
  KwTrue,
  KwFalse,

  // Punctuation
  LParen,
  RParen,
  LBrace,
  RBrace,
  LBracket,
  RBracket,
  Comma,
  Semicolon,
  Star,

  // Operators
  Plus,
  Minus,
  Slash,
  Percent,
  Assign,
  PlusAssign,
  MinusAssign,
  StarAssign,
  EqEq,
  NotEq,
  Less,
  LessEq,
  Greater,
  GreaterEq,
  AndAnd,
  OrOr,
  Not,

  EndOfFile,
  Invalid,
};

struct SourceLocation {
  int line = 1;
  int column = 1;
};

struct Token {
  TokenKind kind = TokenKind::Invalid;
  std::string text;
  SourceLocation loc;
};

const char* tokenKindName(TokenKind kind);

}  // namespace ucc