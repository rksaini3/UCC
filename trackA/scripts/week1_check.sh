#!/usr/bin/env bash
# ============================================================
# Week 1 check (Track A): S1-02, S1-04, S1-07
#
# Ye script ek hi baar mein ye sab karti hai:
#   1. kernel aur loader ki files khud banati hai (is script ke andar hi)
#   2. Clang se device PTX banati hai           (S1-02)
#   3. ptxas se CUBIN banata hai                (S1-04)
#   4. driver-API loader compile karta hai      (S1-07)
#   5. GPU par vec_add chalakar result check karta hai
#
# Apni machine (Linux + NVIDIA T4) par chalane ka tarika:
#   GPU Tesla T4 hona chahiye (script check karti hai).
#   Chalana: bash scripts/week1_check.sh
#
# Environment variables (zaroori nahi, default kaam karenge):
#   CUDA=/usr/local/cuda   CUDA toolkit ka path
#   WORK=$HOME/ucc-w1      kaam karne ka folder
#   SKIP_GPU=1             sirf compile check karna, GPU par nahi chalana
# ============================================================

# -e: koi bhi command fail ho to script turant ruk jaye
# -u: agar koi variable set nahi hai to error de
# -o pipefail: pipe mein koi bhi command fail ho to pipe fail maane
set -euo pipefail

CUDA="${CUDA:-/usr/local/cuda}"
WORK="${WORK:-$HOME/ucc-w1}"

# Zaroori folders banana
mkdir -p "$WORK/kernels" "$WORK/tests/loader" "$WORK/out" "$WORK/results"
cd "$WORK"

log() { echo "[week1] $*"; }

# ------------------------------------------------------------
# Step 0: source files likhna (kernel aur loader)
# <<'EOF_SRC' ka matlab: andar ka text jaisa hai waisa hi likho, koi $ variable expand nahi hoga
# ------------------------------------------------------------
log "source files likh rahe hain"

cat > kernels/vec_add_c.cu <<'EOF_SRC'
// ============================================================
// vec_add GPU kernel (C linkage)
// Ye kernel GPU par chalta hai. Har thread ek element ka jodna (addition) karta hai:
//   c[i] = a[i] + b[i]
// extern "C" ka matlab: function ka naam mangle nahi hota, yani naam "vec_add" hi rehta hai.
// Isse loader (C code) naam se function dhoondh pata hai.
// ============================================================
extern "C" __global__ void vec_add(float* a, float* b, float* c, int n) {
  // Har thread ka global index nikalna:
  // blockIdx.x  = block ka number
  // blockDim.x  = ek block mein kitne threads hain
  // threadIdx.x = is block ke andar thread ka number
  int i = blockIdx.x * blockDim.x + threadIdx.x;

  // Agar index array ki limit (n) se bahar hai, to kuch na karein
  // (launch mein zyada threads ho sakte hain)
  if (i < n) {
    c[i] = a[i] + b[i];
  }
}
EOF_SRC

cat > tests/loader/loader_test.c <<'EOF_SRC'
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
EOF_SRC

# ------------------------------------------------------------
# Step 1: GPU check (sirf tab jab SKIP_GPU=1 na ho)
# ------------------------------------------------------------
if [ "${SKIP_GPU:-0}" != "1" ]; then
  if ! command -v nvidia-smi >/dev/null 2>&1; then
    echo "FAIL: GPU nahi mila (nvidia-smi nahi hai). Runtime ko T4 GPU par badlein."
    exit 1
  fi
  nvidia-smi --query-gpu=name,driver_version --format=csv,noheader | tee results/gpu.txt
  # Sirf Tesla T4 par hi chalana hai (plan ke mutabik)
  grep -q "Tesla T4" results/gpu.txt || { echo "FAIL: GPU Tesla T4 nahi hai"; exit 1; }
fi

