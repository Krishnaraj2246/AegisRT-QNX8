#ifndef AEGIS_COMMON_HPP
#define AEGIS_COMMON_HPP

#include <cstdint>
#include <cstddef>

enum SupervisorState : int {
    STATE_INITIALIZING   = 0,
    STATE_NORMAL         = 1,
    STATE_DEGRADED       = 2,
    STATE_FALLBACK       = 3,
    STATE_EMERGENCY_STOP = 4,
    STATE_RECOVERY       = 5
};

enum BrakeMode : int {
    BRAKE_COAST        = 0,
    BRAKE_PWM_REGULATE = 1,
    BRAKE_ACTIVE_SHORT = 2
};

enum IpcMsgType : int {
    MSG_SENSOR_TICK        = 1,
    MSG_AI_PROPOSAL        = 2,
    MSG_AUTHORIZE_RECOVERY = 3
};

struct SensorTickMsg {
    int type;
    uint16_t seq;
    double obstacle_dist_m;
    double wheel_rpm;
    double vehicle_vel_mps;
    uint8_t valid_flags;
};

struct AiProposalMsg {
    int type;
    uint32_t ai_seq;
    double desired_vel_mps;
    bool force_stale_seq;
};

struct RecoveryAuthMsg {
    int type;
    uint32_t auth_code;
};

struct AiTelemetryReply {
    int sup_state;
    double obstacle_dist_m;
    double vehicle_vel_mps;
    double wheel_rpm;
};

struct ActuatorReply {
    int sup_state;
    double approved_vel_mps;
    int brake_mode;
    double d_stop_m;
    double required_clr_m;
    double intervention_us;
};

inline const char* state_to_str(int s) {
    switch (s) {
        case STATE_INITIALIZING:   return "INITIALIZING";
        case STATE_NORMAL:         return "NORMAL";
        case STATE_DEGRADED:       return "DEGRADED";
        case STATE_FALLBACK:       return "FALLBACK";
        case STATE_EMERGENCY_STOP: return "EMERGENCY_STOP";
        case STATE_RECOVERY:       return "RECOVERY";
        default:                   return "UNKNOWN";
    }
}

inline uint8_t compute_crc8(const char* data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint8_t>(data[i]);
        for (int b = 0; b < 8; ++b) {
            crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x07)
                               : static_cast<uint8_t>(crc << 1);
        }
    }
    return crc;
}

#endif

