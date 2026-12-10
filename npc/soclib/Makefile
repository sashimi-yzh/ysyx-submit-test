# 构建完整 SoC 仿真库，加入外部 SoC RTL、外设与 NVBoard。
.DEFAULT_GOAL := build

include $(NPC_HOME)/mk/config.mk $(NPC_HOME)/mk/rtl-sources.mk
YSYXSOC_HOME := $(YSYX_HOME)/ysyxSoC
include $(YSYX_HOME)/Makefile

# 默认通过 SPI 控制器读取 Flash。
FAST_FLASH ?= 0

MODEL_PLATFORM := soc
MODEL_TOP := ysyxSoCFull
SOC_RTL := $(YSYXSOC_HOME)/build/ysyxSoCFull.v
SOC_PERIP := $(YSYXSOC_HOME)/perip
# 列出 SoC 顶层依赖的外设实现，SPI 和 UART 由各自目录补齐。
PERIP_RTL := $(addprefix $(SOC_PERIP)/,\
	amba/amba_delayer_timebase.v amba/apb_delayer.v amba/axi4_delayer.sv bitrev/bitrev.v flash/flash.v \
	gpio/gpio_top_apb.v ps2/ps2_top_apb.v \
	psram/efabless/EF_PSRAM_CTRL.v psram/efabless/EF_PSRAM_CTRL_wb.v \
	psram/psram.v psram/psram_top_apb.v \
	sdram/core_sdram_axi4/sdram_axi_core.v sdram/core_sdram_axi4/sdram_axi_pmem.v \
	sdram/core_sdram_axi4/sdram_axi.v sdram/sdram.v sdram/sdram_top_apb.v \
	sdram/sdram_top_axi.v vga/vga_top_apb.v)
PERIP_RTL += $(wildcard $(SOC_PERIP)/spi/rtl/*.v $(SOC_PERIP)/uart16550/rtl/*.v)
MODEL_RTL := $(RTL_DIR)/top/$(STUID).sv $(SOC_RTL) $(PERIP_RTL)
PLATFORM_VERILATOR_FLAGS := --no-timing --autoflush -Wno-fatal -Wno-DECLFILENAME -Wno-PINCONNECTEMPTY \
	-Wno-STMTDLY -Wno-TIMESCALEMOD -Wno-UNUSEDSIGNAL \
	-I$(SOC_PERIP)/spi/rtl -I$(SOC_PERIP)/uart16550/rtl \
	$(if $(filter 1,$(FAST_FLASH)),-DFAST_FLASH)

PLATFORM_OBJECTS = $(BUILD_DIR)/nvboard_bind.o
PLATFORM_LIBS = $(BUILD_DIR)/nvboard.a
PLATFORM_CPPFLAGS := -I$(NVBOARD_HOME)/usr/include -DYSYX_SOC_NVBOARD_HOME=\"$(NVBOARD_HOME)\"
PLATFORM_CXXFLAGS = $(shell sdl2-config --cflags)
PLATFORM_LDFLAGS := -Wl,--no-undefined -Wl,--exclude-libs,ALL
MODEL_LDLIBS = -pthread $(shell sdl2-config --libs) -lSDL2_image -lSDL2_ttf

include $(NPC_HOME)/mk/runner-model.mk

NVBOARD_BIND := $(BUILD_DIR)/nvboard_bind.cpp
NVBOARD_PINS := $(CURDIR)/config/ysyxSoCFull.nxdc
NVBOARD_SCRIPT := $(NVBOARD_HOME)/scripts/auto_pin_bind.py
NVBOARD_SOURCES := $(wildcard $(NVBOARD_HOME)/src/*.cpp)
NVBOARD_OBJECTS := $(NVBOARD_SOURCES:$(NVBOARD_HOME)/src/%.cpp=$(BUILD_DIR)/nvboard/%.o)

# 外部 SoC 顶层文件缺失时，委托 ysyxSoC 自己生成。
$(SOC_RTL):
	@$(MAKE) -C $(YSYXSOC_HOME) verilog

# 根据引脚约束生成 NVBoard 与 Verilator 顶层的绑定代码。
$(NVBOARD_BIND): $(NVBOARD_PINS) $(NVBOARD_SCRIPT) $(NVBOARD_HOME)/board/N4
	@mkdir -p $(@D)
	@NVBOARD_HOME=$(NVBOARD_HOME) $(PYTHON) $(NVBOARD_SCRIPT) $< $@

$(BUILD_DIR)/nvboard_bind.o: $(NVBOARD_BIND) $(VTOP_DIR)/Vtop.h $(MODEL_MAKEFILES)
	@$(CXX) $(CPPFLAGS) $(MODEL_CPPFLAGS) $(VTOP_CPPFLAGS) $(CXXFLAGS) $(MODEL_CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/nvboard/%.o: $(NVBOARD_HOME)/src/%.cpp $(MODEL_MAKEFILES)
	@mkdir -p $(@D)
	@$(CXX) $(CPPFLAGS) -I$(NVBOARD_HOME)/include $(CXXFLAGS) \
		$(filter-out -Werror,$(MODEL_CXXFLAGS)) -c $< -o $@

$(PLATFORM_LIBS): $(NVBOARD_OBJECTS)
	@$(AR) rcs $@ $^

-include $(NVBOARD_OBJECTS:.o=.d)
