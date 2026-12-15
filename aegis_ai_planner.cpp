#include "aegis_common.hpp"
#include "aegis_weights.hpp"
#include <iostream>
#include <iomanip>
#include <string>
#include <unistd.h>
#include <sys/neutrino.h>
#include <sys/dispatch.h>

int main(int argc, char* argv[]) {
    bool fault_overspeed = false;
    bool fault_delay     = false;
    bool fault_stale     = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--fault-overspeed") fault_overspeed = true;
        else if (arg == "--fault-delay") fault_delay = true;
        else if (arg == "--fault-stale") fault_stale = true;
    }

    int coid = name_open("aegis_sup", 0);
    if (coid == -1) {
        std::cerr << "[AegisRT-AI] Cannot connect to 'aegis_sup'.\n";
        return 1;
    }

    std::cout << "[AegisRT-AI] Trained MLP Planner active"
              << (fault_overspeed ? " [FAULT: OVERSPEED]" : "")
              << (fault_delay ? " [FAULT: INFERENCE DELAY]" : "")
              << (fault_stale ? " [FAULT: STALE SEQ]" : "") << "\n";

    AiTelemetryReply telem{STATE_INITIALIZING, 3.80, 0.0, 0.0};
    uint32_t seq = 1;

    while (true) {
        if (fault_delay && (seq % 40 == 25)) {
            std::cout << "[AegisRT-AI] Injecting 180ms inference stall...\n";
            usleep(180000);
        }

        double nn_vel = aegis_nn::predict_velocity(
            telem.obstacle_dist_m, telem.vehicle_vel_mps, telem.wheel_rpm);

        AiProposalMsg prop{};
        prop.type = MSG_AI_PROPOSAL;
        prop.ai_seq = seq;
        prop.force_stale_seq = (fault_stale && seq > 30);
        prop.desired_vel_mps = (fault_overspeed && seq > 25) ? 2.10 : nn_vel;

        if (MsgSend(coid, &prop, sizeof(prop), &telem, sizeof(telem)) != 0) {
            std::cerr << "[AegisRT-AI] Lost connection to supervisor.\n";
            break;
        }

        if (seq % 25 == 0) {
            std::cout << "[AegisRT-AI] seq=" << seq
                      << " dist=" << std::fixed << std::setprecision(2) << telem.obstacle_dist_m << "m"
                      << " -> NN_vel=" << std::setprecision(3) << nn_vel << "m/s"
                      << " (sent=" << prop.desired_vel_mps << "m/s)\n";
        }

        seq++;
        usleep(25000);
    }

    name_close(coid);
    return 0;
}
