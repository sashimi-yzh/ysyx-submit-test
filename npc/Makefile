# NPC 构建入口，按平台选择仿真库，并把 RTL 目标转交给 rtl 子目录。
.DEFAULT_GOAL := build

include $(NPC_HOME)/mk/config.mk

# 默认构建最小平台，指定 PLATFORM=soc 可切换完整 SoC。
PLATFORM ?= core
BEAR ?= bear
RTL_GOALS := verilog lint perf sim-iverilog sim-iverilog-netlist

build:
	@$(MAKE) -C $(NPC_HOME)/$(PLATFORM)lib build

$(RTL_GOALS) &:
	@$(MAKE) -C $(NPC_HOME)/rtl $(filter $(RTL_GOALS),$(MAKECMDGOALS))

clangd:
	@mkdir -p "$(CURDIR)/build"
	+@$(BEAR) --output "$(CURDIR)/build/compile_commands.json" -- sh -ec '$(MAKE) -B -C "$(NPC_HOME)/corelib"; \
		$(MAKE) -B -C "$(NPC_HOME)/soclib"; \
		$(MAKE) -B -C "$(NPC_HOME)/optimize" build MODEL=branch; \
		$(MAKE) -B -C "$(NPC_HOME)/optimize" build MODEL=icache'

clean:
	@rm -rf "$(BUILD_DIR)"

.PHONY: build clangd clean $(RTL_GOALS)
