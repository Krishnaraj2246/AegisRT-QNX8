CXX_X86 = q++ -Vgcc_ntox86_64 -O2 -Wall
CXX_ARM = q++ -Vgcc_ntoaarch64le -O2 -Wall
TARGETS = aegis_supervisor aegis_ai_planner aegis_bridge aegis_recover stm32_hil_sim

all: x86 arm64

x86:
	$(CXX_X86) aegis_supervisor.cpp -o aegis_supervisor
	$(CXX_X86) aegis_ai_planner.cpp -o aegis_ai_planner
	$(CXX_X86) aegis_bridge.cpp -o aegis_bridge
	$(CXX_X86) aegis_recover.cpp -o aegis_recover
	$(CXX_X86) stm32_hil_sim.cpp -o stm32_hil_sim

arm64:
	$(CXX_ARM) aegis_supervisor.cpp -o aegis_supervisor_arm64
	$(CXX_ARM) aegis_ai_planner.cpp -o aegis_ai_planner_arm64
	$(CXX_ARM) aegis_bridge.cpp -o aegis_bridge_arm64
	$(CXX_ARM) aegis_recover.cpp -o aegis_recover_arm64
	$(CXX_ARM) stm32_hil_sim.cpp -o stm32_hil_sim_arm64

clean:
	rm -f $(TARGETS) $(addsuffix _arm64,$(TARGETS))
