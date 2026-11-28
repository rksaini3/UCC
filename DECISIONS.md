# Project Decisions Log

All key architectural, scope, and licensing decisions for the Universal CUDA Compiler (UCC) and Digital Twin project are recorded here.

| ID | Date | Decision | Reason | Who Decided |
| :--- | :--- | :--- | :--- | :--- |
| **OD9** | 2026-11-28 | **Lean option (Option B):** Clang only for v0.9; no MLIR until after v0.9. | Keeps v0.9 scope fast, simple, and achievable within 8 weeks. | Owner (Raja Saini) |
| **Scope** | 2026-11-28 | **v0.9 target:** NVIDIA only (`sm_75` first), three kernels (`vec_add`, `saxpy`, `matmul`), PyTorch CUDA tensors. | Focuses initial engineering effort on a working end-to-end slice. | Owner (Raja Saini) |
| **Tracks** | 2026-11-28 | **Parallel tracks:** Compiler (Track A) and Digital Twin (Track B) run in parallel; join at milestone B4. | Prevents delays in one track from blocking progress in the other. | Owner (Raja Saini) |
| **Twin Gate** | 2026-11-28 | **Calibration rule:** Calibration gate (B1) must pass before the viewer makes any temperature claim. | Ensures scientific credibility and prevents premature/unverified claims. | Owner (Raja Saini) |
| **Process** | 2026-11-28 | **Retire SOP pack:** Rules simplified to CI checks, one GPU check script, and `DECISIONS.md`. | Removes heavy bureaucracy while maintaining strict engineering evidence. | Owner (Raja Saini) |
| **L5 / D4** | 2026-11-28 | **Open-source license:** Use **Apache License 2.0** for the core repository (replacing default MIT). | Provides explicit patent grant and brand protection required for enterprise/defense adoption and LLVM compatibility. | Owner (Raja Saini) |
