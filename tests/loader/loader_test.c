/* S1-07: load a CUBIN with the CUDA driver API, launch vec_add, check against CPU.
 * Build:  cc -O2 -I<cuda>/include loader_test.c -o loader_test -lcuda
 * Run:    ./loader_test <path-to-vec_add.cubin> [n]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cuda.h>

#define CHECK_DRV(call)                                                     \
  do {                                                                      \
    CUresult _r = (call);                                                   \
    if (_r != CUDA_SUCCESS) {                                               \
      const char* _s = NULL;                                                \
      cuGetErrorName(_r, &_s);                                              \
      fprintf(stderr, "%s:%d: %s failed: %s\n", __FILE__, __LINE__, #call,  \
              _s ? _s : "unknown");                                         \
      exit(2);                                                              \
    }                                                                       \
  } while (0)

static void* read_file(const char* path, size_t* size_out) {
  FILE* f = fopen(path, "rb");
  if (!f) { perror(path); exit(2); }
  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  fseek(f, 0, SEEK_SET);
  void* buf = malloc((size_t)sz + 1);
  if (!buf) { fprintf(stderr, "out of memory\n"); exit(2); }
  if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { fprintf(stderr, "short read\n"); exit(2); }
  fclose(f);
  *size_out = (size_t)sz;
  return buf;
}

int main(int argc, char** argv) {
  if (argc < 2) { fprintf(stderr, "usage: %s <cubin> [n]\n", argv[0]); return 1; }
  const char* cubin_path = argv[1];
  int n = (argc > 2) ? atoi(argv[2]) : (1 << 20);
  const int threads = 256;

  CHECK_DRV(cuInit(0));
  CUdevice dev;
  CHECK_DRV(cuDeviceGet(&dev, 0));
  char name[256];
  CHECK_DRV(cuDeviceGetName(name, sizeof(name), dev));
  int major = 0, minor = 0;
  CHECK_DRV(cuDeviceGetAttribute(&major, CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MAJOR, dev));
  CHECK_DRV(cuDeviceGetAttribute(&minor, CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MINOR, dev));
  printf("device: %s (sm_%d%d)\n", name, major, minor);

  CUcontext ctx;
  CHECK_DRV(cuDevicePrimaryCtxRetain(&ctx, dev));
  CHECK_DRV(cuCtxSetCurrent(ctx));

  size_t image_size = 0;
  void* image = read_file(cubin_path, &image_size);
  CUmodule mod;
  CHECK_DRV(cuModuleLoadData(&mod, image));
  CUfunction fn;
  CHECK_DRV(cuModuleGetFunction(&fn, mod, "vec_add"));

  float *ha = malloc(sizeof(float) * n), *hb = malloc(sizeof(float) * n), *hc = malloc(sizeof(float) * n);
  for (int i = 0; i < n; ++i) { ha[i] = (float)(i % 1000) * 0.5f; hb[i] = (float)((i * 7) % 1000) * 0.25f; }

  CUdeviceptr da, db, dc;
  size_t bytes = sizeof(float) * (size_t)n;
  CHECK_DRV(cuMemAlloc(&da, bytes));
  CHECK_DRV(cuMemAlloc(&db, bytes));
  CHECK_DRV(cuMemAlloc(&dc, bytes));
  CHECK_DRV(cuMemcpyHtoD(da, ha, bytes));
  CHECK_DRV(cuMemcpyHtoD(db, hb, bytes));

  int nn = n;
  void* args[] = { &da, &db, &dc, &nn };
  unsigned blocks = (unsigned)((n + threads - 1) / threads);
  CHECK_DRV(cuLaunchKernel(fn, blocks, 1, 1, threads, 1, 1, 0, 0, args, NULL));
  CHECK_DRV(cuCtxSynchronize());
  CHECK_DRV(cuMemcpyDtoH(hc, dc, bytes));

  long mismatches = 0;
  for (int i = 0; i < n; ++i) {
    float ref = ha[i] + hb[i];
    if (hc[i] != ref) {
      if (mismatches < 5) fprintf(stderr, "mismatch at %d: got %f want %f\n", i, hc[i], ref);
      ++mismatches;
    }
  }
  printf("n=%d blocks=%u threads=%d mismatches=%ld -> %s\n", n, blocks, threads, mismatches,
         mismatches == 0 ? "PASS" : "FAIL");

  CHECK_DRV(cuMemFree(da));
  CHECK_DRV(cuMemFree(db));
  CHECK_DRV(cuMemFree(dc));
  CHECK_DRV(cuModuleUnload(mod));
  CHECK_DRV(cuDevicePrimaryCtxRelease(dev));
  free(ha); free(hb); free(hc); free(image);
  return mismatches == 0 ? 0 : 1;
}