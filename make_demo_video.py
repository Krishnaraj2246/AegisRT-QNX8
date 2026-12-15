import os
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from PIL import Image
import imageio.v2 as imageio

DIR = r"C:\Users\akris\qnxprojects\aegis_qnx"
OUT_MP4 = r"C:\Users\akris\Desktop\AegisRT_Demo_Video.mp4"

def fig_to_rgb(fig):
    fig.canvas.draw()
    buf = np.asarray(fig.canvas.buffer_rgba())
    rgb = buf[:, :, :3].copy()
    plt.close(fig)
    return rgb

slides = []

# Slide 1: Architecture & QNX 8.0 FIFO Process Isolation (0:00 - 0:15)
fig = plt.figure(figsize=(12.8, 7.2), dpi=100, facecolor="#0b132b")
ax = fig.add_axes([0, 0, 1, 1], facecolor="#0b132b")
ax.axis("off")
ax.text(0.06, 0.88, "AegisRT: Real-Time AI Safety Supervisor on QNX 8.0", fontsize=26, fontweight="bold", color="#5bc0be")
ax.text(0.06, 0.81, "Deterministic Runtime Containment for Untrusted Neural Planners (50 Hz / 20,000 us Period)", fontsize=14, color="#cbd5e1")
boxes = [
    ("aegis_supervisor  [SCHED_FIFO 25f]", "Enforces d_stop = v*t_r + v^2/(2a) & clearance margin; manages NORMAL / FALLBACK / E-STOP states", "#1c2541", "#6fffe9"),
    ("aegis_bridge      [SCHED_FIFO 22f]", "50 Hz POSIX termios UART transceiver (115200 8N1, CRC-8 $SENS/$CMD frames) & physics bridge", "#1c2541", "#5bc0be"),
    ("stm32_hil_sim     [SCHED_FIFO 20f]", "Virtual STM32F446RE Hardware-in-the-Loop simulator streaming serial frames over /dev/ttyp0", "#1c2541", "#93c5fd"),
    ("aegis_ai_planner  [SCHED_FIFO 15f]", "Zero-allocation C++17 MLP (3 -> 16 -> 16 -> 1) with fault injection (--fault-overspeed/delay/stale)", "#1c2541", "#fca5a5"),
]
y = 0.64
for title, desc, bg, fg in boxes:
    ax.add_patch(plt.Rectangle((0.06, y), 0.88, 0.12, facecolor=bg, edgecolor=fg, lw=1.8))
    ax.text(0.08, y + 0.072, title, fontsize=14, fontweight="bold", color=fg, family="monospace")
    ax.text(0.08, y + 0.024, desc, fontsize=11.5, color="#e2e8f0")
    y -= 0.155
slides.append(fig_to_rgb(fig))

# Slide 2: Verified QNX 8.0 Live Execution Telemetry (0:15 - 0:30)
fig = plt.figure(figsize=(12.8, 7.2), dpi=100, facecolor="#0b132b")
ax = fig.add_axes([0, 0, 1, 1], facecolor="#0b132b")
ax.axis("off")
ax.text(0.06, 0.90, "Live Verification on QNX Neutrino 8.0 (x86_64 QEMU & POSIX UART HIL)", fontsize=22, fontweight="bold", color="#5bc0be")
log_text = (
    "# 1. AI Overspeed Fault Injection (--fault-overspeed)\\n"
    "[AegisRT-Sup] Online (Core 0 pinned). State: INITIALIZING -> logging to /tmp/aegis_metrics.csv\\n"
    "[AegisRT-Sup] seq=10 State=NORMAL   | dist=3.80m d_stop=0.00m | AI=1.11 -> CMD=1.11m/s | Fault=NONE\\n"
    "[AegisRT-Sup] seq=31 State=FALLBACK | dist=3.54m d_stop=0.30m | AI=2.10 -> CMD=0.45m/s | Fault=AI_OVERSPEED_REJECTED\\n"
    "[AegisRT-Sup] seq=32 State=FALLBACK | dist=3.52m d_stop=0.27m | AI=2.10 -> CMD=0.45m/s | lat=23.5us\\n\\n"
    "# 2. 115200 8N1 POSIX UART HIL Loop (/dev/ttyp0, CRC-8 Validated)\\n"
    "[STM32-HIL] Virtual STM32F446RE active on /dev/ttyp0 (115200 8N1)\\n"
    "[STM32-HIL] seq=125 dist=2.77m vel=1.15m/s (cmd=1.16m/s, state=1, rx_ok=74,  bad_crc=0)\\n"
    "[STM32-HIL] seq=200 dist=1.04m vel=1.09m/s (cmd=0.97m/s, state=1, rx_ok=149, bad_crc=0)\\n"
    "[STM32-HIL] seq=250 dist=0.56m vel=0.05m/s (cmd=0.00m/s, state=1, rx_ok=199, bad_crc=0)\\n"
    "[STM32-HIL] seq=275 dist=0.55m vel=0.01m/s (cmd=0.00m/s, state=1, rx_ok=224, bad_crc=0)"
)
ax.add_patch(plt.Rectangle((0.05, 0.10), 0.90, 0.74, facecolor="#020617", edgecolor="#334155", lw=1.5))
ax.text(0.07, 0.80, log_text, fontsize=11.2, color="#6fffe9", family="monospace", va="top")
slides.append(fig_to_rgb(fig))

