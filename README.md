# Universal CUDA Compiler

A small, structured compiler that takes a CUDA-like kernel language and emits
code for several GPU/CPU backends:

- **CUDA** (NVIDIA) — emits CUDA C++ (`.cu`)
- **HIP** (AMD) — emits HIP C++ (`.hip.cpp`)
- **CPU** — emits C++ with an OpenMP-parallel launcher; runs without a GPU

## Pipeline

```
source (.ucu) -> Lexer -> Parser -> AST -> Semantic check -> Backend codegen -> output
```

## Language

```cuda
kernel void vec_add(float* a, float* b, float* c, int n) {
    int i = global_id(0);
    if (i < n) {
        c[i] = a[i] + b[i];
    }
}
```

Built-ins: `global_id(d)`, `thread_id(d)`, `block_id(d)`, `block_size(d)`, `sync()`.
Full reference: [docs/language.md](docs/language.md).

## Build

Requirements: CMake >= 3.16 and a C++17 compiler (GCC, Clang, or MSVC).

```bash
make                 # configure + build into build/
make test            # run unit tests (ctest)
make check           # compile all examples to CUDA/HIP/CPU and syntax-check the output
make run-examples    # write generated files into build/
make clean
```

Or with plain CMake:

```bash
cmake -S . -B build && cmake --build build -j
cd build && ctest --output-on-failure
```

Set `-DUCC_BUILD_TESTS=OFF` to skip building the tests.

## Usage

```bash
./build/ucc examples/vec_add.ucu --backend cuda -o vec_add.cu
./build/ucc examples/vec_add.ucu --backend hip  -o vec_add.hip.cpp
./build/ucc examples/vec_add.ucu --backend cpu  -o vec_add.cpp
./build/ucc examples/vec_add.ucu --dump-ast
```

| Flag | Meaning |
|------|---------|
| `--backend {cuda,hip,cpu}` | Target backend (default: `cpu`) |
| `-o <file>` | Output file (default: stdout) |
| `--dump-ast` | Print the AST and exit |

Compile CPU output with OpenMP: `g++ -std=c++17 -fopenmp vec_add.cpp`.

## Project layout

```
include/ucc/   public headers (tokens, lexer, parser, AST, semantic, backend)
src/           compiler implementation and backends
tests/         unit tests (small built-in framework, no dependencies)
examples/      sample .ucu programs
docs/          language reference and design notes
scripts/       check_generated.sh — compiles generated code with available toolchains
.github/       CI workflow
```

## Status

Early stage. Supported: scalar `int`/`float`/`bool`, pointers, arithmetic,
comparisons, logical operators, `if`/`else`, `for`, compound assignment, and
`kernel` functions with a single launch dimension.

Not yet: shared memory, atomics, structs, user functions, multi-dimensional launches.

The generated CUDA/HIP code has been checked for structure, but not run on real
GPUs in this environment. `make check` runs `nvcc`/`hipcc` when they are installed.

## License

Apache 2.0 — see [LICENSE](LICENSE).
