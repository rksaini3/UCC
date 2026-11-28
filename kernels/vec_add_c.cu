// Same kernel with C linkage, so the symbol name is plain "vec_add" for the loader.
extern "C" __global__ void vec_add(float* a, float* b, float* c, int n) {
  int i = blockIdx.x * blockDim.x + threadIdx.x;
  if (i < n) {
    c[i] = a[i] + b[i];
  }
}