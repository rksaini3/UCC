#pragma once

#include <string>
#include <vector>

#include "ucc/tokens.hpp"

namespace ucc {

class Lexer {
 public:
  explicit Lexer(std::string source);

  // Tokenize the entire input. Ends with an EndOfFile token.
  std::vector<Token> tokenize();

 private:
  char peek(std::size_t offset = 0) const;
  char advance();
  bool match(char expected);
  void skipWhitespaceAndComments();
  Token makeToken(TokenKind kind, std::string text, SourceLocation loc) const;
  Token lexIdentifierOrKeyword();
  Token lexNumber();

  std::string src_;
  std::size_t pos_ = 0;
  int line_ = 1;
  int column_ = 1;
};

}  // namespace ucc