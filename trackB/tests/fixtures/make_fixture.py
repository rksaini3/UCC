# ============================================================
# make_fixture.py  (Test data banane ka script)
#
# Ye SYNTHETIC (nakli) test files banata hai, taaki converter ko bina GPU ke test kiya ja sake.
# Ye asli GPU ka data NAHI hai. Asli data GPU par collect hone ke baad isse replace karein.
#
# Chalane ka tarika:
#   python3 tests/fixtures/make_fixture.py
# Banne wali files (isi folder mein):
#   ncu_sample.csv, nvsmi_sample.csv, marks_sample.csv
# ============================================================
import datetime as dt          # time banane ke liye
import pathlib                 # file ka path ke liye
import random                  # power mein thoda random noise dene ke liye

HERE = pathlib.Path(__file__).resolve().parent    # ye script jis folder mein hai
random.seed(1)                                    # har baar same random values aayen

# ---------- 1. Nakli ncu CSV ----------
# Shuru mein profiler ki banner line (==PROF==), phir header, phir rows.
ncu = [
    "==PROF== Connected to process 1234 (/content/app)",
    '"ID","Process ID","Kernel Name","Grid Size","Block Size","Section Name","Metric Name","Metric Unit","Metric Value"',
]
row_id = 0
# Do kernels: vec_add aur saxpy
for kid, (kname, grid, block) in enumerate([
        ("vec_add(float*, float*, float*, int)", "4096,1,1", "256,1,1"),
        ("saxpy(float, float*, float*, int)", "4096,1,1", "256,1,1")]):
    # Har kernel ke do metrics
    for metric, unit, val in [
            ("sm__throughput.avg.pct_of_peak_sustained_elapsed", "%", f"{55 + kid*10}.2"),
            ("dram__throughput.avg.pct_of_peak_sustained_elapsed", "%", f"{70 - kid*15}.8")]:
        ncu.append(f'"{row_id}","1234","{kname}","{grid}","{block}","Throughput","{metric}","{unit}","{val}"')
        row_id += 1
(HERE / "ncu_sample.csv").write_text("\n".join(ncu) + "\n")

# ---------- 2. Nakli nvidia-smi log ----------
# Base time fixed: 2026-11-28 13:15:00, har 100 ms par ek sample, total 2 second.
base = dt.datetime(2026, 11, 28, 13, 15, 0)
lines = ["timestamp, power.draw, temperature.gpu, clocks.sm, clocks.mem"]
for i in range(20):
    t = base + dt.timedelta(milliseconds=100 * i)
    busy = 1000 <= 100 * i < 1600                 # 1.0 s se 1.6 s tak "load" (busy)
    power = (58 + random.random() * 4) if busy else (27 + random.random())
    temp = 46 + (i // 4 if busy else 0)          # load mein temperature badhta hai
    sm = 1590 if busy else 585                   # load mein clock tez
    # Timestamp format: 2026/11/28 13:15:00.000 (aakhri 3 digits hi rakhne hain)
    lines.append(f"{t:%Y/%m/%d %H:%M:%S.%f}"[:-3] + f", {power:.2f}, {temp}, {sm}, 5001")
(HERE / "nvsmi_sample.csv").write_text("\n".join(lines) + "\n")

# ---------- 3. Nakle marks (runner ka output jaisa) ----------
# UTC epoch seconds, base time se.
t0 = base.replace(tzinfo=dt.timezone.utc).timestamp()
def ns(sec):
    """Base time se 'sec' second baad ka nanosecond epoch."""
    return int((t0 + sec) * 1e9)

marks = [
    "kernel,run,start_epoch_ns,end_epoch_ns",
    f"vec_add,0,{ns(1.05)},{ns(1.25)}",            # vec_add ka pehla run
    f"vec_add,1,{ns(1.30)},{ns(1.50)}",            # vec_add ka doosra run
    f"saxpy,0,{ns(1.60)},{ns(1.80)}",              # saxpy ka run
]
(HERE / "marks_sample.csv").write_text("\n".join(marks) + "\n")
print("fixtures ban gaye (SYNTHETIC data)")