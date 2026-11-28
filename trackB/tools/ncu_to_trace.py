#!/usr/bin/env python3
# ============================================================
# ncu_to_trace.py  (Track B: converter)
#
# Kaam: 3 cheezein padhta hai aur ek JSON "trace" file banata hai:
#   1. Nsight Compute (ncu) ka CSV     -> kernel ke counters
#   2. nvidia-smi ka power log CSV     -> board ka power aur temperature
#   3. runner ka marks CSV (optional)  -> kis kernel ka run kab shuru aur khatam hua
#
# Input ka tarika:
#   --ncu     ncu CSV:      ncu --csv --page details --metrics <list> <app>
#   --nvsmi   nvidia-smi:   nvidia-smi --query-gpu=timestamp,power.draw,temperature.gpu,clocks.sm,clocks.mem
#                                --format=csv,nounits -lms 100 > file.csv
#   --marks   runner ka CSV: kernel,run,start_epoch_ns,end_epoch_ns
#   --device-name, --sm-arch, --sm-count, --tdp-w : GPU ki jaankari (default: Tesla T4)
# Output:
#   --out     trace.json
#
# Chalane ka tarika:
#   python3 tools/ncu_to_trace.py --ncu out/ncu.csv --nvsmi out/nvsmi.csv \
#           --marks out/marks.csv --out out/trace_t4.json
# ============================================================
import argparse                 # command line arguments padhne ke liye
import csv                      # CSV files padhne ke liye
import datetime as dt           # nvidia-smi ke timestamp ko date-time mein badalne ke liye
import json                     # trace JSON likhne ke liye
import statistics               # mean (average) nikalne ke liye
import sys                      # exit code ke liye

# Trace file mein ye keys hona zaroori hai (validate karne ke liye)
REQUIRED_TOP = ("format", "version", "device", "source", "kernels", "measurements", "power_samples")


def _num(text):
    """Text ko number (float) mein badalta hai. Khali ya [N/A] wali value ke liye None deta hai."""
    if text is None:
        return None
    t = str(text).strip().replace(",", "")          # spaces aur comma hatao
    if t == "" or t.startswith("[") or t.lower() in ("n/a",):
        return None                                  # nvidia-smi ka "[N/A]" ya khali value
    try:
        return float(t)
    except ValueError:
        return None


def _csv_rows(path):
    """CSV file padhta hai. Profiler ki banner lines (jo '==' se shuru hoti hain) hata deta hai.

    skipinitialspace=True: header ke naam ke aage ki space hat jaati hai
    (nvidia-smi header mein "timestamp, power.draw" jaisa space hota hai).
    """
    with open(path, newline="", encoding="utf-8", errors="replace") as fh:
        lines = [ln for ln in fh if not ln.lstrip().startswith("==")]
    return list(csv.DictReader(lines, skipinitialspace=True))


def parse_ncu(path):
    """ncu CSV padhkar {kernel_naam: {grid, block, counters}} dictionary deta hai.

    Long format samajhta hai: har row mein ek metric hota hai
    ('Metric Name' aur 'Metric Value' columns).
    NOTE: ye layout synthetic data par test hua hai. Asli ncu output par pehli run mein
    header confirm karna zaroori hai.
    """
    rows = _csv_rows(path)
    if not rows:
        raise SystemExit(f"{path}: banner hatane ke baad koi row nahi bachi")
    if "Metric Name" not in rows[0]:
        raise SystemExit(f"{path}: long ncu CSV chahiye jisme 'Metric Name' column ho")
    kernels = {}
    for row in rows:
        # Kernel ka naam: "vec_add(float*, ...)" se sirf "vec_add" lena
        name = (row.get("Kernel Name") or "").split("(")[0].strip()
        if not name:
            continue
        # Pehli baar ye kernel dikhe to entry banao
        entry = kernels.setdefault(name, {"grid": None, "block": None, "counters": {}})
        grid = row.get("Grid Size")
        block = row.get("Block Size")
        # Grid aur block ka size pehli baar hi save karo (jaise "4096,1,1" -> [4096, 1, 1])
        if grid and entry["grid"] is None:
            entry["grid"] = [int(float(x)) for x in grid.replace(" ", "").split(",") if x]
        if block and entry["block"] is None:
            entry["block"] = [int(float(x)) for x in block.replace(" ", "").split(",") if x]
        # Metric ka naam aur value save karo
        metric = (row.get("Metric Name") or "").strip()
        value = _num(row.get("Metric Value"))
        if metric and value is not None:
            entry["counters"][metric] = value
    return kernels


def parse_nvsmi(path):
    """nvidia-smi ka log padhkar samples ki list deta hai.

    Har sample mein: t_ms (pehle sample se kitne ms baad), power_w, temp_c,
    sm_clock_mhz, mem_clock_mhz. Saath mein _epoch_ms (joins ke liye, baad mein hatta diya jaata hai).
    """
    rows = _csv_rows(path)
    samples = []
    for row in rows:
        ts = (row.get("timestamp") or "").strip()
        try:
            # nvidia-smi ka timestamp: 2026/11/28 13:15:01.123
            when = dt.datetime.strptime(ts, "%Y/%m/%d %H:%M:%S.%f")
        except ValueError:
            continue                                  # galat timestamp wali line chhod do
        # UTC maan kar epoch milliseconds banao (runner bhi UTC epoch use karta hai)
        samples.append({
            "epoch_ms": when.replace(tzinfo=dt.timezone.utc).timestamp() * 1000.0,
            "power_w": _num(row.get("power.draw")),
            "temp_c": _num(row.get("temperature.gpu")),
            "sm_clock_mhz": _num(row.get("clocks.sm")),
            "mem_clock_mhz": _num(row.get("clocks.mem")),
        })
    if not samples:
        raise SystemExit(f"{path}: nvidia-smi ka koi sample nahi mila (timestamp format check karein)")
    # Pehle sample ko zero time maan lo
    t0 = samples[0]["epoch_ms"]
    out = []
    for s in samples:
        out.append({
            "t_ms": round(s["epoch_ms"] - t0, 3),
            "power_w": s["power_w"],
            "temp_c": None if s["temp_c"] is None else int(s["temp_c"]),
            "sm_clock_mhz": None if s["sm_clock_mhz"] is None else int(s["sm_clock_mhz"]),
            "mem_clock_mhz": None if s["mem_clock_mhz"] is None else int(s["mem_clock_mhz"]),
            "_epoch_ms": s["epoch_ms"],               # ye sirf andar ke kaam ke liye hai
        })
    return out


