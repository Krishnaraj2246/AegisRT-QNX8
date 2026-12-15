#include "aegis_common.hpp"
#include <iostream>
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#include <sys/neutrino.h>
#include <sys/dispatch.h>

class UartTransceiver {
public:
    UartTransceiver(bool enable, const std::string& dev) : fd_(-1) {
        if (!enable) return;
        fd_ = open(dev.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (fd_ >= 0) {
            struct termios tty{};
            if (tcgetattr(fd_, &tty) == 0) {
                cfsetospeed(&tty, B115200);
                cfsetispeed(&tty, B115200);
                tty.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON | IXOFF);
                tty.c_oflag &= ~OPOST;
                tty.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
                tty.c_cflag = (tty.c_cflag & ~CSIZE) | CS8 | CLOCAL | CREAD;
                tty.c_cflag &= ~(PARENB | CSTOPB);
                tty.c_cc[VMIN]  = 0;
                tty.c_cc[VTIME] = 0;
                tcsetattr(fd_, TCSANOW, &tty);
            }
            std::cout << "[AegisRT-Bridge] UART active on " << dev << " (115200 8N1)\n";
        } else {
            std::cerr << "[AegisRT-Bridge] Warning: Could not open " << dev << "\n";
        }
    }

    ~UartTransceiver() {
        if (fd_ >= 0) close(fd_);
    }

    bool active() const { return fd_ >= 0; }

    bool read_stm32_sensor(SensorTickMsg& out) {
        if (fd_ < 0) return false;
        char tmp[256];
        ssize_t n = read(fd_, tmp, sizeof(tmp));
        if (n > 0) {
            rx_buf_.append(tmp, static_cast<size_t>(n));
        }

        size_t pos;
        while ((pos = rx_buf_.find('\n')) != std::string::npos) {
            std::string line = rx_buf_.substr(0, pos);
            rx_buf_.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();

            size_t start_idx = line.find("$SENS,");
            if (start_idx == std::string::npos) continue;
            size_t star_idx = line.rfind('*');
            if (star_idx == std::string::npos || star_idx <= start_idx + 1 || star_idx + 3 > line.size()) continue;

            std::string payload = line.substr(start_idx + 1, star_idx - (start_idx + 1));
            unsigned int rx_crc = 0;
            if (std::sscanf(line.c_str() + star_idx + 1, "%2x", &rx_crc) != 1) continue;

            uint8_t calc_crc = compute_crc8(payload.data(), payload.size());
            if (static_cast<uint8_t>(rx_crc) != calc_crc) continue;

            unsigned int seq = 0, flags = 0, fault = 0;
            double dist_cm = -1.0, rpm = 0.0, vel = 0.0;
            if (std::sscanf(payload.c_str(), "SENS,%u,%lf,%lf,%lf,%u,%u",
                            &seq, &dist_cm, &rpm, &vel, &flags, &fault) == 6) {
                out.seq = static_cast<uint16_t>(seq);
                out.obstacle_dist_m = (dist_cm < 0.0) ? -1.0 : (dist_cm / 100.0);
                out.wheel_rpm = rpm;
                out.vehicle_vel_mps = vel;
                out.valid_flags = static_cast<uint8_t>(flags);
                return true;
            }
        }
        return false;
    }

    void send_stm32_cmd(uint16_t seq, const ActuatorReply& rep) {
        if (fd_ < 0) return;
        char payload[96];
        int plen = std::snprintf(payload, sizeof(payload), "CMD,%u,%d,%.3f,%d",
                                 seq, rep.sup_state, rep.approved_vel_mps, rep.brake_mode);
        uint8_t crc = compute_crc8(payload, static_cast<size_t>(plen));
        char frame[128];
        int flen = std::snprintf(frame, sizeof(frame), "$%s*%02X\r\n", payload, crc);
        ssize_t wr = write(fd_, frame, static_cast<size_t>(flen));
        (void)wr;
    }

private:
    int fd_;
    std::string rx_buf_;
};

int main(int argc, char* argv[]) {
    bool uart_mode = false;
    std::string uart_dev = "/dev/ser1";
    bool inject_comm_jitter = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--uart") {
            uart_mode = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') uart_dev = argv[++i];
        } else if (arg == "--jitter") {
            inject_comm_jitter = true;
        }
    }

    int coid = name_open("aegis_sup", 0);
    if (coid == -1) {
        std::cerr << "[AegisRT-Bridge] Cannot connect to 'aegis_sup'.\n";
        return 1;
    }

    UartTransceiver uart(uart_mode, uart_dev);
    std::cout << "[AegisRT-Bridge] 50 Hz loop started ("
              << (uart.active() ? "HARDWARE UART" : "QEMU PHYSICS SIM") << ")\n";

    double sim_dist_m = 3.80;
    double sim_vel_mps = 0.0;
    const double dt = 0.020;
    uint16_t seq = 1;

    while (true) {
        if (inject_comm_jitter && seq == 45) {
            std::cout << "[AegisRT-Bridge] Injecting 85ms communication delay...\n";
            usleep(85000);
        }

        SensorTickMsg tick{};
        tick.type = MSG_SENSOR_TICK;

        if (uart.active()) {
            if (!uart.read_stm32_sensor(tick)) {
                usleep(1000);
                continue;
            }
        } else {
            tick.seq = seq++;
            tick.obstacle_dist_m = sim_dist_m;
            tick.vehicle_vel_mps = sim_vel_mps;
            tick.wheel_rpm = (sim_vel_mps * 60.0) / (2.0 * 3.14159 * 0.0325);
            tick.valid_flags = 0x03;
        }

        ActuatorReply reply{};
        if (MsgSend(coid, &tick, sizeof(tick), &reply, sizeof(reply)) != 0) {
            ActuatorReply fail_rep{STATE_EMERGENCY_STOP, 0.0, BRAKE_ACTIVE_SHORT, 0.0, 0.0, 0.0};
            uart.send_stm32_cmd(tick.seq, fail_rep);
            std::cerr << "[AegisRT-Bridge] CRITICAL: Supervisor unreachable! Asserting HARDWARE E-STOP.\n";
            break;
        }

        if (uart.active()) {
            uart.send_stm32_cmd(tick.seq, reply);
        } else {
            double accel = (reply.approved_vel_mps - sim_vel_mps) * 4.0;
            if (reply.brake_mode == BRAKE_ACTIVE_SHORT) accel = -1.80;
            sim_vel_mps = std::max(0.0, sim_vel_mps + accel * dt);
            sim_dist_m  = std::max(0.05, sim_dist_m - sim_vel_mps * dt);

            if (reply.sup_state == STATE_RECOVERY && sim_dist_m < 2.00) {
                sim_dist_m = 3.50;
            }
            usleep(20000);
        }
    }

    name_close(coid);
    return 0;
}
