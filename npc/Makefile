# ============================================================================
# NPC / ysyxSoC 仿真
#
#   make menuconfig   选择仿真目标(riscv32e-npc / ysyxSoC) 以及各自的选项
#   make              编译出 build/ysyx_25110284 或 build/ysyxSoCFull
#   make run ARGS=... 直接跑仿真
#   make hello        编译并运行 AM 的 hello
#   make yield-os     编译并运行 AM 的 yield-os
#   make mario        编译并运行 fceux 的超级玛丽
#   make riscv-test   运行 riscv-tests-am 的 RV32E 测试
#   make branchsim    运行静态分支预测性能模拟器
#   make verilog      将 CPU RTL 合并为 build/ysyx_25110284.v
#   make lint         使用 Verilator 静态检查合并后的 RTL
#   make sim-iverilog IMG=xxx
#                     使用 Icarus 运行指定的 NPC 程序
#   make sim-iverilog-netlist IMG=xxx NETLIST=yyy CELLS=zzz
#                     使用 Icarus 运行综合后的网表程序
#   make syn / sta    Yosys 综合 / 时序分析
#   make clean
#
# 本地直接运行读取 .config；AM/CI 传 TARGET=npc|soc 时使用目标默认配置。
# ============================================================================

# 主机自测无需加载模拟器配置或工具链。
ifneq ($(filter-out klib-test klib-test-clean,$(or $(MAKECMDGOALS),default)),)
.DEFAULT_GOAL := default

# Verilator PCH 可能复用旧 Kconfig，NPC 默认不经 ccache。
export CCACHE_DISABLE := 1

# ---------------------------------------------------------------- Kconfig ---
BUILD_DIR      = ./build
KCONFIG_CONFIG ?= $(abspath .config)
AUTOCONF_H     ?= $(abspath include/generated/autoconf.h)
KCONFIG_PATH   = $(abspath tools/kconfig)
MCONF          = $(KCONFIG_PATH)/build/mconf
CONF           = $(KCONFIG_PATH)/build/conf

# CI/AM 显式传 TARGET 时改用预置的目标配置。
ifneq ($(filter-out npc soc,$(TARGET)),)
  $(error TARGET must be npc or soc, got '$(TARGET)')
endif
ifneq ($(TARGET),)
  KCONFIG_CONFIG := $(abspath ./configs/$(TARGET).config)
  AUTOCONF_H     := $(abspath $(BUILD_DIR)/config/$(TARGET)/autoconf.h)
endif

-include $(KCONFIG_CONFIG)

TARGET ?= $(if $(filter y,$(CONFIG_TARGET_SOC)),soc,npc)

# ------------------------------------------------------------ 目录与工具 ---
VERILOG_FILE  := $(abspath $(BUILD_DIR)/ysyx_25110284.v)
IVERILOG_DIR  := $(abspath ./sim/iverilog)
IVERILOG_BUILD_DIR := $(abspath $(BUILD_DIR)/iverilog)
SIM_IVERILOG_HEX := $(IVERILOG_BUILD_DIR)/program.hex
SIM_IVERILOG_EXE := $(IVERILOG_BUILD_DIR)/program_sim
NETLIST_DIR   := $(abspath ./sim/netlist)
SIM_NETLIST_BUILD_DIR := $(abspath $(BUILD_DIR)/sim-iverilog-netlist)
SIM_NETLIST_HEX := $(SIM_NETLIST_BUILD_DIR)/program.hex
SIM_NETLIST_EXE := $(SIM_NETLIST_BUILD_DIR)/program_sim
SIM_NETLIST_FILE = $(if $(NETLIST),$(if $(wildcard $(abspath $(NETLIST)).sim),$(abspath $(NETLIST)).sim,$(abspath $(NETLIST))))
PERF_SOC_CONFIG := $(abspath $(BUILD_DIR)/perf/soc.config)
PERF_SOC_AUTOCONF := $(abspath $(BUILD_DIR)/perf/include/autoconf.h)
YSYX_HOME    ?= $(abspath $(CURDIR)/..)
YSYXSOC_PERIP := $(YSYX_HOME)/ysyxSoC/perip
YSYXSOC_FULL  := $(YSYX_HOME)/ysyxSoC/build/ysyxSoCFull.v
YOSYS_STA     := $(YSYX_HOME)/yosys-sta
YOSYS_STA_COMPAT := $(abspath ./scripts/yosys-sta)
YOSYS_INCLUDE_DIRS := $(abspath ./vsrc)
CLK_FREQ_MHZ  ?= 1000
# perf 的仿真固定走 SoC；面积和时序固定评估 NPC。
SYNTH_DEFINES ?= ysyx_25110284_NPC_TARGET YOSYS

