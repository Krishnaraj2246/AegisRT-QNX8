/*
 * stm32f446re_aegis_uart.c
 * STM32F446RE HAL UART2 (115200 8N1) transceiver for AegisRT QNX Supervisor
 * Frame TX: $SENS,<seq>,<dist_cm>,<rpm>,<vel>,<flags>,<fault>*<CRC8>\r\n
 * Frame RX: $CMD,<seq>,<sup_state>,<approved_vel_mps>,<brake_mode>*<CRC8>\r\n
 */
#include "main.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>

extern UART_HandleTypeDef huart2; /* Configure USART2 at 115200 8N1 in CubeMX */

typedef struct {
    uint32_t seq;
    int      sup_state;
    float    approved_vel_mps;
    int      brake_mode;
    uint32_t last_rx_tick_ms;
    bool     estop_latched;
} AegisActuatorCmd_t;

static AegisActuatorCmd_t g_cmd = {0, 0, 0.0f, 1, 0, true};
static char g_rx_line[128];
static uint8_t g_rx_idx = 0;
static uint8_t g_rx_byte = 0;

uint8_t Aegis_ComputeCRC8(const char *data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint8_t)data[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

void Aegis_UART_StartRX(void) {
    HAL_UART_Receive_IT(&huart2, &g_rx_byte, 1);
}

static void Aegis_ParseCmdLine(const char *line) {
    if (line[0] != '$') return;
    const char *star = strrchr(line, '*');
    if (!star || (star - line) <= 1) return;

    unsigned int rx_crc = 0;
    if (sscanf(star + 1, "%2x", &rx_crc) != 1) return;

    uint8_t calc_crc = Aegis_ComputeCRC8(line + 1, (size_t)(star - (line + 1)));
    if ((uint8_t)rx_crc != calc_crc) return;

    unsigned int seq = 0;
    int state = 0, brake = 1;
    float vel = 0.0f;
    if (sscanf(line + 1, "CMD,%u,%d,%f,%d", &seq, &state, &vel, &brake) == 4) {
        g_cmd.seq = seq;
        g_cmd.sup_state = state;
        g_cmd.approved_vel_mps = vel;
        g_cmd.brake_mode = brake;
        g_cmd.last_rx_tick_ms = HAL_GetTick();
        g_cmd.estop_latched = (state == 4 || brake == 1);
    }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART2) {
        if (g_rx_byte == '\n') {
            g_rx_line[g_rx_idx] = '\0';
            if (g_rx_idx > 0 && g_rx_line[g_rx_idx - 1] == '\r') {
                g_rx_line[g_rx_idx - 1] = '\0';
            }
            Aegis_ParseCmdLine(g_rx_line);
            g_rx_idx = 0;
        } else if (g_rx_idx < sizeof(g_rx_line) - 1) {
            g_rx_line[g_rx_idx++] = (char)g_rx_byte;
        } else {
            g_rx_idx = 0;
        }
        HAL_UART_Receive_IT(&huart2, &g_rx_byte, 1);
    }
}

/* Call at 50 Hz (every 20 ms) from TIMx interrupt or RTOS task */
void Aegis_ControlTick_50Hz(uint32_t seq, float dist_cm, float wheel_rpm, float vel_mps, uint8_t valid_flags) {
    char payload[96];
    char frame[128];

    int plen = snprintf(payload, sizeof(payload), "SENS,%lu,%.1f,%.1f,%.3f,%u,0",
                        (unsigned long)seq, dist_cm, wheel_rpm, vel_mps, (unsigned int)valid_flags);
    uint8_t crc = Aegis_ComputeCRC8(payload, (size_t)plen);
    int flen = snprintf(frame, sizeof(frame), "$%s*%02X\r\n", payload, crc);
    HAL_UART_Transmit(&huart2, (uint8_t *)frame, (uint16_t)flen, 10);

    /* Hardware watchdog: latch E-STOP if QNX supervisor frames stop for > 120 ms */
    if ((HAL_GetTick() - g_cmd.last_rx_tick_ms) > 120U) {
        g_cmd.estop_latched = true;
        g_cmd.approved_vel_mps = 0.0f;
        g_cmd.brake_mode = 1;
    }

    if (g_cmd.estop_latched) {
        /* Apply active short-circuit / dynamic braking on motor driver */
    } else {
        /* Command closed-loop wheel velocity controller with g_cmd.approved_vel_mps */
    }
}
