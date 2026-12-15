import matplotlib.pyplot as plt
from PIL import Image
fig = plt.figure(figsize=(12, 8), dpi=100, facecolor="#0b132b")
ax = fig.add_axes([0, 0, 1, 1], facecolor="#0b132b")
ax.axis("off")
ax.text(0.06, 0.86, "AegisRT", fontsize=44, fontweight="bold", color="#5bc0be")
ax.text(0.06, 0.77, "Deterministic Real-Time AI Safety Supervisor on QNX Neutrino 8.0", fontsize=18, color="#ffffff")
ax.text(0.06, 0.69, "FIFO Priorities: Supervisor (25f) | UART Bridge (22f) | STM32 HIL (20f) | C++17 MLP (15f)", fontsize=13, color="#9fb3c8")
ax.text(0.06, 0.62, "Verified: 7.0 - 26.4 us Mean Decision Latency @ 50 Hz  |  x86_64 + ARM64 + STM32F446RE", fontsize=13, color="#6fffe9")
chart = Image.open(r"C:\Users\akris\qnxprojects\aegis_qnx\aegis_submission_summary.png")
ax_img = fig.add_axes([0.05, 0.06, 0.90, 0.50])
ax_img.imshow(chart)
ax_img.axis("off")
out = r"C:\Users\akris\qnxprojects\aegis_qnx\aegis_thumbnail_3x2.png"
plt.savefig(out, facecolor="#0b132b")
print("Saved 3:2 thumbnail:", out)
