# 选择最小仿真平台顶层，并复用公共的仿真库构建规则。
.DEFAULT_GOAL := build

include $(NPC_HOME)/mk/config.mk $(NPC_HOME)/mk/rtl-sources.mk

MODEL_PLATFORM := core
MODEL_TOP := riscv_core_sim
# 最小平台单独加入 DPI 仿真顶层，其余 RTL 来自共享源码列表。
MODEL_RTL := $(RTL_DIR)/top/$(MODEL_TOP).sv

include $(NPC_HOME)/mk/runner-model.mk
