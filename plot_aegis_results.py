import csv, os
import matplotlib.pyplot as plt
DIR = r"C:\Users\akris\qnxprojects\aegis_qnx"
def pick_col(headers, cands):
    lm = {h.strip().lower(): h for h in headers}
    for c in cands:
        for k, orig in lm.items():
            if c in k: return orig
    return None
def load_series(fname):
    dists, vels, lats = [], [], []
    with open(os.path.join(DIR, fname), "r", encoding="utf-8", errors="replace") as f:
        r = csv.DictReader(f)
        cd = pick_col(r.fieldnames, ["dist"])
        cv = pick_col(r.fieldnames, ["cmd", "approved", "vel"])
        cl = pick_col(r.fieldnames, ["lat", "_us", "exec", "decision", "proc", "duration"])
        for row in r:
            try:
                if cd and row.get(cd): dists.append(float(row[cd].replace("m", "").strip()))
                if cv and row.get(cv): vels.append(float(row[cv].replace("m/s", "").strip()))
                if cl and row.get(cl): lats.append(float(row[cl].replace("us", "").strip()))
            except ValueError: pass
    return dists, vels, lats
nom_d, nom_v, nom_l = load_series("metrics_nn_nominal.csv")
ovr_d, ovr_v, ovr_l = load_series("metrics_fault_overspeed.csv")
dly_d, dly_v, dly_l = load_series("metrics_fault_delay.csv")
stl_d, stl_v, stl_l = load_series("metrics_fault_stale.csv")
uhl_d, uhl_v, uhl_l = load_series("metrics_uart_hil.csv")
ufr_d, ufr_v, ufr_l = load_series("metrics_uart_fault.csv")
try: plt.style.use("seaborn-v0_8-darkgrid")
except Exception: pass
fig, axes = plt.subplots(1, 3, figsize=(16, 4.8), dpi=160)
ax = axes[0]
ax.plot([i*0.02 for i in range(min(350, len(nom_d)))], nom_d[:350], label="Nominal MLP (IPC)", lw=2.2, color="#1f77b4")
ax.plot([i*0.02 for i in range(min(350, len(uhl_d)))], uhl_d[:350], label="UART HIL (115200 8N1)", lw=2.0, ls="--", color="#2ca02c")
ax.plot([i*0.02 for i in range(min(350, len(ovr_d)))], ovr_d[:350], label="Fault: AI Overspeed", lw=2.0, color="#d62728")
ax.axhline(0.0, color="black", lw=1.0, ls=":")
ax.set_title("Obstacle Clearance vs. Time"); ax.set_xlabel("Time (s)"); ax.set_ylabel("Distance (m)"); ax.legend(fontsize=8.5); ax.grid(True, alpha=0.3)
ax = axes[1]
ax.plot([i*0.02 for i in range(min(350, len(nom_v)))], nom_v[:350], label="Nominal MLP Command", lw=2.2, color="#1f77b4")
ax.plot([i*0.02 for i in range(min(350, len(ovr_v)))], ovr_v[:350], label="Overspeed Clamped (FALLBACK)", lw=2.0, color="#d62728")
ax.plot([i*0.02 for i in range(min(350, len(dly_v)))], dly_v[:350], label="Inference Stall Containment", lw=1.8, color="#ff7f0e")
ax.set_title("Supervisor Approved Velocity"); ax.set_xlabel("Time (s)"); ax.set_ylabel("Velocity (m/s)"); ax.legend(fontsize=8.5); ax.grid(True, alpha=0.3)
ax = axes[2]
labels = ["Nominal\nMLP", "Fault:\nOverspeed", "Fault:\nDelay", "Fault:\nStale+Jit", "UART HIL\nNominal", "UART CRC\n+CutIn"]
all_l = [nom_l, ovr_l, dly_l, stl_l, uhl_l, ufr_l]
means = [sum(x)/len(x) if x else 0 for x in all_l]
p95s  = [sorted(x)[int(0.95*(len(x)-1))] if x else 0 for x in all_l]
xp = range(len(labels))
ax.bar([p-0.18 for p in xp], means, width=0.35, label="Mean Latency (us)", color="#1f77b4")
ax.bar([p+0.18 for p in xp], p95s, width=0.35, label="P95 Latency (us)", color="#ff7f0e")
ax.set_title("Supervisor Decision Latency (50 Hz)"); ax.set_xticks(list(xp)); ax.set_xticklabels(labels, fontsize=8); ax.set_ylabel("Latency (us)"); ax.legend(fontsize=8.5); ax.grid(True, alpha=0.3)
plt.suptitle("AegisRT QNX 8.0 Deterministic Safety Supervisor — Verification Summary", fontsize=13, fontweight="bold")
plt.tight_layout()
out_path = os.path.join(DIR, "aegis_submission_summary.png")
plt.savefig(out_path)
print("Saved:", out_path)
