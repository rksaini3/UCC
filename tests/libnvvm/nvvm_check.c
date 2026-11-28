/* R3 check: can libNVVM compile LLVM bitcode produced by Clang 18 into PTX?
 * Build:  gcc -O2 -I<cuda>/nvvm/include nvvm_check.c -o nvvm_check -L<cuda>/nvvm/lib64 -lnvvm
 * Run:    ./nvvm_check <input.bc> <output.ptx> [arch]    (arch default compute_75)
 * Exit 0 = libNVVM produced PTX. Exit 1 = libNVVM refused the IR (read the log).
 */
#include <stdio.h>
#include <stdlib.h>
#include <nvvm.h>

static char* slurp(const char* path, size_t* n) {
  FILE* f = fopen(path, "rb");
  if (!f) { perror(path); exit(2); }
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  char* b = malloc((size_t)sz);
  if (fread(b, 1, (size_t)sz, f) != (size_t)sz) { fprintf(stderr, "short read\n"); exit(2); }
  fclose(f); *n = (size_t)sz; return b;
}

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "usage: %s <in.bc> <out.ptx> [arch]\n", argv[0]); return 2; }
  const char* arch = argc > 3 ? argv[3] : "compute_75";
  int maj, min, irmaj, irmin, dbgmaj, dbgmin;
  nvvmVersion(&maj, &min);
  nvvmIRVersion(&irmaj, &irmin, &dbgmaj, &dbgmin);
  printf("libNVVM %d.%d, IR %d.%d (debug %d.%d)\n", maj, min, irmaj, irmin, dbgmaj, dbgmin);

  size_t n = 0;
  char* ir = slurp(argv[1], &n);
  printf("input: %s (%zu bytes)\n", argv[1], n);

  nvvmProgram prog;
  nvvmResult r = nvvmCreateProgram(&prog);
  if (r != NVVM_SUCCESS) { printf("nvvmCreateProgram: %s\n", nvvmGetErrorString(r)); return 1; }
  r = nvvmAddModuleToProgram(prog, ir, n, argv[1]);
  printf("add module: %s\n", nvvmGetErrorString(r));
  if (r != NVVM_SUCCESS) goto fail;

  char opt[64];
  snprintf(opt, sizeof(opt), "-arch=%s", arch);
  const char* opts[] = { opt };
  r = nvvmCompileProgram(prog, 1, opts);
  printf("compile (%s): %s\n", arch, nvvmGetErrorString(r));
  size_t logn = 0;
  nvvmGetProgramLogSize(prog, &logn);
  if (logn > 1) {
    char* log = malloc(logn);
    nvvmGetProgramLog(prog, log);
    printf("--- libNVVM log ---\n%s\n-------------------\n", log);
    free(log);
  }
  if (r != NVVM_SUCCESS) goto fail;

  size_t ptxn = 0;
  nvvmGetCompiledResultSize(prog, &ptxn);
  char* ptx = malloc(ptxn);
  nvvmGetCompiledResult(prog, ptx);
  FILE* out = fopen(argv[2], "wb");
  if (!out) { perror(argv[2]); return 2; }
  fwrite(ptx, 1, ptxn, out); fclose(out);
  printf("PTX written: %s (%zu bytes)\n", argv[2], ptxn);
  nvvmDestroyProgram(&prog);
  return 0;
fail:
  nvvmDestroyProgram(&prog);
  return 1;
}