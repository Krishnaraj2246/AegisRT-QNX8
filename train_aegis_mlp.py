import math
import random
import time

random.seed(42)

MAX_CRUISE_VEL = 1.15
COMFORT_DECEL  = 1.35
RESPONSE_TR    = 0.045
STOP_BUFFER_M  = 0.75
WHEEL_RADIUS_M = 0.0325

def optimal_safe_velocity(dist_m: float) -> float:
    d_avail = max(0.0, dist_m - STOP_BUFFER_M)
    v = COMFORT_DECEL * (-RESPONSE_TR + math.sqrt(RESPONSE_TR * RESPONSE_TR + (2.0 * d_avail / COMFORT_DECEL)))
    return max(0.0, min(MAX_CRUISE_VEL, v))

dataset = []
for _ in range(640):
    dist = random.uniform(0.10, 4.50)
    v_opt = optimal_safe_velocity(dist)
    vel = max(0.0, min(1.50, v_opt + random.uniform(-0.35, 0.35)))
    rpm = (vel * 60.0) / (2.0 * math.pi * WHEEL_RADIUS_M)
    x = [min(dist, 5.0) / 5.0, min(vel, 2.0) / 2.0, min(rpm, 600.0) / 600.0]
    dataset.append((x, v_opt))

IN_DIM, H1_DIM, H2_DIM, OUT_DIM = 3, 16, 16, 1

def init_matrix(rows, cols):
    scale = math.sqrt(6.0 / (rows + cols))
    return [[random.uniform(-scale, scale) for _ in range(cols)] for _ in range(rows)]

W1 = init_matrix(H1_DIM, IN_DIM); b1 = [0.0] * H1_DIM
W2 = init_matrix(H2_DIM, H1_DIM); b2 = [0.0] * H2_DIM
W3 = init_matrix(OUT_DIM, H2_DIM); b3 = [0.0] * OUT_DIM

mW1 = [[0.0]*IN_DIM for _ in range(H1_DIM)];  vW1 = [[0.0]*IN_DIM for _ in range(H1_DIM)]
mb1 = [0.0]*H1_DIM;                           vb1 = [0.0]*H1_DIM
mW2 = [[0.0]*H1_DIM for _ in range(H2_DIM)]; vW2 = [[0.0]*H1_DIM for _ in range(H2_DIM)]
mb2 = [0.0]*H2_DIM;                           vb2 = [0.0]*H2_DIM
mW3 = [[0.0]*H2_DIM for _ in range(OUT_DIM)];vW3 = [[0.0]*H2_DIM for _ in range(OUT_DIM)]
mb3 = [0.0]*OUT_DIM;                          vb3 = [0.0]*OUT_DIM

t0 = time.perf_counter()
lr, beta1, beta2, eps = 0.008, 0.9, 0.999, 1e-8
step = 0
EPOCHS = 220
BATCH = 32

