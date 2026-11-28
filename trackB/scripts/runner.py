#!/usr/bin/env python3
# ============================================================
# runner.py  (Track B: sample workloads chalana)
#
# Kaam: GPU par 3 workloads chalata hai (vec_add, saxpy, matmul) aur
# har run ka start aur end time CSV (marks) mein likhta hai.
# Ye marks converter ko batate hain ki power ka kaunsa hissa kis run ka hai.
#
# Do mode hain:
#   --mode loop : har workload ko --seconds tak lagatar chalao
#                 (power aur temperature ko "load" mein mapne ke liye)
#   --mode once : har workload ek baar chalao
#                 (ncu counters ke liye, kyunki ncu bahut dheere chalta hai)
#
# Marks CSV ka format: kernel,run,start_epoch_ns,end_epoch_ns
# ============================================================
import argparse   # command line options ke liye
import csv        # marks CSV likhne ke liye
import time       # time_ns() aur time() ke liye
import torch      # GPU par tensors aur operations ke liye (PyTorch)


def workloads(n):
    """Teen workloads banata hai aur unhe dictionary mein deta hai.

    Har value ek lambda (chhota function) hai jo ek operation chalata hai.
    """
    dev = "cuda"                                   # GPU device
    x = torch.rand(n, device=dev)                  # random input vector
    y = torch.rand(n, device=dev)                  # random input/output vector
    m = 1024                                       # matmul ka size (1024 x 1024)
    a = torch.rand(m, m, device=dev)
    b = torch.rand(m, m, device=dev)
    return {
        # vec_add: y = x + y (out=y se output bhi y mein hi jata hai)
        "vec_add": lambda: torch.add(x, y, out=y),
        # saxpy: y = y + 2.0 * x
        "saxpy": lambda: torch.addcmul(y, x, torch.tensor(2.0, device=dev), out=y),
        # matmul: a ka b se matrix multiplication
        "matmul": lambda: torch.matmul(a, b),
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--mode", choices=["loop", "once"], default="loop")
    ap.add_argument("--seconds", type=float, default=2.0)    # loop mode mein har workload kitne second
    ap.add_argument("--runs", type=int, default=2)           # har workload ke kitne run
    ap.add_argument("--n", type=int, default=1 << 20)        # vector ka size (10 lakh elements)
    ap.add_argument("--marks", required=True)                # marks CSV ka path
    args = ap.parse_args()

    # GPU hai ya nahi, pehle check karo
    assert torch.cuda.is_available(), "CUDA device nahi mila"

    ops = workloads(args.n)
    rows = []                                                 # (naam, run, start_ns, end_ns)
    for name, op in ops.items():
        # Warm-up: pehle 3 baar chalao, taaki pehla run slow na ho
        for _ in range(3):
            op()
        torch.cuda.synchronize()                              # GPU ka kaam poora hone ka intezaar

        for run in range(args.runs):
            if args.mode == "once":
                # Ek hi launch, time napo
                torch.cuda.synchronize()
                t0 = time.time_ns()
                op()
                torch.cuda.synchronize()
                t1 = time.time_ns()
                rows.append((name, run, t0, t1))
            else:
                # Loop mode: --seconds tak lagatar chalao (50-50 ke batch mein)
                torch.cuda.synchronize()
                t0 = time.time_ns()
                end = time.time() + args.seconds
                while time.time() < end:
                    for _ in range(50):
                        op()
                torch.cuda.synchronize()
                t1 = time.time_ns()
                rows.append((name, run, t0, t1))

    # Marks CSV likhna
    with open(args.marks, "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["kernel", "run", "start_epoch_ns", "end_epoch_ns"])
        w.writerows(rows)
    print(f"{len(rows)} marks likhe gaye: {args.marks}")


if __name__ == "__main__":
    main()