VERILATOR     ?= verilator
IVERILOG      ?= iverilog
VVP           ?= vvp
RISCV_OBJCOPY ?= riscv64-linux-gnu-objcopy
LIBCAPSTONE   = $(NEMU_HOME)/tools/capstone/repo/libcapstone.so.5
SDL2_CFLAGS  := $(shell sdl2-config --cflags)
SDL2_LDFLAGS := $(shell sdl2-config --libs)
NVBOARD_HOME ?= $(YSYX_HOME)/nvboard
# CI 使用 nvboard/no-gui，它会把解码后的 UART 内容再次写到 stdout。
# ysyxSoC UART 已经通过 $write 输出，因此只在该分支屏蔽 RTL 侧输出。
NVBOARD_BRANCH := $(shell git -C "$(NVBOARD_HOME)" \
    rev-parse --abbrev-ref HEAD 2>/dev/null)

HELLO_DIR       := $(YSYX_HOME)/am-kernels/kernels/hello
YIELD_OS_DIR    := $(YSYX_HOME)/am-kernels/kernels/yield-os
COREMARK_DIR    := $(YSYX_HOME)/am-kernels/benchmarks/coremark
MICROBENCH_DIR  := $(YSYX_HOME)/am-kernels/benchmarks/microbench
RISCV_TEST_DIR  := $(YSYX_HOME)/riscv-tests-am
TYPING_GAME_DIR := $(YSYX_HOME)/am-kernels/kernels/typing-game
FCEUX_DIR       := $(YSYX_HOME)/fceux-am
RTT_DIR         := $(YSYX_HOME)/rt-thread-am/bsp/abstract-machine
CACHESIM_DIR    := ./sim/cachesim
BRANCHSIM_DIR   := ./sim/branchsim
BRANCHSIM_ARGS  ?=

# ------------------------------------------------- 按 Kconfig 切换目标 ---
# CPU 自身的 RTL (两个目标都要)
NPC_VSRCS = $(shell find $(abspath ./vsrc) -type f -name "*.v")

ifeq ($(TARGET),soc)
  TOPNAME    = ysyxSoCFull
  AM_ARCH    = riscv32e-ysyxsoc
  TARGET_DEF = -Dysyx_25110284_SOC_TARGET
  VSRCS      = $(shell find $(YSYXSOC_PERIP) -type f -name "*.v") \
               $(YSYXSOC_FULL) \
               $(NPC_VSRCS)
  TARGET_INC = -I$(YSYXSOC_PERIP)/uart16550/rtl \
               -I$(YSYXSOC_PERIP)/spi/rtl \
               -I$(abspath ./vsrc)
  CSRCS      = $(shell find $(abspath ./csrc_soc) -name "*.cpp") \
               $(abspath ./csrc/disasm.cpp)
  SIM_INC    = -I$(abspath ./csrc_soc)
  OBJ_DIR    = $(BUILD_DIR)/obj_dir_soc
else
  TOPNAME    = ysyx_25110284
  AM_ARCH    = riscv32e-npc
  TARGET_DEF = -Dysyx_25110284_NPC_TARGET
  VSRCS      = $(NPC_VSRCS)
  TARGET_INC = -I$(abspath ./vsrc)
  CSRCS      = $(shell find $(abspath ./csrc) -name "*.cpp")
  SIM_INC    = -I$(abspath ./csrc)
  OBJ_DIR    = $(BUILD_DIR)/obj_dir
endif

BIN = $(BUILD_DIR)/$(TOPNAME)

# --------------------------------------------------------- Verilator 参数 ---
VERILATOR_CFLAGS := -MMD --build -cc \
    -O3 --x-assign fast --x-initial fast --noassert \
    --public-flat-rw --timescale "1ns/1ns" --no-timing \
    -j $(shell nproc) --autoflush \
    --compiler-include $(AUTOCONF_H) \
    $(TARGET_DEF) $(TARGET_INC) \
    -CFLAGS $(SIM_INC) \
    -CFLAGS -I$(NEMU_HOME)/tools/capstone/repo/include \
    -CFLAGS "$(SDL2_CFLAGS)"