# ------------------------------------------------------------
# Step 2: Clang ka check. Zaroori hai ki nvptx target ho.
# Pehle output file mein likhte hain, pipe nahi karte (pipefail ki dikkat se bachne ke liye)
# ------------------------------------------------------------
log "clang check"
if ! clang --version >/dev/null 2>&1; then
  log "clang install ho raha hai"
  sudo apt-get update -qq && sudo apt-get install -y -qq clang >/dev/null
fi
clang --version | head -1 | tee results/toolchain.txt
clang -print-targets > out/targets.txt
grep -q nvptx out/targets.txt || { echo "FAIL: clang mein nvptx target nahi hai"; exit 1; }

# ------------------------------------------------------------
# Step 3: S1-02 - Clang se device PTX banana
# --cuda-device-only : sirf GPU wala code (host code nahi)
# --cuda-gpu-arch    : T4 ke liye sm_75
# -S                 : assembly (PTX) output
# ------------------------------------------------------------
log "device PTX (S1-02)"
clang++ -x cuda --cuda-device-only --cuda-gpu-arch=sm_75 --cuda-path="$CUDA" \
  -Wno-unknown-cuda-version -O3 -S kernels/vec_add_c.cu -o out/vec_add.ptx
# Check: PTX mein sahi target aur entry naam hona chahiye
grep -q "^\s*\.target sm_75" out/vec_add.ptx || { echo "FAIL: PTX target sm_75 nahi hai"; exit 1; }
grep -q "\.visible \.entry vec_add" out/vec_add.ptx || { echo "FAIL: entry vec_add nahi mila"; exit 1; }
echo "PASS S1-02: PTX bana, sm_75 aur entry vec_add ke saath" | tee -a results/week1.txt

# ------------------------------------------------------------
# Step 4: S1-04 - ptxas se CUBIN banana (CUDA toolkit ka ptxas)
# ------------------------------------------------------------
log "CUBIN (S1-04)"
"$CUDA/bin/ptxas" -arch=sm_75 -O3 out/vec_add.ptx -o out/vec_add.cubin
echo "PASS S1-04: CUBIN bana ($(stat -c %s out/vec_add.cubin) bytes)" | tee -a results/week1.txt

# ------------------------------------------------------------
# Step 5: libcuda ka path dhoondhna (driver library)
# ldconfig -p mein libcuda.so.1 dhoondhte hain. "|| true" isliye taaki pipe ki
# SIGPIPE wali galti se script na ruke.
# ------------------------------------------------------------
LIBCUDA=$(ldconfig -p 2>/dev/null | grep -m1 'libcuda\.so\.1 ' | awk '{print $NF}' || true)
if [ -z "$LIBCUDA" ]; then
  LIBCUDA=$(find /usr /lib -name 'libcuda.so*' 2>/dev/null | head -1 || true)
fi

# ------------------------------------------------------------
# Step 6: S1-07 - loader compile karna
# SKIP_GPU=1 par sirf compile karke ruk jaate hain
# ------------------------------------------------------------
log "loader compile (S1-07)"
if [ "${SKIP_GPU:-0}" = "1" ]; then
  gcc -O2 -Wall -I"$CUDA/include" -c tests/loader/loader_test.c -o out/loader_test.o
  echo "PASS build-only: loader compile ho gaya (GPU run chhoda)" | tee -a results/week1.txt
  exit 0
fi
# Asli build: CUDA headers + libcuda library se link
gcc -O2 -Wall -I"$CUDA/include" tests/loader/loader_test.c -o out/loader_test "$LIBCUDA"

# ------------------------------------------------------------
# Step 7: GPU par vec_add chalana aur result check karna
# ------------------------------------------------------------
log "GPU par vec_add chala rahe hain"
if ./out/loader_test out/vec_add.cubin | tee results/run.txt; then
  echo "PASS S1-07: vec_add CUBIN (clang + ptxas) GPU par chala, 0 mismatch" | tee -a results/week1.txt
else
  echo "FAIL S1-07: results/run.txt dekhein" | tee -a results/week1.txt
  exit 1
fi

log "ho gaya. Results folder: $WORK/results"