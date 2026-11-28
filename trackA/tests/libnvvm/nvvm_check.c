/* ============================================================
 * R3 check: kya NVIDIA ka libNVVM, Clang 18 ka banaya LLVM bitcode
 * leke PTX bana sakta hai?
 *
 * Yeh check batata hai ki speed path (libNVVM) possible hai ya nahi.
 *
 * Build karne ka tarika:
 *   gcc -O2 -I<cuda>/nvvm/include nvvm_check.c -o nvvm_check \
 *       -L<cuda>/nvvm/lib64 -lnvvm -Wl,-rpath,<cuda>/nvvm/lib64
 * Chalane ka tarika:
 *   ./nvvm_check <input.bc> <output.ptx> [arch]    (arch default: compute_75)
 * Exit code 0 = libNVVM ne PTX banaya. 1 = libNVVM ne IR ko mana kar diya (log dekhein).
 * ============================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <nvvm.h>   /* libNVVM ka header (CUDA toolkit ke nvvm/include mein) */

/* ------------------------------------------------------------
 * slurp: poori file ek saath memory mein padhna.
 * ------------------------------------------------------------ */
static char* slurp(const char* path, size_t* n) {
  FILE* f = fopen(path, "rb");
  if (!f) { perror(path); exit(2); }
  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  fseek(f, 0, SEEK_SET);
  char* b = malloc((size_t)sz);
  if (fread(b, 1, (size_t)sz, f) != (size_t)sz) { fprintf(stderr, "short read\n"); exit(2); }
  fclose(f);
  *n = (size_t)sz;
  return b;
}

int main(int argc, char** argv) {
  if (argc < 3) {
    fprintf(stderr, "usage: %s <in.bc> <out.ptx> [arch]\n", argv[0]);
    return 2;
  }
  const char* arch = argc > 3 ? argv[3] : "compute_75";

  /* libNVVM ka version aur IR version print karna */
  int maj, min, irmaj, irmin, dbgmaj, dbgmin;
  nvvmVersion(&maj, &min);
  nvvmIRVersion(&irmaj, &irmin, &dbgmaj, &dbgmin);
  printf("libNVVM %d.%d, IR %d.%d (debug %d.%d)\n", maj, min, irmaj, irmin, dbgmaj, dbgmin);

  /* Input bitcode file padhna */
  size_t n = 0;
  char* ir = slurp(argv[1], &n);
  printf("input: %s (%zu bytes)\n", argv[1], n);

  /* Step 1: libNVVM "program" banana */
  nvvmProgram prog;
  nvvmResult r = nvvmCreateProgram(&prog);
  if (r != NVVM_SUCCESS) {
    printf("nvvmCreateProgram: %s\n", nvvmGetErrorString(r));
    return 1;
  }

  /* Step 2: IR ko program mein daalna. Yahin IR version ki galti pakdi jati hai. */
  r = nvvmAddModuleToProgram(prog, ir, n, argv[1]);
  printf("add module: %s\n", nvvmGetErrorString(r));
  if (r != NVVM_SUCCESS) goto fail;

  /* Step 3: compile karna. Option: -arch=compute_75 */
  char opt[64];
  snprintf(opt, sizeof(opt), "-arch=%s", arch);
  const char* opts[] = { opt };
  r = nvvmCompileProgram(prog, 1, opts);
  printf("compile (%s): %s\n", arch, nvvmGetErrorString(r));

  /* Log hamesha dikhayein (error ka reason isi mein hota hai) */
  size_t logn = 0;
  nvvmGetProgramLogSize(prog, &logn);
  if (logn > 1) {
    char* log = malloc(logn);
    nvvmGetProgramLog(prog, log);
    printf("--- libNVVM log ---\n%s\n-------------------\n", log);
    free(log);
  }
  if (r != NVVM_SUCCESS) goto fail;

  /* Step 4: PTX result lekar file mein likhna */
  size_t ptxn = 0;
  nvvmGetCompiledResultSize(prog, &ptxn);
  char* ptx = malloc(ptxn);
  nvvmGetCompiledResult(prog, ptx);
  FILE* out = fopen(argv[2], "wb");
  if (!out) { perror(argv[2]); return 2; }
  fwrite(ptx, 1, ptxn, out);
  fclose(out);
  printf("PTX written: %s (%zu bytes)\n", argv[2], ptxn);

  nvvmDestroyProgram(&prog);
  return 0;

fail:
  /* Koi bhi step fail ho to program saaf karke exit 1 */
  nvvmDestroyProgram(&prog);
  return 1;
}