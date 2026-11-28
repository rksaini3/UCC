#include "ucc/lexer.hpp"

#include <cctype>
#include <unordered_map>

namespace ucc {

namespace {

const std::unordered_map<std::string, TokenKind>& keywords() {
  static const std::unordered_map<std::string, TokenKind> table = {
      {"kernel", TokenKind::KwKernel}, {"int", TokenKind::KwInt},
      {"float", TokenKind::KwFloat},   {"bool", TokenKind::KwBool},
      {"void", TokenKind::KwVoid},     {"if", TokenKind::KwIf},
      {"else", TokenKind::KwElse},     {"for", TokenKind::KwFor},
      {"return", TokenKind::KwReturn}, {"true", TokenKind::KwTrue},
      {"false", TokenKind::KwFalse},
  };
  return table;
}

}  // namespace

Lexer::Lexer(std::string source) : src_(std::move(source)) {}

char Lexer::peek(std::size_t offset) const {
  std::size_t p = pos_ + offset;
  return p < src_.size() ? src_[p] : '\0';
}

char Lexer::advance() {
  char c = src_[pos_++];
  if (c == '\n') {
    ++line_;
    column_ = 1;
  } else {
    ++column_;
  }
  return c;
}

bool Lexer::match(char expected) {
  if (peek() != expected) return false;
  advance();
  return true;
}

void Lexer::skipWhitespaceAndComments() {
  while (pos_ < src_.size()) {
    char c = peek();
    if (std::isspace(static_cast<unsigned char>(c))) {
      advance();
    } else if (c == '/' && peek(1) == '/') {
      while (pos_ < src_.size() && peek() != '\n') advance();
    } else if (c == '/' && peek(1) == '*') {
      advance();
      advance();
      while (pos_ < src_.size() && !(peek() == '*' && peek(1) == '/')) advance();
      if (pos_ < src_.size()) {
        advance();
        advance();
      }
    } else {
      break;
    }
  }
}

Token Lexer::makeToken(TokenKind kind, std::string text, SourceLocation loc) const {
  return Token{kind, std::move(text), loc};
}

Token Lexer::lexIdentifierOrKeyword() {
  SourceLocation loc{line_, column_};
  std::size_t start = pos_;
  while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_') advance();
  std::string text = src_.substr(start, pos_ - start);
  auto it = keywords().find(text);
  TokenKind kind = (it != keywords().end()) ? it->second : TokenKind::Identifier;
  return makeToken(kind, std::move(text), loc);
}

Token Lexer::lexNumber() {
  SourceLocation loc{line_, column_};
  std::size_t start = pos_;
  bool isFloat = false;
  while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
  if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
    isFloat = true;
    advance();
    while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
  }
  if (peek() == 'f' || peek() == 'F') {
    isFloat = true;
    advance();
  }
  std::string text = src_.substr(start, pos_ - start);
  return makeToken(isFloat ? TokenKind::FloatLiteral : TokenKind::IntLiteral,
                   std::move(text), loc);
}

std::vector<Token> Lexer::tokenize() {
  std::vector<Token> out;
  while (true) {
    skipWhitespaceAndComments();
    if (pos_ >= src_.size()) break;

    SourceLocation loc{line_, column_};
    char c = peek();

    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
      out.push_back(lexIdentifierOrKeyword());
      continue;
    }
    if (std::isdigit(static_cast<unsigned char>(c))) {
      out.push_back(lexNumber());
      continue;
    }

    advance();
    switch (c) {
      case '(': out.push_back(makeToken(TokenKind::LParen, "(", loc)); break;
      case ')': out.push_back(makeToken(TokenKind::RParen, ")", loc)); break;
      case '{': out.push_back(makeToken(TokenKind::LBrace, "{", loc)); break;
      case '}': out.push_back(makeToken(TokenKind::RBrace, "}", loc)); break;
      case '[': out.push_back(makeToken(TokenKind::LBracket, "[", loc)); break;
      case ']': out.push_back(makeToken(TokenKind::RBracket, "]", loc)); break;
      case ',': out.push_back(makeToken(TokenKind::Comma, ",", loc)); break;
      case ';': out.push_back(makeToken(TokenKind::Semicolon, ";", loc)); break;
      case '%': out.push_back(makeToken(TokenKind::Percent, "%", loc)); break;
      case '/': out.push_back(makeToken(TokenKind::Slash, "/", loc)); break;
      case '+':
        out.push_back(match('=') ? makeToken(TokenKind::PlusAssign, "+=", loc)
                                 : makeToken(TokenKind::Plus, "+", loc));
        break;
      case '-':
        out.push_back(match('=') ? makeToken(TokenKind::MinusAssign, "-=", loc)
                                 : makeToken(TokenKind::Minus, "-", loc));
        break;
      case '*':
        out.push_back(match('=') ? makeToken(TokenKind::StarAssign, "*=", loc)
                                 : makeToken(TokenKind::Star, "*", loc));
        break;
      case '=':
        out.push_back(match('=') ? makeToken(TokenKind::EqEq, "==", loc)
                                 : makeToken(TokenKind::Assign, "=", loc));
        break;
      case '!':
        out.push_back(match('=') ? makeToken(TokenKind::NotEq, "!=", loc)
                                 : makeToken(TokenKind::Not, "!", loc));
        break;
      case '<':
        out.push_back(match('=') ? makeToken(TokenKind::LessEq, "<=", loc)
                                 : makeToken(TokenKind::Less, "<", loc));
        break;
      case '>':
        out.push_back(match('=') ? makeToken(TokenKind::GreaterEq, ">=", loc)
                                 : makeToken(TokenKind::Greater, ">", loc));
        break;
      case '&':
        if (match('&')) {
          out.push_back(makeToken(TokenKind::AndAnd, "&&", loc));
        } else {
          out.push_back(makeToken(TokenKind::Invalid, "&", loc));
        }
        break;
      case '|':
        if (match('|')) {
          out.push_back(makeToken(TokenKind::OrOr, "||", loc));
        } else {
          out.push_back(makeToken(TokenKind::Invalid, "|", loc));
        }
        break;
      default:
        out.push_back(makeToken(TokenKind::Invalid, std::string(1, c), loc));
        break;
    }
  }
  out.push_back(makeToken(TokenKind::EndOfFile, "", SourceLocation{line_, column_}));
  return out;
}

}  // namespace ucc