def parse_marks(path):
    """Runner ka marks CSV padhta hai: kaunsa workload kab chala (nanoseconds mein)."""
    marks = []
    for row in _csv_rows(path):
        marks.append({
            "kernel": row["kernel"].strip(),          # workload ka label (jaise "vec_add")
            "run": int(row["run"]),
            "start_ns": int(row["start_epoch_ns"]),
            "end_ns": int(row["end_epoch_ns"]),
        })
    return marks


def join_measurements(marks, samples, t0_epoch_ms):
    """Har run ki time-window ke andar aane wale power samples ka average nikalta hai."""
    out = []
    for m in marks:
        s_ms = m["start_ns"] / 1e6                    # nanoseconds -> milliseconds
        e_ms = m["end_ns"] / 1e6
        # Wo samples jo is run ki window ke andar hain
        inside = [x for x in samples if s_ms <= x["_epoch_ms"] <= e_ms]
        powers = [x["power_w"] for x in inside if x["power_w"] is not None]
        temps = [x["temp_c"] for x in inside if x["temp_c"] is not None]
        clocks = [x["sm_clock_mhz"] for x in inside if x["sm_clock_mhz"] is not None]
        out.append({
            "kernel": m["kernel"],
            "run": m["run"],
            "t_start_ms": round(s_ms - t0_epoch_ms, 3),
            "t_end_ms": round(e_ms - t0_epoch_ms, 3),
            "mean_power_w": round(statistics.fmean(powers), 2) if powers else None,
            "max_temp_c": max(temps) if temps else None,
            "mean_sm_clock_mhz": round(statistics.fmean(clocks), 1) if clocks else None,
            "samples": len(powers),                   # window mein kitne power samples the
        })
    return out


def build_trace(kernels, samples, marks, device):
    """Sab hissey jodkar trace ka dictionary banata hai."""
    t0_epoch_ms = samples[0]["_epoch_ms"]
    # _ wale (andar ke) keys JSON mein nahi jaane chahiye
    public_samples = [{k: v for k, v in s.items() if not k.startswith("_")} for s in samples]
    trace = {
        "format": "ucc-trace",                        # file ka type
        "version": 0,                                 # trace format ka version
        "device": device,
        "source": {"profiler": "ncu", "profiler_version": "unknown", "nvsmi": True},
        "kernels": [
            {"name": name, "grid": v["grid"], "block": v["block"], "counters": v["counters"]}
            for name, v in kernels.items()
        ],
        "measurements": join_measurements(marks, samples, t0_epoch_ms) if marks else [],
        "power_samples": public_samples,
    }
    return trace


def validate(trace):
    """Trace sahi hai ya nahi, ye check karta hai. Galti ho to program ruk jata hai."""
    for key in REQUIRED_TOP:
        if key not in trace:
            raise SystemExit(f"trace mein key nahi hai: {key}")
    if trace["format"] != "ucc-trace" or trace["version"] != 0:
        raise SystemExit("trace ka format ya version galat hai")
    for m in trace["measurements"]:
        # measurement ka 'kernel' runner ka workload label hai.
        # ncu ke kernel naam (trace["kernels"]) alag ho sakte hain (torch generic kernels chalata hai).
        if not m["kernel"]:
            raise SystemExit("bina workload label ke measurement")
        if m["samples"] == 0 and m["mean_power_w"] is not None:
            raise SystemExit("power hai lekin sample ginti 0 hai")
    return True


def main(argv=None):
    """Program ka shuruaati function: input padhna, trace banana, file mein likhna."""
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ncu", required=True)           # ncu ka CSV
    ap.add_argument("--nvsmi", required=True)         # nvidia-smi ka log
    ap.add_argument("--marks")                        # runner ka marks CSV (optional)
    ap.add_argument("--out", required=True)           # output trace.json
    ap.add_argument("--device-name", default="Tesla T4")
    ap.add_argument("--sm-arch", default="sm_75")
    ap.add_argument("--sm-count", type=int, default=40)
    ap.add_argument("--tdp-w", type=float, default=70.0)
    args = ap.parse_args(argv)

    kernels = parse_ncu(args.ncu)
    samples = parse_nvsmi(args.nvsmi)
    marks = parse_marks(args.marks) if args.marks else []
    device = {"name": args.device_name, "sm_arch": args.sm_arch,
              "sm_count": args.sm_count, "tdp_w": args.tdp_w}
    trace = build_trace(kernels, samples, marks, device)
    validate(trace)
    with open(args.out, "w", encoding="utf-8") as fh:
        json.dump(trace, fh, indent=2)                # sundar indent ke saath JSON likho
    print(f"wrote {args.out}: {len(trace['kernels'])} kernels, "
          f"{len(trace['measurements'])} measurements, {len(trace['power_samples'])} power samples")
    return 0


if __name__ == "__main__":
    sys.exit(main())