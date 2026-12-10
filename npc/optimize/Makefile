# 构建离线分支预测或指令缓存模型，并提供单次回放和参数扫描入口。
.DEFAULT_GOAL := run

include $(NPC_HOME)/mk/config.mk

MODEL ?= branch
BUILD_DIR := $(NPC_HOME)/build/optimize/$(MODEL)
MODEL_BINARY := $(BUILD_DIR)/$(MODEL)
CONFIG ?= $(CURDIR)/$(MODEL)/config.json
OUT_DIR ?= $(BUILD_DIR)
JOBS ?= 16

CONFIG_PATH := $(call npc_paths,$(CONFIG))
# 两个模型共用 runner 的 --insttrace-bin 产物 runner-insttrace.bin。
TRACE_PATH := $(call npc_paths,$(TRACE))
OPTIMIZE_OUT_DIR := $(call npc_paths,$(OUT_DIR))
SCAN_OUT_DIR := $(OPTIMIZE_OUT_DIR)/scan
# 每次只编译所选模型和公共回放代码，两个模型使用独立的目标目录。
OPTIMIZE_SOURCES := $(wildcard $(CURDIR)/$(MODEL)/src/*.c $(CURDIR)/common/*.c)
OPTIMIZE_OBJECTS := $(OPTIMIZE_SOURCES:$(CURDIR)/%.c=$(BUILD_DIR)/obj/%.o)
RUN_MODULE = cd "$(NPC_HOME)" && PYTHONDONTWRITEBYTECODE=1 $(PYTHON) -m

build: $(MODEL_BINARY)

run: $(MODEL_BINARY) $(CONFIG_PATH) $(TRACE_PATH)
	@$(RUN_MODULE) optimize.common.replay "$(MODEL_BINARY)" "$(CONFIG_PATH)" \
		"$(OPTIMIZE_OUT_DIR)/result.json" "$(TRACE_PATH)"

# 依次生成参数配置、并行回放并生成 HTML 和 CSV 报告。
scan: $(MODEL_BINARY) $(TRACE_PATH)
	@$(RUN_MODULE) optimize.$(MODEL).generate "$(TRACE_PATH)" "$(MODEL_BINARY)" "$(SCAN_OUT_DIR)" $(SCAN_ARGS)
	@$(RUN_MODULE) optimize.common.run "$(SCAN_OUT_DIR)/scan.json" --jobs $(JOBS)
	@$(RUN_MODULE) optimize.common.plot "$(SCAN_OUT_DIR)/scan.json"

$(MODEL_BINARY): $(OPTIMIZE_OBJECTS)
	@$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/obj/%.o: $(CURDIR)/%.c $(CURDIR)/Makefile $(NPC_HOME)/mk/config.mk
	@mkdir -p $(@D)
	@$(CC) $(CPPFLAGS) -I$(CURDIR)/$(MODEL)/include -I$(CURDIR)/common -I$(RUNNER_INCLUDE) \
		$(CFLAGS) -std=gnu11 -Wall -Wextra -Werror -MMD -MP -c $< -o $@

.PHONY: build run scan

-include $(OPTIMIZE_OBJECTS:.o=.d)
