$ErrorActionPreference = "Stop"
$envCmd = "call C:\Users\akris\qnx800\qnxsdp-env.bat && cd /d C:\Users\akris\qnxprojects\aegis_qnx"
$x86 = "q++ -Vgcc_ntox86_64 -O2 -Wall aegis_supervisor.cpp -o aegis_supervisor && q++ -Vgcc_ntox86_64 -O2 -Wall aegis_ai_planner.cpp -o aegis_ai_planner && q++ -Vgcc_ntox86_64 -O2 -Wall aegis_bridge.cpp -o aegis_bridge && q++ -Vgcc_ntox86_64 -O2 -Wall aegis_recover.cpp -o aegis_recover && q++ -Vgcc_ntox86_64 -O2 -Wall stm32_hil_sim.cpp -o stm32_hil_sim"
$arm = "q++ -Vgcc_ntoaarch64le -O2 -Wall aegis_supervisor.cpp -o aegis_supervisor_arm64 && q++ -Vgcc_ntoaarch64le -O2 -Wall aegis_ai_planner.cpp -o aegis_ai_planner_arm64 && q++ -Vgcc_ntoaarch64le -O2 -Wall aegis_bridge.cpp -o aegis_bridge_arm64 && q++ -Vgcc_ntoaarch64le -O2 -Wall aegis_recover.cpp -o aegis_recover_arm64 && q++ -Vgcc_ntoaarch64le -O2 -Wall stm32_hil_sim.cpp -o stm32_hil_sim_arm64"
cmd /c "$envCmd && $x86 &&$arm"
Write-Host "All x86_64 and aarch64le targets built successfully." -ForegroundColor Green
