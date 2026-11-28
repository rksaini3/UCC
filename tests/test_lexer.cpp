#include "test_util.hpp"
#include "ucc/lexer.hpp"

using ucc::Lexer;
using ucc::TokenKind;

UCC_TEST(lexer_keywords_and_identifiers) {
  Lexer lx("kernel void foo int bar");
  auto toks = lx.tokenize();
  ucc_test::check(toks[0].kind == TokenKind::KwKernel, "kernel keyword");
  ucc_test::check(toks[1].kind == TokenKind::KwVoid, "void keyword");
  ucc_test::check(toks[2].kind == TokenKind::Identifier && toks[2].text == "foo", "identifier foo");
  ucc_test::check(toks[3].kind == TokenKind::KwInt, "int keyword");
  ucc_test::check(toks.back().kind == TokenKind::EndOfFile, "EOF at end");
}

UCC_TEST(lexer_numbers) {
  Lexer lx("42 3.14 2.0f");
  auto toks = lx.tokenize();
  ucc_test::check(toks[0].kind == TokenKind::IntLiteral && toks[0].text == "42", "int 42");
  ucc_test::check(toks[1].kind == TokenKind::FloatLiteral && toks[1].text == "3.14", "float 3.14");
  ucc_test::check(toks[2].kind == TokenKind::FloatLiteral && toks[2].text == "2.0f", "float 2.0f");
}

UCC_TEST(lexer_compound_operators) {
  Lexer lx("<= >= == != && || += -= *=");
  auto toks = lx.tokenize();
  ucc_test::check(toks[0].kind == TokenKind::LessEq, "<=");
  ucc_test::check(toks[1].kind == TokenKind::GreaterEq, ">=");
  ucc_test::check(toks[2].kind == TokenKind::EqEq, "==");
  ucc_test::check(toks[3].kind == TokenKind::NotEq, "!=");
  ucc_test::check(toks[4].kind == TokenKind::AndAnd, "&&");
  ucc_test::check(toks[5].kind == TokenKind::OrOr, "||");
  ucc_test::check(toks[6].kind == TokenKind::PlusAssign, "+=");
  ucc_test::check(toks[7].kind == TokenKind::MinusAssign, "-=");
  ucc_test::check(toks[8].kind == TokenKind::StarAssign, "*=");
}

UCC_TEST(lexer_skips_comments) {
  Lexer lx("a // line comment\n b /* block */ c");
  auto toks = lx.tokenize();
  ucc_test::check(toks[0].text == "a", "a");
  ucc_test::check(toks[1].text == "b", "b");
  ucc_test::check(toks[2].text == "c", "c");
}

UCC_TEST(lexer_tracks_lines) {
  Lexer lx("a\nb");
  auto toks = lx.tokenize();
  ucc_test::check(toks[0].loc.line == 1, "a on line 1");
  ucc_test::check(toks[1].loc.line == 2, "b on line 2");
}