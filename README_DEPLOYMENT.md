# AegisRT QNX 8.0 + STM32F446RE Hardware Deployment Guide

## 1. Cross-Compiled Raspberry Pi 4 (aarch64le) Binaries
- aegis_supervisor_arm64: Deterministic safety envelope & state machine
- aegis_ai_planner_arm64: Zero-allocation C++17 3->16->16->1 MLP velocity planner
- aegis_bridge_arm64: 50 Hz POSIX termios UART bridge (115200 8N1, CRC-8 validated)
- aegis_recover_arm64: Operator recovery authorization utility
- stm32f446re_aegis_uart.c: STM32CubeIDE HAL USART2 transceiver + 120 ms watchdog

## 2. Wiring (Raspberry Pi 4 <-> STM32F446RE Nucleo)
- Pi 4 TX (GPIO 14 / Pin 8) -> STM32 RX (PA3 / USART2_RX)
- Pi 4 RX (GPIO 15 / Pin 10) -> STM32 TX (PA2 / USART2_TX)
- Pi 4 GND (Pin 6) -> STM32 GND (3.3V TTL logic)

## 3. Launch Sequence on Raspberry Pi 4 (QNX 8.0)
chmod +x aegis_supervisor_arm64 aegis_ai_planner_arm64 aegis_bridge_arm64 aegis_recover_arm64
on -p 25f ./aegis_supervisor_arm64 &
on -p 15f ./aegis_ai_planner_arm64 &
on -p 22f ./aegis_bridge_arm64 --uart /dev/ser1 &
