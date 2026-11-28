#include <fstream>
#include <stdexcept>
#include <iostream>
#include <sstream>
#include <string>

#include "ucc/ast.hpp"
#include "ucc/backend.hpp"
#include "ucc/lexer.hpp"
#include "ucc/parser.hpp"
#include "ucc/semantic.hpp"

namespace {

void printUsage(const char* prog) {
  std::cerr << "Usage: " << prog
            << " <input.ucu> [--backend cuda|hip|cpu] [-o <file>] [--dump-ast]\n";
}

std::string readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot open input file: " + path);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

}  // namespace

int main(int argc, char** argv) {
  std::string input;
  std::string output;
  std::string backendName = "cpu";
  bool dumpAst = false;

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--backend" && i + 1 < argc) {
      backendName = argv[++i];
    } else if (arg == "-o" && i + 1 < argc) {
      output = argv[++i];
    } else if (arg == "--dump-ast") {
      dumpAst = true;
    } else if (arg == "-h" || arg == "--help") {
      printUsage(argv[0]);
      return 0;
    } else if (!arg.empty() && arg[0] == '-') {
      std::cerr << "unknown option: " << arg << "\n";
      printUsage(argv[0]);
      return 2;
    } else {
      input = arg;
    }
  }

  if (input.empty()) {
    printUsage(argv[0]);
    return 2;
  }

  try {
    ucc::Backend backend = ucc::parseBackend(backendName);
    std::string source = readFile(input);

    ucc::Lexer lexer(source);
    ucc::Parser parser(lexer.tokenize());
    ucc::Program program = parser.parseProgram();

    if (dumpAst) {
      std::cout << ucc::dumpProgram(program);
      return 0;
    }

    auto diags = ucc::checkProgram(program);
    if (!diags.empty()) {
      for (const auto& d : diags) {
        std::cerr << input << ":" << d.loc.line << ":" << d.loc.column
                  << ": error: " << d.message << "\n";
      }
      return 1;
    }

    std::string code = ucc::generateCode(program, backend);

    if (output.empty()) {
      std::cout << code;
    } else {
      std::ofstream out(output, std::ios::binary);
      if (!out) throw std::runtime_error("cannot write output file: " + output);
      out << code;
    }
  } catch (const ucc::CompileError& e) {
    std::cerr << input << ":" << e.loc.line << ":" << e.loc.column
              << ": error: " << e.what() << "\n";
    return 1;
  } catch (const std::exception& e) {
    std::cerr << "error: " << e.what() << "\n";
    return 1;
  }
  return 0;
}