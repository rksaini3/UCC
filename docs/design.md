# Design notes

## Goals

1. One source language, several targets (CUDA, HIP, CPU/OpenMP).
2. Small, readable C++17 code with no external dependencies.
3. Errors reported with file, line, and column.

## Components

| Stage     | Files                                   |
|-----------|-----------------------------------------|
| Lexer     | `src/lexer.cpp`, `include/ucc/lexer.hpp`|
| Parser    | `src/parser.cpp` (recursive descent)    |
| AST       | `include/ucc/ast.hpp`, `src/ast.cpp`    |
| Semantic  | `src/semantic.cpp` (scopes, builtins)   |
| Codegen   | `src/codegen_*.cpp`, `codegen_common.cpp`|
| Driver    | `src/main.cpp`                          |

## CPU backend strategy

Each kernel becomes a `<name>_thread(...)` function that handles one logical
thread. A `<name>_launch(...)` wrapper loops over the total count, using
`#pragma omp parallel for` when OpenMP is available.

## Known limitations

- `block_id` is always `0` on CPU; there is no real block concept there yet.
- No constant folding or optimization passes.
- Float literals are printed with 9 significant digits, which is enough to
  round-trip a `float` value. Literals with more precision than `float` are
  rounded.