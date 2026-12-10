# 使用 Icarus 编译导出的 Verilog 或网表，并运行指定镜像。
.DEFAULT_GOAL := run

include $(NPC_HOME)/mk/config.mk $(YSYX_HOME)/Makefile

IVERILOG ?= iverilog
VVP ?= vvp
MAX_CYCLES ?= 100000000
BUILD_DIR := $(NPC_HOME)/build/iverilog/$(ISA)
TESTBENCH := $(CURDIR)/tb.sv $(CURDIR)/axi_memory.sv
# 镜像路径用于运行参数，编译测试台时从源码输入中滤掉。
SIM_IMAGE := $(call npc_paths,$(IMG))
SIM_VVP := $(BUILD_DIR)/$(SIM_NAME).vvp
SIM_WAVE := $(call npc_paths,$(WAVE_FILE))
# 按文件扩展名选择 VVP 的波形转储格式。
WAVE_FORMAT := $(if $(filter %.fst,$(SIM_WAVE)),fst,vcd)

run: $(call npc_paths,$(RTL_FILES)) $(TESTBENCH) $(SIM_IMAGE)
	@mkdir -p $(dir $(SIM_VVP) $(SIM_WAVE))
	@$(IVERILOG) -g2012 -Wall -Wno-timescale -s tb $(ISA_DEFINE) -o $(SIM_VVP) $(filter-out $(SIM_IMAGE),$^)
	$(call git_commit,sim RTL)
	@$(VVP) $(SIM_VVP) $(if $(SIM_WAVE),-$(WAVE_FORMAT)) \
		"+image=$(SIM_IMAGE)" "+max_cycles=$(MAX_CYCLES)" $(if $(SIM_WAVE),"+wave=$(SIM_WAVE)")

.PHONY: run
