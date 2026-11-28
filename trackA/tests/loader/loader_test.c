/* ============================================================
 * S1-07: CUBIN file ko CUDA driver API se load karna, vec_add chalana,
 *        aur GPU ke result ko CPU ke result se milana.
 *
 * Build karne ka tarika:
 *   cc -O2 -I<cuda>/include loader_test.c -o loader_test -lcuda
 * Chalane ka tarika:
 *   ./loader_test <vec_add.cubin ka path> [n]
 *
 * Output mein "PASS" aana chahiye. Mismatch zero hona chahiye.
 * ============================================================ */

#include <stdio.h>    /* printf, fprintf, fopen, fread */
#include <stdlib.h>   /* malloc, free, exit, atoi */
#include <string.h>   /* (abhi zaroori nahi, future use) */
#include <cuda.h>     /* CUDA driver API (cuInit, cuModuleLoadData, cuLaunchKernel, ...) */

/* ------------------------------------------------------------
 * CHECK_DRV macro:
 * Har CUDA driver call ke baad check karta hai ki sab theek hai ya nahi.
 * Galti ho to error ka naam aur line number dikhata hai, aur program band karta hai.
 * ------------------------------------------------------------ */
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

/* ------------------------------------------------------------
 * read_file: poori binary file memory mein padhta hai (CUBIN ke liye).
 * size_out mein file ka size wapas bhejta hai.
 * ------------------------------------------------------------ */
static void* read_file(const char* path, size_t* size_out) {
  FILE* f = fopen(path, "rb");              /* binary mode mein kholna */
  if (!f) { perror(path); exit(2); }        /* file nahi mili to error */
  fseek(f, 0, SEEK_END);                    /* file ke end par jao */
  long sz = ftell(f);                       /* ab position = file ka size */
  fseek(f, 0, SEEK_SET);                    /* wapas shuruat par */
  void* buf = malloc((size_t)sz + 1);       /* memory lo */
  if (!buf) { fprintf(stderr, "out of memory\n"); exit(2); }
  if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { fprintf(stderr, "short read\n"); exit(2); }
  fclose(f);
  *size_out = (size_t)sz;
  return buf;
}

int main(int argc, char** argv) {
  /* Command line check: CUBIN file ka naam dena zaroori hai */
  if (argc < 2) { fprintf(stderr, "usage: %s <cubin> [n]\n", argv[0]); return 1; }
  const char* cubin_path = argv[1];
  /* Element ginti: argument diya ho to wahi, nahi to 1 million (1 << 20) */
  int n = (argc > 2) ? atoi(argv[2]) : (1 << 20);
  const int threads = 256;                  /* ek block mein 256 threads */

  /* ---- 1. CUDA driver shuru karna aur GPU chunna ---- */
  CHECK_DRV(cuInit(0));                     /* driver initialise */
  CUdevice dev;
  CHECK_DRV(cuDeviceGet(&dev, 0));          /* pehla GPU (device 0) */
  char name[256];
  CHECK_DRV(cuDeviceGetName(name, sizeof(name), dev));
  int major = 0, minor = 0;                 /* compute capability, jaise 7.5 */
  CHECK_DRV(cuDeviceGetAttribute(&major, CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MAJOR, dev));
  CHECK_DRV(cuDeviceGetAttribute(&minor, CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MINOR, dev));
  printf("device: %s (sm_%d%d)\n", name, major, minor);

  /* ---- 2. Context banana (GPU par kaam karne ka "session") ---- */
  CUcontext ctx;
  CHECK_DRV(cuDevicePrimaryCtxRetain(&ctx, dev));   /* primary context lo */
  CHECK_DRV(cuCtxSetCurrent(ctx));                  /* ise current bana do */

  /* ---- 3. CUBIN file load karna aur function dhoondhna ---- */
  size_t image_size = 0;
  void* image = read_file(cubin_path, &image_size); /* CUBIN memory mein */
  CUmodule mod;
  CHECK_DRV(cuModuleLoadData(&mod, image));         /* GPU par module load */
  CUfunction fn;
  CHECK_DRV(cuModuleGetFunction(&fn, mod, "vec_add")); /* kernel ka naam se pointer */

  /* ---- 4. CPU par input data banana ---- */
  float *ha = malloc(sizeof(float) * n);   /* input a */
  float *hb = malloc(sizeof(float) * n);   /* input b */
  float *hc = malloc(sizeof(float) * n);   /* GPU ka output wapas aayega yahan */
  for (int i = 0; i < n; ++i) {
    ha[i] = (float)(i % 1000) * 0.5f;      /* kuch fixed values */
    hb[i] = (float)((i * 7) % 1000) * 0.25f;
  }

  /* ---- 5. GPU memory lena aur data copy karna ---- */
  CUdeviceptr da, db, dc;                  /* GPU par pointers */
  size_t bytes = sizeof(float) * (size_t)n;
  CHECK_DRV(cuMemAlloc(&da, bytes));
  CHECK_DRV(cuMemAlloc(&db, bytes));
  CHECK_DRV(cuMemAlloc(&dc, bytes));
  CHECK_DRV(cuMemcpyHtoD(da, ha, bytes));  /* Host (CPU) se Device (GPU) */
  CHECK_DRV(cuMemcpyHtoD(db, hb, bytes));

  /* ---- 6. Kernel launch karna ---- */
  int nn = n;                              /* kernel ko int chahiye */
  /* Kernel ke arguments ke pointers ka array (driver API ka tarika) */
  void* args[] = { &da, &db, &dc, &nn };
  /* Kitne blocks chahiye: n ko threads se bhaag kar upar round karna */
  unsigned blocks = (unsigned)((n + threads - 1) / threads);
  /* grid = blocks x 1 x 1, block = 256 x 1 x 1, shared memory = 0, stream = default */
  CHECK_DRV(cuLaunchKernel(fn, blocks, 1, 1, threads, 1, 1, 0, 0, args, NULL));
  CHECK_DRV(cuCtxSynchronize());           /* GPU ka kaam khatam hone ka intezaar */
  CHECK_DRV(cuMemcpyDtoH(hc, dc, bytes));  /* result GPU se CPU par */

  /* ---- 7. CPU par same kaam karke check karna ---- */
  long mismatches = 0;                     /* kitne element galat nikle */
  for (int i = 0; i < n; ++i) {
    float ref = ha[i] + hb[i];             /* CPU ka sahi jawab */
    if (hc[i] != ref) {                    /* GPU ka jawab alag hai? */
      if (mismatches < 5) fprintf(stderr, "mismatch at %d: got %f want %f\n", i, hc[i], ref);
      ++mismatches;
    }
  }
  printf("n=%d blocks=%u threads=%d mismatches=%ld -> %s\n", n, blocks, threads, mismatches,
         mismatches == 0 ? "PASS" : "FAIL");

  /* ---- 8. Saaf-safai (memory aur context free karna) ---- */
  CHECK_DRV(cuMemFree(da));
  CHECK_DRV(cuMemFree(db));
  CHECK_DRV(cuMemFree(dc));
  CHECK_DRV(cuModuleUnload(mod));
  CHECK_DRV(cuDevicePrimaryCtxRelease(dev));
  free(ha); free(hb); free(hc); free(image);

  /* Exit code: 0 = PASS, 1 = mismatch hua */
  return mismatches == 0 ? 0 : 1;
}