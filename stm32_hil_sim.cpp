#include "aegis_common.hpp"
#include <iostream>
#include <iomanip>
#include <fstream>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <errno.h>

static bool verify_frame(const std::string& line, std::string& payload_out) {
    if (line.size() < 5 || line[0] != '$') return false;
    size_t star = line.rfind('*');
    if (star == std::string::npos || star + 3 > line.size()) return false;
    payload_out = line.substr(1, star - 1);
    std::string hex_str = line.substr(star + 1, 2);
    char* endp = nullptr;
    unsigned long rx_crc = std::strtoul(hex_str.c_str(), &endp, 16);
    if (!endp || *endp != '\0') return false;
    uint8_t calc = compute_crc8(payload_out.data(), payload_out.size());
    return static_cast<uint8_t>(rx_crc) == calc;
}

static void configure_raw_115200(int fd) {
    struct termios tio{};
    if (tcgetattr(fd, &tio) != 0) return;
    tio.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON | IXOFF);
    tio.c_oflag &= ~OPOST;
    tio.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    tio.c_cflag &= ~(CSIZE | PARENB | CSTOPB);
    tio.c_cflag |= (CS8 | CREAD | CLOCAL);
    tio.c_cc[VMIN]  = 0;
    tio.c_cc[VTIME] = 0;
    cfsetispeed(&tio, B115200);
    cfsetospeed(&tio, B115200);
    tcsetattr(fd, TCSANOW, &tio);
}

int main(int argc, char* argv[]) {
    bool fault_crc      = false;
    bool fault_drop     = false;
    bool obstacle_cutin = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--fault-crc") fault_crc = true;
        else if (arg == "--fault-drop") fault_drop = true;
        else if (arg == "--obstacle-cutin") obstacle_cutin = true;
    }

    int master_fd = posix_openpt(O_RDWR | O_NOCTTY);
    if (master_fd < 0) {
        int rc = std::system("devc-pty &");
        (void)rc;
        usleep(150000);
        master_fd = posix_openpt(O_RDWR | O_NOCTTY);
    }
    if (master_fd < 0 || grantpt(master_fd) != 0 || unlockpt(master_fd) != 0) {
        std::cerr << "[STM32-HIL] Failed to allocate POSIX PTY: " << std::strerror(errno) << "\n";
        return 1;
    }

    const char* slave_path = ptsname(master_fd);
    if (!slave_path) {
        std::cerr << "[STM32-HIL] ptsname() failed.\n";
        close(master_fd);
        return 1;
    }

    int flags = fcntl(master_fd, F_GETFL, 0);
    fcntl(master_fd, F_SETFL, flags | O_NONBLOCK);
    configure_raw_115200(master_fd);

    {
        std::ofstream dev_file("/tmp/aegis_uart_dev");
        dev_file << slave_path << "\n";
    }

    std::cout << "[STM32-HIL] Virtual STM32F446RE active on " << slave_path << " (115200 8N1)"
              << (fault_crc ? " [FAULT: CRC]" : "")
              << (fault_drop ? " [FAULT: UART_DROP]" : "")
              << (obstacle_cutin ? " [SCENARIO: CUTIN]" : "") << "\n";

    double dist_m       = 3.80;
    double vel_mps      = 0.0;
    double cmd_vel_mps  = 0.0;
    int    sup_state    = STATE_INITIALIZING;
    int    brake_mode   = 0;
    uint32_t seq        = 1;
    uint32_t rx_ok      = 0;
    uint32_t rx_bad_crc = 0;
    std::string rx_buf;

    constexpr double DT = 0.020; // 50 Hz STM32 control tick
    constexpr double WHEEL_RADIUS_M = 0.0325;

    while (true) {
        // 1. Parse incoming $CMD,<seq>,<sup_state>,<vel>,<brake_mode>*<CRC> frames
        char tmp[256];
        ssize_t n = read(master_fd, tmp, sizeof(tmp));
        if (n > 0) {
            rx_buf.append(tmp, static_cast<size_t>(n));
            size_t pos;
            while ((pos = rx_buf.find('\n')) != std::string::npos) {
                std::string line = rx_buf.substr(0, pos);
                rx_buf.erase(0, pos + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) continue;

                std::string payload;
                if (verify_frame(line, payload)) {
                    unsigned int c_seq = 0;
                    int c_state = 0, c_brake = 0;
                    double c_vel = 0.0;
                    if (std::sscanf(payload.c_str(), "CMD,%u,%d,%lf,%d",
                                    &c_seq, &c_state, &c_vel, &c_brake) == 4) {
                        sup_state   = c_state;
                        cmd_vel_mps = c_vel;
                        brake_mode  = c_brake;
                        rx_ok++;
                    }
                } else {
                    rx_bad_crc++;
                }
            }
        }

        // 2. Step STM32 motor & ultrasonic/ToF kinematics
        if (obstacle_cutin && seq == 120) {
            dist_m = 1.15;
            std::cout << "[STM32-HIL] Dynamic obstacle cut-in at 1.15m!\n";
        }

        if (sup_state == STATE_EMERGENCY_STOP || brake_mode == BRAKE_ACTIVE_SHORT) {
            vel_mps = std::max(0.0, vel_mps - 1.80 * DT);
        } else {
            double accel = (cmd_vel_mps - vel_mps) * 4.0;
            accel = std::max(-2.50, std::min(1.50, accel));
            vel_mps = std::max(0.0, vel_mps + accel * DT);
        }

        dist_m = std::max(0.05, dist_m - vel_mps * DT);
        if (sup_state == STATE_RECOVERY && dist_m < 2.00) {
            dist_m = 3.50;
        }

        double wheel_rpm = (vel_mps * 60.0) / (2.0 * M_PI * WHEEL_RADIUS_M);
        double dist_cm   = dist_m * 100.0;

        // 3. Transmit $SENS,<seq>,<dist_cm>,<rpm>,<vel>,<flags>,<fault>*<CRC>\r\n
        bool drop_now = (fault_drop && (seq % 120 >= 60) && (seq % 120 < 67));
        if (!drop_now) {
            char pbuf[128];
            int plen = std::snprintf(pbuf, sizeof(pbuf), "SENS,%u,%.1f,%.1f,%.3f,3,0",
                                     seq, dist_cm, wheel_rpm, vel_mps);
            uint8_t crc = compute_crc8(pbuf, static_cast<size_t>(plen));
            if (fault_crc && (seq % 35 == 15)) {
                crc ^= 0xFF;
            }
            char fbuf[160];
            std::snprintf(fbuf, sizeof(fbuf), "$%s*%02X\r\n", pbuf, crc);
            ssize_t wr = write(master_fd, fbuf, std::strlen(fbuf));
            (void)wr;
        }

        if (seq % 25 == 0) {
            std::cout << "[STM32-HIL] seq=" << seq
                      << " dist=" << std::fixed << std::setprecision(2) << dist_m << "m"
                      << " vel=" << std::setprecision(2) << vel_mps << "m/s"
                      << " (cmd=" << cmd_vel_mps << "m/s, state=" << sup_state
                      << ", rx_ok=" << rx_ok << ", bad_crc=" << rx_bad_crc << ")\n";
        }

        seq++;
        usleep(20000);
    }

    close(master_fd);
    return 0;
}
