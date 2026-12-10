# 收集共享 RTL，排除由各构建目标自行选择的顶层。
RTL_DIR := $(NPC_HOME)/rtl
# 共享头文件也纳入构建依赖，实际编译参数只列出 SystemVerilog 源文件。
SHARED_RTL_FILES := $(sort $(shell find $(RTL_DIR) -type f \( -name '*.sv' -o -name '*.svh' \) ! -path '$(RTL_DIR)/top/*'))
RTL_PACKAGES := $(addprefix $(RTL_DIR)/,bus/riscv_bus_pkg.sv core/riscv_core_pkg.sv \
	core/debug/riscv_debug_pkg.sv icache/icache_pkg.sv)
# 先传入包声明，再传入引用这些包的模块和接口。
RTL_SOURCES := $(RTL_PACKAGES) $(filter-out $(RTL_PACKAGES),$(filter %.sv,$(SHARED_RTL_FILES)))
RTL_FLAGS := $(ISA_DEFINE) -I$(RTL_DIR)
