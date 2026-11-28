# ucc language reference (v0.1)

## Kernels

A kernel is a `void` function marked with `kernel`. It runs once per logical thread.

```
kernel void name(type param, ...) { ... }
```

## Types

| Type    | Meaning                 |
|---------|-------------------------|
| `int`   | 32-bit signed integer (C `int`)   |
| `float` | single precision float  |
| `bool`  | boolean                 |
| `T*`    | pointer to device memory|

## Built-in functions

| Function          | CUDA            | HIP             | CPU               |
|-------------------|-----------------|-----------------|-------------------|
| `global_id(d)`    | global index    | global index    | loop index        |
| `thread_id(d)`    | `threadIdx.*`   | `threadIdx.*`   | loop index        |
| `block_id(d)`     | `blockIdx.*`    | `blockIdx.*`    | `0`               |
| `block_size(d)`   | `blockDim.*`    | `blockDim.*`    | total count       |
| `sync()`          | `__syncthreads` | `__syncthreads` | no-op (single loop)|

`d` must be a literal `0`, `1`, or `2`.

## Statements

- Variable declarations: `int i = 0;`
- Assignment: `=`, `+=`, `-=`, `*=`
- `if` / `else`
- `for (init; cond; step) body`
- `return;`

## Operators

Arithmetic: `+ - * / %`, unary `-`
Comparison: `== != < <= > >=`
Logic: `&& || !`
Indexing: `p[i]`

## Not yet supported

- Shared memory declarations
- Atomics
- Structs and user-defined functions
- Multi-dimensional launch configuration