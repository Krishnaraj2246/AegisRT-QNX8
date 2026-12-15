# AegisRT: Deterministic Real-Time Safety Supervisor for Autonomous Robotics on QNX 8.0

AegisRT isolates an untrusted C++17 neural-network velocity planner (`3 -> 16 -> 16 -> 1` zero-allocation MLP) behind a deterministic QNX Neutrino 8.0 safety supervisor enforcing physical stopping-distance envelopes at 50 Hz.

## System Architecture & FIFO Scheduling
- **`aegis_supervisor` (FIFO Priority `25f`):** Enforces stopping distance `d_stop = v * t_r + v^2 / (2 * a)`, manages deterministic state transitions (`INITIALIZING`, `NORMAL`, `FALLBACK`, `DEGRADED`, `EMERGENCY_STOP`, `RECOVERY`), and logs telemetry to CSV.
- **`aegis_bridge` (FIFO Priority `22f`):** 50 Hz POSIX `termios` UART transceiver (`115200 8N1`, CRC-8 validated `$SENS` / `$CMD` frames) and QEMU physics bridge.
- **`stm32_hil_sim` (FIFO Priority `20f`):** Virtual STM32F446RE Hardware-in-the-Loop simulator streaming `$SENS` frames over a QNX pseudo-terminal (`/dev/ttyp0`).
- **`aegis_ai_planner` (FIFO Priority `15f`):** Zero-allocation C++17 MLP velocity planner (`aegis_weights.hpp`) with fault-injection flags (`--fault-overspeed`, `--fault-delay`, `--fault-stale`).
- **`aegis_recover`:** Operator authorization utility to transition latched `EMERGENCY_STOP` states into `RECOVERY`.

## Verified Benchmark Summary (QNX 8.0, 50 Hz = 20,000 us Period)
| Scenario | Ticks | Min Clearance | Mean Latency | P95 Latency | Max Latency | Containment Result |
| :--- | ---: | ---: | ---: | ---: | ---: | :--- |
| Nominal MLP (IPC) | 7,591 | 0.55 m | 10.3 us | 17.6 us | 411.1 us | `NORMAL` (0 faults) |
| Fault: AI Overspeed | 443 | 0.18 m | 26.4 us | 47.9 us | 316.5 us | `AI_OVERSPEED_REJECTED` -> `FALLBACK` |
| Fault: Inference Stall | 406 | 0.44 m | 14.5 us | 26.2 us | 781.3 us | `AI_TIMEOUT_OR_CRASH` -> `FALLBACK` |
| Fault: Stale + Jitter | 433 | 0.16 m | 23.9 us | 49.0 us | 234.8 us | `FALLBACK` + `DEGRADED` |
| UART HIL Nominal (115200 8N1) | 440 | 0.55 m | 7.4 us | 9.5 us | 256.3 us | `NORMAL` over `/dev/ttyp0` |
| UART CRC-8 + Obstacle Cut-In | 392 | 0.55 m | 7.0 us | 8.3 us | 237.4 us | Bad CRC dropped; safe stop |

## Quick Start
1. **Build (`x86_64` + `aarch64le`):** Run `powershell -ExecutionPolicy Bypass -File .\build.ps1` on Windows with QNX SDP 8.0 installed (or `make all` on POSIX).
2. **Run UART HIL Simulation on QNX 8.0:**
   ```sh
   on -p 25f ./aegis_supervisor &
   on -p 15f ./aegis_ai_planner &
   on -p 20f ./stm32_hil_sim &
   on -p 22f ./aegis_bridge --uart $(cat /tmp/aegis_uart_dev) &
   ```
3. **Hardware Deployment (Raspberry Pi 4 + STM32F446RE):** See `README_DEPLOYMENT.md` and `stm32f446re_aegis_uart.c`.
