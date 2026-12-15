import csv
import os
from collections import Counter

RUNS = [
    ("Nominal MLP",       "metrics_nn_nominal.csv"),
    ("Fault: Overspeed",  "metrics_fault_overspeed.csv"),
    ("Fault: Delay",      "metrics_fault_delay.csv"),
    ("Fault: Stale+Jit",  "metrics_fault_stale.csv"), ("UART HIL Nominal", "metrics_uart_hil.csv"), ("UART CRC+CutIn", "metrics_uart_fault.csv"),
]

def pick_col(headers, candidates):
    lower_map = {h.strip().lower(): h for h in headers}
    for c in candidates:
        for k, orig in lower_map.items():
            if c in k:
                return orig
    return None

def percentile(sorted_vals, p):
    if not sorted_vals:
        return 0.0
    idx = min(len(sorted_vals) - 1, int(round((p / 100.0) * (len(sorted_vals) - 1))))
    return sorted_vals[idx]

print("\n=== AegisRT QNX 8.0 Fault-Injection Benchmark Summary ===\n")
header_fmt = "{:<18} | {:>6} | {:>9} | {:>8} | {:>8} | {:>8} | {:>8} | {}"
print(header_fmt.format("Scenario", "Ticks", "MinDist", "MeanLat", "P95Lat", "P99Lat", "MaxLat", "States & Faults"))
print("-" * 115)

for label, fname in RUNS:
    path = os.path.join(r"C:\Users\akris\qnxprojects\aegis_qnx", fname)
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        reader = csv.DictReader(f)
        rows = list(reader)

        c_state = pick_col(reader.fieldnames, ["state"])
        c_dist  = pick_col(reader.fieldnames, ["dist"])
        c_lat   = pick_col(reader.fieldnames, ["lat", "_us", "exec", "decision", "proc", "duration"])
        c_fault = pick_col(reader.fieldnames, ["fault"])

        states, faults, dists, lats = Counter(), Counter(), [], []
        for r in rows:
            if c_state and r.get(c_state):
                states[r[c_state].strip()] += 1
            if c_fault and r.get(c_fault):
                flt = r[c_fault].strip()
                if flt and flt != "NONE":
                    faults[flt] += 1
            if c_dist and r.get(c_dist):
                try:
                    dists.append(float(r[c_dist].replace("m", "").strip()))
                except ValueError:
                    pass
            if c_lat and r.get(c_lat):
                try:
                    lats.append(float(r[c_lat].replace("us", "").strip()))
                except ValueError:
                    pass

        lats.sort()
        min_d  = min(dists) if dists else 0.0
        mean_l = sum(lats) / len(lats) if lats else 0.0
        p95_l  = percentile(lats, 95)
        p99_l  = percentile(lats, 99)
        max_l  = lats[-1] if lats else 0.0

        state_str = ", ".join(f"{k}:{v}" for k, v in states.items())
        fault_str = ", ".join(f"{k}:{v}" for k, v in faults.items()) or "NONE"
        print(header_fmt.format(
            label, len(rows), f"{min_d:.2f}m",
            f"{mean_l:.1f}us", f"{p95_l:.1f}us", f"{p99_l:.1f}us", f"{max_l:.1f}us",
            f"[{state_str}] | Faults=[{fault_str}]"
        ))
print()

