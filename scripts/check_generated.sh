#!/usr/bin/env bash
# Compile every example with ucc and syntax-check the generated code.
# CUDA and HIP checks run only if nvcc / hipcc are installed; the CPU
# output is always checked with g++ (and OpenMP).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
UCC="${UCC:-$ROOT/build/ucc}"
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT

fail=0
for src in "$ROOT"/examples/*.ucu; do
  name="$(basename "$src" .ucu)"
  echo "== $name"

  "$UCC" "$src" --backend cuda -o "$OUT/$name.cu"
  "$UCC" "$src" --backend hip  -o "$OUT/$name.hip.cpp"
  "$UCC" "$src" --backend cpu  -o "$OUT/$name.cpp"

  if command -v nvcc >/dev/null 2>&1; then
    nvcc -c "$OUT/$name.cu" -o "$OUT/$name.cu.o" || fail=1
  else
    echo "   skip CUDA compile (nvcc not found)"
  fi

  if command -v hipcc >/dev/null 2>&1; then
    hipcc -c "$OUT/$name.hip.cpp" -o "$OUT/$name.hip.o" || fail=1
  else
    echo "   skip HIP compile (hipcc not found)"
  fi

  g++ -std=c++17 -fopenmp -Wno-unused-function -fsyntax-only "$OUT/$name.cpp" || fail=1
  echo "   cpu syntax ok"
done

if [ "$fail" -ne 0 ]; then
  echo "FAILED"
  exit 1
fi
echo "All generated code checks passed."