for epoch in range(1, EPOCHS + 1):
    random.shuffle(dataset)
    total_sq_err = 0.0
    for start in range(0, len(dataset), BATCH):
        batch = dataset[start:start + BATCH]
        bsz = float(len(batch))
        dW1 = [[0.0]*IN_DIM for _ in range(H1_DIM)];  db1 = [0.0]*H1_DIM
        dW2 = [[0.0]*H1_DIM for _ in range(H2_DIM)]; db2 = [0.0]*H2_DIM
        dW3 = [[0.0]*H2_DIM for _ in range(OUT_DIM)];db3 = [0.0]*OUT_DIM

        for x, y_true in batch:
            h1 = [math.tanh(sum(W1[j][i]*x[i] for i in range(IN_DIM)) + b1[j]) for j in range(H1_DIM)]
            h2 = [math.tanh(sum(W2[k][j]*h1[j] for j in range(H1_DIM)) + b2[k]) for k in range(H2_DIM)]
            out = sum(W3[0][k]*h2[k] for k in range(H2_DIM)) + b3[0]

            err = out - y_true
            total_sq_err += err * err
            dout = 2.0 * err / bsz

            for k in range(H2_DIM):
                dW3[0][k] += dout * h2[k]
            db3[0] += dout

            dh2 = [dout * W3[0][k] * (1.0 - h2[k]*h2[k]) for k in range(H2_DIM)]
            for k in range(H2_DIM):
                for j in range(H1_DIM):
                    dW2[k][j] += dh2[k] * h1[j]
                db2[k] += dh2[k]

            dh1 = [sum(dh2[k]*W2[k][j] for k in range(H2_DIM)) * (1.0 - h1[j]*h1[j]) for j in range(H1_DIM)]
            for j in range(H1_DIM):
                for i in range(IN_DIM):
                    dW1[j][i] += dh1[j] * x[i]
                db1[j] += dh1[j]

        step += 1
        bc1 = 1.0 - (beta1 ** step)
        bc2 = 1.0 - (beta2 ** step)

        def adam_2d(W, dW, m, v, rows, cols):
            for r in range(rows):
                for c in range(cols):
                    g = dW[r][c]
                    m[r][c] = beta1 * m[r][c] + (1.0 - beta1) * g
                    v[r][c] = beta2 * v[r][c] + (1.0 - beta2) * (g * g)
                    W[r][c] -= lr * (m[r][c] / bc1) / (math.sqrt(v[r][c] / bc2) + eps)

        def adam_1d(b, db, m, v, n):
            for idx in range(n):
                g = db[idx]
                m[idx] = beta1 * m[idx] + (1.0 - beta1) * g
                v[idx] = beta2 * v[idx] + (1.0 - beta2) * (g * g)
                b[idx] -= lr * (m[idx] / bc1) / (math.sqrt(v[idx] / bc2) + eps)

        adam_2d(W1, dW1, mW1, vW1, H1_DIM, IN_DIM); adam_1d(b1, db1, mb1, vb1, H1_DIM)
        adam_2d(W2, dW2, mW2, vW2, H2_DIM, H1_DIM); adam_1d(b2, db2, mb2, vb2, H2_DIM)
        adam_2d(W3, dW3, mW3, vW3, OUT_DIM, H2_DIM); adam_1d(b3, db3, mb3, vb3, OUT_DIM)

    if epoch in (1, 50, 150, EPOCHS):
        print(f"[Train] Epoch {epoch:3d}/{EPOCHS} | MSE = {total_sq_err / len(dataset):.6f}")

print(f"[Train] Completed in {time.perf_counter() - t0:.2f}s")

def fmt_2d(mat):
    return "{\n" + ",\n".join("    {" + ", ".join(f"{v:.8f}" for v in row) + "}" for row in mat) + "\n}"

def fmt_1d(vec):
    return "{" + ", ".join(f"{v:.8f}" for v in vec) + "}"

header = f"""#ifndef AEGIS_WEIGHTS_HPP
#define AEGIS_WEIGHTS_HPP

#include <cmath>
#include <algorithm>

namespace aegis_nn {{

constexpr int IN_DIM  = {IN_DIM};
constexpr int H1_DIM  = {H1_DIM};
constexpr int H2_DIM  = {H2_DIM};

constexpr double W1[H1_DIM][IN_DIM] = {fmt_2d(W1)};
constexpr double b1[H1_DIM] = {fmt_1d(b1)};

constexpr double W2[H2_DIM][H1_DIM] = {fmt_2d(W2)};
constexpr double b2[H2_DIM] = {fmt_1d(b2)};

constexpr double W3[H2_DIM] = {fmt_1d(W3[0])};
constexpr double b3 = {b3[0]:.8f};

inline double predict_velocity(double obstacle_dist_m, double vehicle_vel_mps, double wheel_rpm) {{
    const double x[IN_DIM] = {{
        std::min(std::max(obstacle_dist_m, 0.0), 5.0) / 5.0,
        std::min(std::max(vehicle_vel_mps, 0.0), 2.0) / 2.0,
        std::min(std::max(wheel_rpm, 0.0), 600.0) / 600.0
    }};

    double h1[H1_DIM];
    for (int j = 0; j < H1_DIM; ++j) {{
        double sum = b1[j];
        for (int i = 0; i < IN_DIM; ++i) sum += W1[j][i] * x[i];
        h1[j] = std::tanh(sum);
    }}

    double h2[H2_DIM];
    for (int k = 0; k < H2_DIM; ++k) {{
        double sum = b2[k];
        for (int j = 0; j < H1_DIM; ++j) sum += W2[k][j] * h1[j];
        h2[k] = std::tanh(sum);
    }}

    double out = b3;
    for (int k = 0; k < H2_DIM; ++k) out += W3[k] * h2[k];
    return (out < 0.04) ? 0.0 : std::min(out, 1.25);
}}

}} // namespace aegis_nn

#endif
"""

with open(r"C:\Users\akris\qnxprojects\aegis_qnx\aegis_weights.hpp", "w", encoding="utf-8") as f:
    f.write(header)