MY_LDFLAGS += -lreadline -ldl

ifeq ($(CONFIG_SOC_NVBOARD), y)
include $(NVBOARD_HOME)/scripts/nvboard.mk
VERILATOR_CFLAGS += -CFLAGS -I$(NVBOARD_USR_INC)
MY_LDFLAGS += $(NVBOARD_ARCHIVE) -lSDL2_image -lSDL2_ttf
NVBOARD_DEP = $(NVBOARD_ARCHIVE)

ifeq ($(NVBOARD_BRANCH),no-gui)
  VERILATOR_CFLAGS += -DNVBOARD_NO_GUI
endif
endif

MY_LDFLAGS += $(SDL2_LDFLAGS)

RTL_STAT_DEFINE = $(if $(filter y,$(CONFIG_STATISTICS) $(CONFIG_SOC_STATISTICS)),-Dysyx_25110284_RTL_STATISTICS)
VERILATOR_CFLAGS += $(RTL_STAT_DEFINE)

# FST 波形
ifeq ($(filter y,$(CONFIG_FST_WAVE) $(CONFIG_SOC_FST_WAVE)),y)
VERILATOR_CFLAGS += --trace-fst
MY_LDFLAGS += -llz4
endif

# ------------------------------------------------------------- 构建规则 ---
$(shell mkdir -p $(BUILD_DIR))

default: $(BIN)

$(BIN): $(VSRCS) $(CSRCS) $(LIBCAPSTONE) $(AUTOCONF_H) $(NVBOARD_DEP)
	rm -rf $(OBJ_DIR)
	$(VERILATOR) $(VERILATOR_CFLAGS) \
		--top-module $(TOPNAME) \
		$(VSRCS) $(CSRCS) \
		--Mdir $(OBJ_DIR) \
		--exe -o $(abspath $@) \
		-LDFLAGS "$(MY_LDFLAGS)"

$(LIBCAPSTONE):
	$(MAKE) -C $(NEMU_HOME)/tools/capstone

# ----------------------------------------------------------- Kconfig 规则 ---
# 依赖里带上 Kconfig: 改了菜单也要重新生成 autoconf.h
$(AUTOCONF_H): $(KCONFIG_CONFIG) Kconfig
	@mkdir -p $(dir $@)
	@$(MAKE) -s -C $(KCONFIG_PATH) conf NAME=conf
	KCONFIG_CONFIG="$(KCONFIG_CONFIG)" KCONFIG_AUTOHEADER="$(AUTOCONF_H)" \
	    $(CONF) --syncconfig Kconfig

menuconfig:
	@$(MAKE) -s -C $(KCONFIG_PATH) mconf NAME=mconf
	$(MCONF) Kconfig

# ------------------------------------------------------------- 运行目标 ---

run: sim

sim: $(BIN)
	$(call git_commit, "sim RTL") # DO NOT REMOVE THIS LINE!!!
	@$(BIN) $(ARGS)

hello:
	@$(MAKE) -C $(HELLO_DIR) ARCH=$(AM_ARCH) USE_KCONFIG=y run mainargs=test

yield-os:
	@$(MAKE) -C $(YIELD_OS_DIR) ARCH=$(AM_ARCH) USE_KCONFIG=y run

coremark:
	@$(MAKE) -C $(COREMARK_DIR) ARCH=$(AM_ARCH) USE_KCONFIG=y run

microbench:
	@$(MAKE) -C $(MICROBENCH_DIR) ARCH=$(AM_ARCH) \
	    USE_KCONFIG=y mainargs=test run

riscv-test:
	@$(MAKE) -C $(RISCV_TEST_DIR) ARCH=$(AM_ARCH) \
	    USE_KCONFIG=y TEST_ISA=i run

typing-game:
	@$(MAKE) -C $(TYPING_GAME_DIR) ARCH=$(AM_ARCH) \
	    USE_KCONFIG=y run

mario:
	@$(MAKE) -C $(FCEUX_DIR) ARCH=$(AM_ARCH) \
	    USE_KCONFIG=y run mainargs=mario

