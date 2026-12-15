#include "aegis_common.hpp"
#include <iostream>
#include <sys/neutrino.h>
#include <sys/dispatch.h>

int main() {
    int coid = name_open("aegis_sup", 0);
    if (coid == -1) {
        std::cerr << "[AegisRT-Recover] Supervisor not running.\n";
        return 1;
    }
    RecoveryAuthMsg msg{MSG_AUTHORIZE_RECOVERY, 0xAE615001};
    MsgSend(coid, &msg, sizeof(msg), nullptr, 0);
    std::cout << "[AegisRT-Recover] Recovery authorization sent.\n";
    name_close(coid);
    return 0;
}
