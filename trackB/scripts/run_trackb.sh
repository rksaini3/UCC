#!/usr/bin/env bash
# ============================================================
# Track B: T4 GPU par power, temperature aur ncu counters ka data lena.
#
# Pehle ye do files $TB ke andar honi chahiye (neeche ke hisse mein paste karne ka tarika hai):
#   $TB/tools/ncu_to_trace.py
#   $TB/scripts/runner.py
#
# Apni machine par chalane ka tarika:
#   GPU Tesla T4 hona chahiye (script check karti hai)
#   Chalana: bash scripts/run_trackb.sh
#
# Output folder: $TB/out
#   nvsmi.csv     -> power aur temperature ka log
#   marks.csv     -> run ke start/end time
#   ncu.csv       -> ncu counters (agar ncu chala)
#   trace_t4.json -> final trace (converter ka output)
# ============================================================

# -e: koi bhi command fail ho to ruk jao
# -u: unset variable use karne par error
# -o pipefail: pipe mein koi command fail ho to pipe fail
set -euo pipefail

# ZAROORI: nvidia-smi ka timestamp UTC mein ho.
# Runner ka time (time.time_ns) UTC epoch hai. Dono ka time zone same hona chahiye,
# nahi to power aur run ka time match nahi hoga.
export TZ=UTC

TB="${TB:-$HOME/track-b}"
mkdir -p "$TB/out"
cd "$TB"

# ---- Check 1: GPU Tesla T4 hai ya nahi ----
nvidia-smi --query-gpu=name --format=csv,noheader | tee out/gpu.txt
grep -q "Tesla T4" out/gpu.txt || { echo "FAIL: Tesla T4 chahiye"; exit 1; }

# ---- Check 2: ncu installed hai ya nahi ----
NCU=1
if ! command -v ncu >/dev/null 2>&1; then
  echo "ncu PATH mein nahi mila. Sirf power log banega."
  NCU=0
fi

# ---- Step 1: power aur temperature sustained load mein ----
echo "[1/3] power aur temperature (load ke saath)"
# nvidia-smi ko background mein chalao: har 100 ms par ek line
nvidia-smi --query-gpu=timestamp,power.draw,temperature.gpu,clocks.sm,clocks.mem \
  --format=csv,nounits -lms 100 > out/nvsmi.csv &
SMI_PID=$!                       # background process ka ID save karo
sleep 1                          # nvidia-smi ko shuru hone ka time do
python3 scripts/runner.py --mode loop --seconds 2 --runs 2 --marks out/marks.csv
sleep 1                          # aakhri samples ke liye thoda ruko
kill "$SMI_PID" 2>/dev/null || true   # nvidia-smi band karo

if [ "$NCU" = "1" ]; then
  # ---- Step 2: ncu counters (har workload ek baar) ----
  echo "[2/3] Nsight Compute counters"
  # Ye metrics chahiye: time, SM ka use, DRAM ka use, warps active
  METRICS="gpu__time_duration.sum,sm__throughput.avg.pct_of_peak_sustained_elapsed,dram__throughput.avg.pct_of_peak_sustained_elapsed,sm__warps_active.avg.pct_of_peak_sustained_active"
  if ncu --csv --page details --metrics "$METRICS" \
       python3 scripts/runner.py --mode once --runs 1 --marks out/marks_once.csv \
       > out/ncu.csv 2> out/ncu.err; then

    # ---- Step 3: trace banana ----
    echo "[3/3] trace banana"
    python3 tools/ncu_to_trace.py --ncu out/ncu.csv --nvsmi out/nvsmi.csv \
            --marks out/marks.csv --out out/trace_t4.json
    echo "PASS Track B: $TB/out/trace_t4.json"
  else
    # ncu fail: aksar ERR_NVGPUCTRPERM ka matlab hai ki counters is runtime par allowed nahi
    echo "ncu fail hua. out/ncu.err dekhein."
    echo "Agar ERR_NVGPUCTRPERM likha hai, to is runtime par GPU counters allowed nahi hain."
    echo "PARTIAL: power log save ho gaya: out/nvsmi.csv aur out/marks.csv"
    exit 2
  fi
else
  echo "PARTIAL: power log save ho gaya: out/nvsmi.csv aur out/marks.csv (ncu nahi chala)"
fi