hello-clean:
	@$(MAKE) -C $(HELLO_DIR) clean

yield-os-clean:
	@$(MAKE) -C $(YIELD_OS_DIR) clean

coremark-clean:
	@$(MAKE) -C $(COREMARK_DIR) clean

microbench-clean:
	@$(MAKE) -C $(MICROBENCH_DIR) clean

riscv-test-clean:
	@$(MAKE) -C $(RISCV_TEST_DIR) clean

typing-game-clean:
	@$(MAKE) -C $(TYPING_GAME_DIR) clean

mario-clean:
	@$(MAKE) -C $(FCEUX_DIR) clean

RTT-clean:
	@$(MAKE) -C $(RTT_DIR) clean

clean-apps: klib-test-clean hello-clean yield-os-clean coremark-clean microbench-clean \
            riscv-test-clean typing-game-clean mario-clean RTT-clean

.PHONY: clean-am
clean-am:
	@$(MAKE) -C $(AM_HOME)/am clean
	@$(MAKE) -C $(AM_HOME)/klib clean

verilog:
	@python3 scripts/gen_verilog.py $(abspath ./vsrc) $(VERILOG_FILE)

lint: verilog
	@# 检查未定义仿真器宏的提交文件，避免综合前端读到 DPI 或仿真输出。
	@rtl="$$($(VERILATOR) -E -P -UVERILATOR $(VERILOG_FILE))" || exit 1; \
	if printf '%s\n' "$$rtl" | grep -nE '"DPI-C"|\$$write[[:space:]]*\('; then \
	    echo "ERROR: simulation-only code in default synthesis input" >&2; \
	    exit 1; \
	fi
	@$(VERILATOR) --lint-only --top-module ysyx_25110284 \
	    -Wall -Wno-DECLFILENAME -Wno-UNUSEDSIGNAL \
	    $(VERILOG_FILE)
	@$(VERILATOR) --lint-only --top-module ysyx_25110284 \
	    -Dysyx_25110284_SOC_TARGET $(RTL_STAT_DEFINE) -Wall -Wno-DECLFILENAME -Wno-UNUSEDSIGNAL \
	    $(VERILOG_FILE)
	@$(VERILATOR) --lint-only --top-module ysyx_25110284 \
	    -Dysyx_25110284_NPC_TARGET $(RTL_STAT_DEFINE) -Wall -Wno-DECLFILENAME -Wno-UNUSEDSIGNAL \
	    $(VERILOG_FILE)

sim-iverilog: verilog
	@test -n "$(IMG)" || { echo "IMG is required"; exit 1; }
	@mkdir -p $(IVERILOG_BUILD_DIR)
	@$(RISCV_OBJCOPY) -I binary -O verilog \
	    --verilog-data-width=4 --reverse-bytes=4 \
	    $(abspath $(IMG)) $(SIM_IVERILOG_HEX)
	@$(IVERILOG) -g2012 -Dysyx_25110284_NPC_TARGET -DIVERILOG -s tb \
	    -o $(SIM_IVERILOG_EXE) \
	    $(VERILOG_FILE) $(IVERILOG_DIR)/npc_tb.v
	@$(VVP) $(SIM_IVERILOG_EXE) +MEM_FILE=$(SIM_IVERILOG_HEX)

sim-iverilog-netlist:
	@test -n "$(IMG)" || { echo "IMG is required"; exit 1; }
	@test -n "$(NETLIST)" || { echo "NETLIST is required"; exit 1; }
	@test -n "$(CELLS)" || { echo "CELLS is required"; exit 1; }
	@mkdir -p $(SIM_NETLIST_BUILD_DIR)
	@$(RISCV_OBJCOPY) -I binary -O verilog \
	    --verilog-data-width=4 --reverse-bytes=4 \
	    $(abspath $(IMG)) $(SIM_NETLIST_HEX)
	@split_flag=; \
	if grep -Eq '^[[:space:]]*wire[[:space:]]+ysyx_25110284_sim_halt_code_0_[[:space:]]*;' "$(SIM_NETLIST_FILE)"; then \
	    split_flag=-Dysyx_25110284_SPLIT_HALT_CODE; \
	fi; \
	$(IVERILOG) -g2012 -Dfunctional -Dysyx_25110284_NPC_TARGET -DIVERILOG $$split_flag -s tb \
	    -I $(abspath ./vsrc) \
	    -o $(SIM_NETLIST_EXE) \
	    $(abspath $(CELLS)) $(SIM_NETLIST_FILE) \
	    $(abspath ./vsrc/NPC_defines.v) \
	    $(abspath ./vsrc/memory/Memory.v) $(NETLIST_DIR)/npc_tb.v
	@$(VVP) $(SIM_NETLIST_EXE) +MEM_FILE=$(SIM_NETLIST_HEX)