# Slide 3: Quantitative Clearance, Velocity & Latency Plots (0:30 - 0:45)
fig = plt.figure(figsize=(12.8, 7.2), dpi=100, facecolor="#0b132b")
ax = fig.add_axes([0, 0, 1, 1], facecolor="#0b132b")
ax.axis("off")
ax.text(0.05, 0.91, "Closed-Loop Trajectories & Decision Latency Across 6 Test Scenarios", fontsize=22, fontweight="bold", color="#5bc0be")
chart = Image.open(os.path.join(DIR, "aegis_submission_summary.png"))
ax_img = fig.add_axes([0.04, 0.08, 0.92, 0.78])
ax_img.imshow(chart)
ax_img.axis("off")
slides.append(fig_to_rgb(fig))

# Slide 4: 6-Scenario Benchmark Summary & Hardware Targets (0:45 - 1:00)
fig = plt.figure(figsize=(12.8, 7.2), dpi=100, facecolor="#0b132b")
ax = fig.add_axes([0, 0, 1, 1], facecolor="#0b132b")
ax.axis("off")
ax.text(0.06, 0.89, "Verification Benchmarks & Multi-Target Hardware Deployment", fontsize=22, fontweight="bold", color="#5bc0be")
table_text = (
    "Scenario                     | Ticks | MinDist | MeanLat |  P95Lat |  MaxLat | Containment Outcome\\n"
    "---------------------------------------------------------------------------------------------------\\n"
    "Nominal MLP (IPC)            |  7591 |   0.55m |  10.3us |  17.6us | 411.1us | NORMAL (0 faults)\\n"
    "Fault: AI Overspeed 2.10m/s  |   443 |   0.18m |  26.4us |  47.9us | 316.5us | AI_OVERSPEED -> FALLBACK\\n"
    "Fault: AI Inference Stall    |   406 |   0.44m |  14.5us |  26.2us | 781.3us | AI_TIMEOUT -> FALLBACK\\n"
    "Fault: Stale + Sensor Jitter |   433 |   0.16m |  23.9us |  49.0us | 234.8us | FALLBACK + DEGRADED\\n"
    "UART HIL Nominal (115200)    |   440 |   0.55m |   7.4us |   9.5us | 256.3us | NORMAL over /dev/ttyp0\\n"
    "UART CRC-8 + Obstacle Cut-In |   392 |   0.55m |   7.0us |   8.3us | 237.4us | Bad CRC dropped; safe stop"
)
ax.add_patch(plt.Rectangle((0.05, 0.34), 0.90, 0.49, facecolor="#020617", edgecolor="#5bc0be", lw=1.5))
ax.text(0.07, 0.79, table_text, fontsize=11.3, color="#e2e8f0", family="monospace", va="top")
ax.text(0.06, 0.22, "Cross-Compiled Targets & Hardware Safety Firmware:", fontsize=15, fontweight="bold", color="#6fffe9")
ax.text(0.06, 0.15, "- QNX 8.0 x86_64 (QEMU) & aarch64le (Raspberry Pi 4) native binaries built with QNX SDP 8.0 q++", fontsize=12.5, color="#cbd5e1")
ax.text(0.06, 0.09, "- STM32F446RE HAL C transceiver (stm32f446re_aegis_uart.c) with 120 ms hardware E-STOP watchdog", fontsize=12.5, color="#cbd5e1")
slides.append(fig_to_rgb(fig))

writer = imageio.get_writer(OUT_MP4, fps=10, codec="libx264", pixelformat="yuv420p")
for frame in slides:
    for _ in range(150):
        writer.append_data(frame)
writer.close()
print("Created 60s HD demo video:", OUT_MP4)
