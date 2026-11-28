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