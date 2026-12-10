# 提供 RTL 导出、静态检查、时序分析和 Icarus 仿真入口。
.DEFAULT_GOAL := verilog

include $(NPC_HOME)/mk/config.mk $(NPC_HOME)/mk/rtl-sources.mk
STA_HOME := $(YSYX_HOME)/yosys-sta
include $(YSYX_HOME)/Makefile

CORE_TOP_FILE := $(RTL_DIR)/top/$(STUID).sv
CORE_VERILOG := $(BUILD_DIR)/rtl/$(ISA)/$(STUID).v
SV2V_ARCHIVE := $(BUILD_DIR)/tools/sv2v-Linux.zip
SV2V_LOCAL := $(BUILD_DIR)/tools/sv2v-Linux/sv2v
# 优先使用系统中的 sv2v，缺失时使用构建目录里的下载副本。
SV2V ?= $(or $(shell command -v sv2v),$(SV2V_LOCAL))

verilog: $(CORE_VERILOG)
	@cp $< $(BUILD_DIR)/$(STUID).v

# 使用 SYNTHESIS 宏排除仅用于仿真的调试逻辑，再转换为 Verilog。
$(CORE_VERILOG): $(SHARED_RTL_FILES) $(CORE_TOP_FILE) $(filter $(SV2V_LOCAL),$(SV2V)) $(MAKEFILE_LIST)
	@mkdir -p $(@D)
	@$(SV2V) -DSYNTHESIS $(RTL_FLAGS) --top=$(STUID) --write=$@ $(RTL_SOURCES) $(CORE_TOP_FILE)

$(SV2V_LOCAL): $(SV2V_ARCHIVE)
	@$(PYTHON) -m zipfile -e $< $(dir $<)
	@chmod +x $@

$(SV2V_ARCHIVE):
	@mkdir -p $(@D)
	@curl -fsSL https://github.com/zachjs/sv2v/releases/download/v0.0.13/sv2v-Linux.zip -o $@

lint:
	@$(VERILATOR) --lint-only --sv -DSYNTHESIS $(RTL_FLAGS) \
		--top-module $(STUID) $(RTL_SOURCES) $(CORE_TOP_FILE)

PDK ?= nangate45
CLK_FREQ_MHZ ?= 500
STA_OUT := $(BUILD_DIR)/perf/$(ISA)/$(PDK)
STA_RESULT_PREFIX := $(STA_OUT)/$(STUID)-$(CLK_FREQ_MHZ)MHz/$(STUID)
STA_FILES := $(addprefix $(STA_RESULT_PREFIX),.netlist.syn.v .netlist.fixed.v .rpt)
SDC_FILE ?= $(STA_HOME)/scripts/default.sdc
STA_SDC := $(call npc_paths,$(SDC_FILE))

perf: $(STA_FILES)

# 综合与时序流程一次生成网表和时序报告。
$(STA_FILES) &: $(CORE_VERILOG) $(STA_HOME)/Makefile $(wildcard $(STA_HOME)/scripts/*.tcl) $(STA_HOME)/scripts/pdk/$(PDK).tcl $(STA_SDC)
	@$(MAKE) -C $(STA_HOME) sta DESIGN=$(STUID) PDK=$(PDK) \
		CLK_FREQ_MHZ=$(CLK_FREQ_MHZ) CLK_PORT_NAME=clock SDC_FILE="$(STA_SDC)" \
		RTL_FILES="$(CORE_VERILOG)" O="$(STA_OUT)"

sim-iverilog: $(CORE_VERILOG)
# 网表仿真需要传入网表和对应的工艺单元行为模型。
sim-iverilog-netlist: $(call npc_paths,$(NETLIST) $(CELLS))

sim-iverilog sim-iverilog-netlist:
	@$(MAKE) -C $(NPC_HOME)/iverilog run SIM_NAME=$@ RTL_FILES="$^"

.PHONY: verilog lint perf sim-iverilog sim-iverilog-netlist
