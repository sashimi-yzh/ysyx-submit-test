include $(AM_HOME)/scripts/riscv.mk

ifneq ($(filter run gdb vsdebug models runner model-nemu model-npc model-spike,$(MAKECMDGOALS)),)
# AM 的 run 入口准备裸镜像和选定的模型，由 runner 驱动执行。
RUNNER_HOME := $(YSYX_HOME)/riscv-runner

ifneq ($(DUT),$(firstword $(filter npc nemu,$(DUT))))
$(error DUT must be npc, nemu or empty)
endif
ifneq ($(REF),$(firstword $(filter nemu spike,$(REF))))
$(error REF must be nemu, spike or empty)
endif

MODEL_HOME_nemu := $(NEMU_HOME)
MODEL_HOME_npc := $(NPC_HOME)
MODEL_HOME_spike := $(YSYX_HOME)/spike
MODEL_SO_nemu = $(MODEL_HOME_nemu)/build$(SIM_BUILD_SUBDIR)/$(BUILD_KEY)/nemu.so
MODEL_SO_npc = $(MODEL_HOME_npc)/build$(SIM_BUILD_SUBDIR)/$(BUILD_KEY)/npc.so
MODEL_SO_spike = $(MODEL_HOME_spike)/build$(SIM_BUILD_SUBDIR)/$(BUILD_KEY)/spike.so
RUNNER_BIN = build$(SIM_BUILD_SUBDIR)/sim-runner
RUNNER = $(RUNNER_HOME)/$(RUNNER_BIN)
SIM_BUILD_ENV = $(if $(SIM_BUILD_SUBDIR),env -u CFLAGS -u CXXFLAGS -u LDFLAGS)
LOG_DIR ?= $(BUILD_DIR)/log

RUNNER_ARGS = --image "$(RUN_IMAGE)" --log-dir "$(LOG_DIR)"
RUNNER_ARGS += $(if $(DUT),--dut "$(MODEL_SO_$(DUT))")
RUNNER_ARGS += $(if $(REF),--ref "$(MODEL_SO_$(REF))")
RUNNER_ARGS += $(if $(SDB),--sdb=$(SDB))
RUNNER_ARGS += $(if $(INSTTRACE),--insttrace=$(INSTTRACE))
RUNNER_ARGS += $(if $(INSTTRACE_DEPTH),--insttrace-depth=$(INSTTRACE_DEPTH))
RUNNER_ARGS += $(if $(INSTTRACE_BIN),--insttrace-bin=$(INSTTRACE_BIN))
RUNNER_ARGS += $(foreach target,$(MEMTRACE),--memtrace "$(target)")
RUNNER_ARGS += $(foreach target,$(REGTRACE),--regtrace "$(target)")
# funtrace 从同一次链接生成的 ELF 读取符号，runner 仍执行裸镜像。
RUNNER_ARGS += $(if $(filter 1,$(FUNTRACE)),--funtrace "$(IMAGE).elf")
RUNNER_ARGS += $(if $(EXCTRACE),--exctrace=$(EXCTRACE))

MODEL_BUILD_ARGS ?=
models: $(addprefix model-,$(sort $(DUT) $(REF)))

model-nemu model-npc: model-%:
	@$(SIM_BUILD_ENV) $(MAKE) -C $(MODEL_HOME_$*) \
	  ISA=$(ISA) PLATFORM=$(PLATFORM) WAVE=$(WAVE) $(MODEL_BUILD_ARGS) build

model-spike:
	@$(SIM_BUILD_ENV) $(MAKE) -C $(MODEL_HOME_spike) -f runner/Makefile \
	  ISA=$(ISA) PLATFORM=$(PLATFORM) $(MODEL_BUILD_ARGS) build

RUNNER_BUILD_ARGS ?=
runner:
	@$(SIM_BUILD_ENV) $(MAKE) -C $(RUNNER_HOME) $(RUNNER_BUILD_ARGS) build

include $(YSYX_HOME)/Makefile

GDB ?= gdb
ifneq ($(filter gdb vsdebug,$(MAKECMDGOALS)),)
SIM_BUILD_SUBDIR := /debug
GDB_FLAGS := -O0 -g -fno-lto
runner: override RUNNER_BUILD_ARGS += BUILD_DIR='$(patsubst %/,%,$(dir $(RUNNER)))' CFLAGS+='$(GDB_FLAGS)'
model-nemu: override MODEL_BUILD_ARGS += BUILD_DIR='$(patsubst %/,%,$(dir $(MODEL_SO_nemu)))' CFLAGS+='$(GDB_FLAGS)' LDFLAGS+=-fno-lto
model-npc: override MODEL_BUILD_ARGS += BUILD_DIR='$(patsubst %/,%,$(dir $(MODEL_SO_npc)))' CFLAGS+='$(GDB_FLAGS)' CXXFLAGS+='$(GDB_FLAGS)'
model-spike: override MODEL_BUILD_ARGS += BUILD_DIR='$(patsubst %/,%,$(dir $(MODEL_SO_spike)))' CFLAGS+='$(GDB_FLAGS)' CXXFLAGS+='$(GDB_FLAGS)'
endif

run: RUNNER_CMD = "$(RUNNER)"
gdb: RUNNER_CMD = $(GDB) --args "$(RUNNER)"
vsdebug: RUNNER_CMD = "$$SHELL" -ic 'vsdebug "$$@"' -- "riscv-runner/$(RUNNER_BIN)"

run gdb vsdebug: image models runner
	$(if $(DUT),$(call git_commit,$(if $(filter nemu,$(DUT)),run NEMU,sim RTL)))
	@$(RUNNER_CMD) $(RUNNER_ARGS)

.PHONY: models runner run gdb vsdebug model-nemu model-npc model-spike
endif
