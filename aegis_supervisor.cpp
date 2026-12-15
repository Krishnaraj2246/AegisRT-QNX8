#include "aegis_common.hpp"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <cstring>
#include <cerrno>
#include <algorithm>
#include <sys/neutrino.h>
#include <sys/dispatch.h>
#include <sys/syspage.h>

static inline double cycles_to_sec(uint64_t cycles, uint64_t cps) {
    return static_cast<double>(cycles) / static_cast<double>(cps);
}

int main() {
    ThreadCtl(_NTO_TCTL_RUNMASK, reinterpret_cast<void*>(static_cast<uintptr_t>(0x01)));

    name_attach_t* attach = name_attach(NULL, "aegis_sup", 0);
    if (!attach) {
        std::cerr << "[Supervisor] Failed to attach IPC name 'aegis_sup'.\n";
        return 1;
    }

    const uint64_t cps = SYSPAGE_ENTRY(qtime)->cycles_per_sec;

    const double MAX_SAFE_VEL_MPS     = 1.20;
    const double FALLBACK_VEL_MPS     = 0.45;
    const double DEGRADED_VEL_MPS     = 0.30;
    const double BRAKING_DECEL_MPS2   = 1.80;
    const double BASE_RESPONSE_TR_SEC = 0.045;
    const double STATIC_SAFETY_MARGIN = 0.25;
    const double SENSOR_PERIOD_MAX_S  = 0.060;
    const double AI_STALE_MAX_S       = 0.120;

    int state = STATE_INITIALIZING;
    int init_healthy_ticks = 0;
    int recovery_healthy_ticks = 0;
    bool recovery_authorized = false;

    uint16_t last_sensor_seq = 0;
    bool has_sensor_seq = false;
    uint64_t last_sensor_cycles = 0;

    double latest_ai_vel = 0.0;
    uint32_t last_ai_seq = 0;
    uint64_t last_ai_cycles = 0;
    int ai_scoid = -1;
    double last_obs_dist = 3.80;
    double last_veh_vel = 0.0;
    double last_wheel_rpm = 0.0;

    std::ofstream log_file("/tmp/aegis_metrics.csv");
    log_file << "seq,state,obs_dist_m,vel_mps,ai_vel_mps,approved_vel_mps,d_stop_m,req_clr_m,intervention_us,fault\n";

    std::cout << "[AegisRT-Sup] Online (Core 0 pinned). State: INITIALIZING -> logging to /tmp/aegis_metrics.csv\n";

    union {
        struct _pulse pulse;
        int msg_type;
        SensorTickMsg sensor;
        AiProposalMsg ai;
        RecoveryAuthMsg rec;
    } msg;

    struct _msg_info info{};

    while (true) {
        int rcvid = MsgReceive(attach->chid, &msg, sizeof(msg), &info);
        if (rcvid == -1) continue;

        if (rcvid == 0) {
            if (msg.pulse.code == _PULSE_CODE_DISCONNECT) {
                if (msg.pulse.scoid == ai_scoid) {
                    ai_scoid = -1;
                    last_ai_cycles = 0;
                    std::cout << "[AegisRT-Sup] FAULT: AI Controller disconnected! Switching to deterministic FALLBACK.\n";
                }
                ConnectDetach(msg.pulse.scoid);
            }
            continue;
        }

        uint64_t t_start = ClockCycles();

        if (msg.msg_type == MSG_AI_PROPOSAL) {
            ai_scoid = info.scoid;
            if (!msg.ai.force_stale_seq && msg.ai.ai_seq != last_ai_seq) {
                latest_ai_vel = msg.ai.desired_vel_mps;
                last_ai_seq = msg.ai.ai_seq;
                last_ai_cycles = t_start;
            }
            AiTelemetryReply telem{state, last_obs_dist, last_veh_vel, last_wheel_rpm};
            MsgReply(rcvid, EOK, &telem, sizeof(telem));
            continue;
        }

        if (msg.msg_type == MSG_AUTHORIZE_RECOVERY) {
            if (msg.rec.auth_code == 0xAE615001 && state == STATE_EMERGENCY_STOP) {
                recovery_authorized = true;
                recovery_healthy_ticks = 0;
                state = STATE_RECOVERY;
                std::cout << "[AegisRT-Sup] Operator authorized RECOVERY. Validating sensors before motion...\n";
            }
            MsgReply(rcvid, EOK, nullptr, 0);
            continue;
        }

        if (msg.msg_type == MSG_SENSOR_TICK) {
            const SensorTickMsg& s = msg.sensor;
            std::string fault_tag = "NONE";

            double sensor_dt_s = (last_sensor_cycles == 0) ? 0.020 : cycles_to_sec(t_start - last_sensor_cycles, cps);
            bool timing_jitter = (last_sensor_cycles != 0 && sensor_dt_s > SENSOR_PERIOD_MAX_S);
            bool stale_sensor  = (has_sensor_seq && s.seq == last_sensor_seq);
            bool hw_estop_btn  = ((s.valid_flags & 0x04) != 0);
            bool sensors_valid = ((s.valid_flags & 0x03) == 0x03) && (s.obstacle_dist_m > 0.0);

            last_sensor_cycles = t_start;
            last_sensor_seq = s.seq;
            last_obs_dist = s.obstacle_dist_m;
            last_veh_vel = s.vehicle_vel_mps;
            last_wheel_rpm = s.wheel_rpm;
            has_sensor_seq = true;

            double effective_tr = BASE_RESPONSE_TR_SEC + (timing_jitter ? (sensor_dt_s - 0.020) : 0.0);
            double d_stop = (s.vehicle_vel_mps * effective_tr) + ((s.vehicle_vel_mps * s.vehicle_vel_mps) / (2.0 * BRAKING_DECEL_MPS2));
            double v_ai_eval = std::max(0.0, latest_ai_vel);
            double d_stop_ai = (v_ai_eval * effective_tr) + ((v_ai_eval * v_ai_eval) / (2.0 * BRAKING_DECEL_MPS2));
            double req_clearance = d_stop + STATIC_SAFETY_MARGIN;

            double ai_age_s = (last_ai_cycles == 0) ? 999.0 : cycles_to_sec(t_start - last_ai_cycles, cps);
            bool ai_healthy = (last_ai_cycles != 0) && (ai_age_s <= AI_STALE_MAX_S);
            bool ai_overspeed = (latest_ai_vel > MAX_SAFE_VEL_MPS) || (latest_ai_vel < 0.0);
            bool ai_unsafe_dist = (s.obstacle_dist_m <= (d_stop_ai + STATIC_SAFETY_MARGIN)) && (latest_ai_vel > 0.05);

            int prev_state = state;

            if (hw_estop_btn || !sensors_valid || stale_sensor) {
                state = STATE_EMERGENCY_STOP;
                recovery_authorized = false;
                fault_tag = hw_estop_btn ? "MANUAL_ESTOP" : (stale_sensor ? "STALE_SENSOR_SEQ" : "INVALID_SENSOR");
            } else if (s.obstacle_dist_m <= (d_stop + 0.12)) {
                state = STATE_EMERGENCY_STOP;
                recovery_authorized = false;
                fault_tag = "COLLISION_IMMINENT";
            } else if (state == STATE_EMERGENCY_STOP) {
                fault_tag = "ESTOP_LATCHED_WAIT_AUTH";
            } else if (state == STATE_INITIALIZING) {
                if (++init_healthy_ticks >= 10) {
                    state = STATE_NORMAL;
                }
            } else if (state == STATE_RECOVERY) {
                if (recovery_authorized && !timing_jitter) {
                    if (++recovery_healthy_ticks >= 15) {
                        recovery_authorized = false;
                        state = (!ai_healthy || ai_overspeed || ai_unsafe_dist) ? STATE_FALLBACK : STATE_NORMAL;
                    }
                } else {
                    recovery_healthy_ticks = 0;
                }
            } else {
                if (timing_jitter) {
                    state = STATE_DEGRADED;
                    fault_tag = "TIMING_DEADLINE_MISS";
                } else if (!ai_healthy || ai_overspeed || ai_unsafe_dist) {
                    state = STATE_FALLBACK;
                    if (!ai_healthy) fault_tag = "AI_TIMEOUT_OR_CRASH";
                    else if (ai_overspeed) fault_tag = "AI_OVERSPEED_REJECTED";
                    else fault_tag = "AI_UNSAFE_CLEARANCE_REJECTED";
                } else {
                    state = STATE_NORMAL;
                }
            }

            ActuatorReply reply{};
            reply.sup_state = state;
            reply.d_stop_m = d_stop;
            reply.required_clr_m = req_clearance;

            switch (state) {
                case STATE_NORMAL:
                    reply.approved_vel_mps = std::min(latest_ai_vel, MAX_SAFE_VEL_MPS);
                    reply.brake_mode = BRAKE_PWM_REGULATE;
                    break;
                case STATE_FALLBACK:
                    reply.approved_vel_mps = (s.obstacle_dist_m > req_clearance + 0.20) ? FALLBACK_VEL_MPS : 0.15;
                    reply.brake_mode = BRAKE_PWM_REGULATE;
                    break;
                case STATE_DEGRADED:
                    reply.approved_vel_mps = DEGRADED_VEL_MPS;
                    reply.brake_mode = BRAKE_PWM_REGULATE;
                    break;
                case STATE_INITIALIZING:
                case STATE_RECOVERY:
                    reply.approved_vel_mps = 0.0;
                    reply.brake_mode = BRAKE_COAST;
                    break;
                case STATE_EMERGENCY_STOP:
                default:
                    reply.approved_vel_mps = 0.0;
                    reply.brake_mode = BRAKE_ACTIVE_SHORT;
                    break;
            }

            double intervention_us = static_cast<double>(ClockCycles() - t_start) * 1e6 / static_cast<double>(cps);
            reply.intervention_us = intervention_us;

            MsgReply(rcvid, EOK, &reply, sizeof(reply));

            if (state != prev_state || fault_tag != "NONE") {
                std::cout << "[AegisRT-Sup] seq=" << s.seq
                          << " State=" << state_to_str(state)
                          << " | dist=" << std::fixed << std::setprecision(2) << s.obstacle_dist_m << "m"
                          << " d_stop=" << d_stop << "m"
                          << " | AI=" << latest_ai_vel << " -> CMD=" << reply.approved_vel_mps << "m/s"
                          << " | lat=" << std::setprecision(1) << intervention_us << "us"
                          << " | Fault=" << fault_tag << "\n";
            }

            if (log_file.is_open()) {
                log_file << s.seq << "," << state_to_str(state) << ","
                         << s.obstacle_dist_m << "," << s.vehicle_vel_mps << ","
                         << latest_ai_vel << "," << reply.approved_vel_mps << ","
                         << d_stop << "," << req_clearance << ","
                         << intervention_us << "," << fault_tag << "\n";
            }
        }
    }

    name_detach(attach, 0);
    return 0;
}