cachesim:
	@$(MAKE) -C $(CACHESIM_DIR) dse

branchsim:
	@$(MAKE) -C $(BRANCHSIM_DIR)
	@NPC_HOME=$(abspath .) $(BRANCHSIM_DIR)/branchsim $(BRANCHSIM_ARGS)

RTT:
	@$(MAKE) -C $(RTT_DIR) ARCH=$(AM_ARCH) USE_KCONFIG=y run

perf:
	@python3 scripts/prepare_perf_config.py $(PERF_SOC_CONFIG)
	@$(MAKE) \
	    TARGET=soc \
	    KCONFIG_CONFIG="$(PERF_SOC_CONFIG)" \
	    AUTOCONF_H="$(PERF_SOC_AUTOCONF)" \
	    $(BUILD_DIR)/ysyxSoCFull
	@NEMU_HOME="$(NEMU_HOME)" \
	SYNTH_DEFINES="$(SYNTH_DEFINES)" \
	YOSYS_INCLUDE_DIRS="$(YOSYS_INCLUDE_DIRS)" \
	python3 scripts/run_perf.py



# ------------------------------------------------------------- 综合目标 ---
# 面积和时序评估对象固定为 CPU 核，不随 Kconfig 的仿真目标切换。
SYN_VSRCS  := $(NPC_VSRCS)
SYN_TOPNAME := ysyx_25110284

syn:
	YSYX_YOSYS_SCRIPT_DIR=$(YOSYS_STA)/scripts \
	VERILOG_INCLUDE_DIRS="$(YOSYS_INCLUDE_DIRS)" \
	VERILOG_DEFINES="$(SYNTH_DEFINES)" \
	$(MAKE) -C $(YOSYS_STA) syn \
	    DESIGN=$(SYN_TOPNAME) RTL_FILES="$(SYN_VSRCS)" \
	    SCRIPT_DIR=$(YOSYS_STA_COMPAT) \
	    SDC_FILE=$(YOSYS_STA)/scripts/default.sdc \
	    CLK_FREQ_MHZ=$(CLK_FREQ_MHZ) \
	    CLK_PORT_NAME=clock \
	    O=$(abspath ./build)

sta:
	YSYX_YOSYS_SCRIPT_DIR=$(YOSYS_STA)/scripts \
	VERILOG_INCLUDE_DIRS="$(YOSYS_INCLUDE_DIRS)" \
	VERILOG_DEFINES="$(SYNTH_DEFINES)" \
	$(MAKE) -C $(YOSYS_STA) sta \
	    DESIGN=$(SYN_TOPNAME) RTL_FILES="$(SYN_VSRCS)" \
	    SCRIPT_DIR=$(YOSYS_STA_COMPAT) \
	    SDC_FILE=$(YOSYS_STA)/scripts/default.sdc \
	    CLK_FREQ_MHZ=$(CLK_FREQ_MHZ) \
	    CLK_PORT_NAME=clock \
	    O=$(abspath ./build)

# ------------------------------------------------------------------ 清理 ---
clean:
	rm -rf $(BUILD_DIR)
	rm -rf $(abspath ./include/generated)

.PHONY: default run sim clean menuconfig hello yield-os coremark microbench riscv-test typing-game mario hello-clean yield-os-clean coremark-clean microbench-clean riscv-test-clean typing-game-clean mario-clean RTT-clean clean-apps verilog lint sim-iverilog sim-iverilog-netlist cachesim branchsim RTT syn sta perf

include $(YSYX_HOME)/Makefile

endif

.PHONY: klib-test klib-test-clean
klib-test:
	@$(MAKE) --no-print-directory -C ../tests/klib-test run

klib-test-clean:
	@$(MAKE) --no-print-directory -C ../tests/klib-test clean
